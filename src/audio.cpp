// Procedural audio engine: SFX synth voices + adaptive generative ambient music + Schroeder reverb.
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <mmsystem.h>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <algorithm>
#include "audio.h"

namespace {

const int SR = 44100;
const int BUF_FRAMES = 768;
const int NBUF = 4;
const float TAU = 6.2831853f;

HWAVEOUT g_wo;
WAVEHDR g_hdr[NBUF];
int16_t g_pcm[NBUF][BUF_FRAMES * 2];
HANDLE g_event, g_thread;
volatile bool g_run = false;
CRITICAL_SECTION g_cs;

struct SfxCmd { Sfx s; float vol, pitch, pan; };
SfxCmd g_queue[64];
int g_qn = 0;
MusicState g_music, g_musicShared;
float g_vMaster = 0.8f, g_vMusic = 0.174f, g_vSfx = 0.9f;  // music sits ~10 dB under the old level

uint32_t g_rng = 0x1234567;
inline float frand() { g_rng ^= g_rng << 13; g_rng ^= g_rng >> 17; g_rng ^= g_rng << 5; return (g_rng & 0xffffff) / 16777216.0f; }
inline float noise() { return frand() * 2.0f - 1.0f; }
inline float mtof(float m) { return 440.0f * std::pow(2.0f, (m - 69.0f) / 12.0f); }
inline float clamp01(float x) { return x < 0 ? 0 : (x > 1 ? 1 : x); }

// ---------------- SFX ----------------
struct Voice {
    bool on = false;
    Sfx type;
    float t = 0, dur = 0, vol = 1, pitch = 1, pan = 0;
    float ph = 0, ph2 = 0, lp = 0, lp2 = 0, hp = 0;
};
Voice g_voices[40];

float sfxDuration(Sfx s) {
    switch (s) {
    case SFX_SHOOT: return 0.22f;
    case SFX_HARVEST_WOOD: return 0.12f;
    case SFX_HARVEST_STONE: return 0.1f;
    case SFX_HARVEST_ORE: return 0.25f;
    case SFX_HARVEST_GEM: return 0.5f;
    case SFX_BREAK: return 0.6f;
    case SFX_MOB_HIT: return 0.14f;
    case SFX_MOB_DIE: return 0.55f;
    case SFX_HURT: return 0.35f;
    case SFX_PICKUP: return 0.32f;
    case SFX_JUMP: return 0.15f;
    case SFX_LAND: return 0.14f;
    case SFX_STEP: return 0.07f;
    case SFX_HOP: return 0.2f;
    case SFX_UI: return 0.14f;
    case SFX_SPLASH: return 0.5f;
    case SFX_GLOOP: return 0.35f;
    case SFX_CHITTER: return 0.3f;
    case SFX_RUMBLE: return 0.7f;
    case SFX_CROAK: return 0.4f;
    case SFX_CHIRP: return 0.45f;
    case SFX_CRITTER: return 0.15f;
    case SFX_HITMARK: return 0.06f;
    case SFX_PLACE: return 0.16f;
    default: return 0.1f;
    }
}

float sfxSample(Voice& v) {
    float t = v.t, d = v.dur, k = t / d;  // k: 0..1 progress
    float p = v.pitch;
    float out = 0;
    auto osc = [&](float f) { v.ph += f * p / SR; v.ph -= std::floor(v.ph); return std::sin(TAU * v.ph); };
    auto osc2 = [&](float f) { v.ph2 += f * p / SR; v.ph2 -= std::floor(v.ph2); return std::sin(TAU * v.ph2); };
    auto lowp = [&](float x, float a) { v.lp += a * (x - v.lp); return v.lp; };
    // A plucked string: a few harmonics, the higher ones dying faster, with a soft attack (time-based, so no phase state).
    auto pluck = [&](float f, float tt, float decay) {
        if (tt < 0) return 0.0f;
        f *= p;
        float o = 0;
        for (int h = 1; h <= 4; h++) o += std::sin(TAU * f * h * tt) * std::exp(-tt * decay * (0.6f + 0.6f * h)) / (float)h;
        return o * std::min(1.0f, tt * 800.0f);
    };
    // A small bell or struck metal: inharmonic partials, the higher ones dying faster.
    auto bell = [&](float f, float tt, float decay) {
        if (tt < 0) return 0.0f;
        f *= p;
        static const float R[4] = {1.0f, 2.76f, 5.40f, 8.93f}, A[4] = {1.0f, 0.5f, 0.25f, 0.12f};
        float o = 0;
        for (int h = 0; h < 4; h++) o += std::sin(TAU * f * R[h] * tt) * A[h] * std::exp(-tt * decay * (1.0f + h * 0.8f));
        return o * std::min(1.0f, tt * 2000.0f);
    };
    switch (v.type) {
    case SFX_SHOOT: {  // a crystal shot: a sharp air crack with a glassy ring (the old world's crystal power)
        float crack = lowp(noise(), 0.5f) * std::exp(-t * 60.0f);
        float ring = bell(1320.0f, t, 18.0f);
        float body = std::sin(TAU * v.ph) * std::exp(-k * 7.0f);
        v.ph += (420.0f * std::exp(-k * 6.0f) + 110.0f) * p / SR; v.ph -= std::floor(v.ph);
        out = (crack * 0.9f + ring * 0.35f + body * 0.45f) * 0.55f;
        break;
    }
    case SFX_HARVEST_WOOD: {
        float env = std::exp(-k * 9.0f);
        out = (lowp(noise(), 0.12f) * 2.2f + osc(180.0f) * 0.5f) * env * 0.6f;
        break;
    }
    case SFX_HARVEST_STONE: {
        float env = std::exp(-k * 12.0f);
        float n = noise();
        v.hp = n - v.lp2; v.lp2 = n;
        out = (v.hp * 0.5f + lowp(n, 0.2f) * 0.8f) * env * 0.6f;
        break;
    }
    case SFX_HARVEST_ORE: {  // pick on ore: a stone chip with a short metallic ring
        float chip = lowp(noise(), 0.3f) * std::exp(-t * 70.0f);
        out = (chip * 0.8f + bell(780.0f, t, 22.0f) * 0.35f) * 0.6f;
        break;
    }
    case SFX_HARVEST_GEM: {  // crystal: a clear chime that rings on
        out = (bell(1046.5f, t, 6.0f) * 0.3f + bell(1568.0f, t, 8.0f) * 0.15f + lowp(noise(), 0.3f) * std::exp(-t * 80.0f) * 0.4f) * 0.7f;
        break;
    }
    case SFX_BREAK: {
        float env = std::exp(-k * 5.0f);
        float thump = std::sin(TAU * v.ph) * std::exp(-k * 9.0f);
        v.ph += (120.0f * std::exp(-k * 3.0f) + 40.0f) * p / SR; v.ph -= std::floor(v.ph);
        out = (lowp(noise(), 0.08f + 0.2f * (1 - k)) * 1.8f * env + thump * 0.8f) * 0.6f;
        break;
    }
    case SFX_MOB_HIT: {  // a blow landing: a dull thump with a scuff
        float thump = std::sin(TAU * v.ph) * std::exp(-k * 10.0f);
        v.ph += (180.0f * std::exp(-k * 8.0f) + 70.0f) * p / SR; v.ph -= std::floor(v.ph);
        out = (thump * 0.8f + lowp(noise(), 0.25f) * std::exp(-k * 14.0f) * 0.7f) * 0.6f;
        break;
    }
    case SFX_MOB_DIE: {
        float f = 600.0f * std::exp(-k * 4.0f) + 60.0f;
        float wob = 1.0f + 0.15f * std::sin(TAU * 18.0f * t);
        float env = (1 - k) * (1 - k);
        out = (osc(f * wob) * 0.5f + lowp(noise(), 0.06f) * 1.2f) * env * 0.6f;
        break;
    }
    case SFX_HURT: {
        float env = std::exp(-k * 6.0f);
        float f = 90.0f + 60.0f * std::exp(-k * 8.0f);
        float s = osc(f);
        s = std::tanh(s * 4.0f);
        out = (s * 0.5f + lowp(noise(), 0.05f) * 1.0f) * env * 0.7f;
        break;
    }
    case SFX_PICKUP: {  // two quick plucks, D5 then A5
        out = pluck(587.3f, t, 14.0f) * 0.28f;
        if (t > 0.07f) out += pluck(880.0f, t - 0.07f, 12.0f) * 0.24f;
        break;
    }
    case SFX_JUMP: {
        float env = std::exp(-k * 8.0f);
        out = (lowp(noise(), 0.1f) * 1.2f + osc(160.0f + 200.0f * k) * 0.25f) * env * 0.35f;
        break;
    }
    case SFX_LAND:
    case SFX_STEP: {
        float env = std::exp(-k * 10.0f);
        out = (lowp(noise(), 0.07f) * 2.0f + osc(70.0f) * 0.4f) * env * (v.type == SFX_LAND ? 0.6f : 0.22f);
        break;
    }
    case SFX_PLACE: {  // setting a block down: a solid knock (pitch picks the material) with a short gritty click
        float thump = std::sin(TAU * v.ph) * std::exp(-k * 14.0f);
        v.ph += (260.0f * std::exp(-k * 6.0f) + 90.0f) * p / SR; v.ph -= std::floor(v.ph);
        float click = lowp(noise(), 0.35f) * std::exp(-k * 45.0f);
        out = (thump * 0.75f + click * 1.1f + lowp(noise(), 0.1f) * std::exp(-k * 12.0f) * 0.6f) * 0.55f;
        break;
    }
    case SFX_HOP: {
        float f = 180.0f + 320.0f * k;
        float env = std::sin(3.14159265f * k);
        out = osc(f) * env * 0.35f;
        break;
    }
    case SFX_UI: {  // a wooden tick and a soft plucked G (docs/THEME.md: no pure beeps)
        out = pluck(392.0f, t, 28.0f) * 0.32f + lowp(noise(), 0.45f) * std::exp(-t * 900.0f) * 0.5f;
        break;
    }
    case SFX_SPLASH: {
        float env = std::exp(-k * 4.0f);
        float n = noise();
        v.hp = n - v.lp2; v.lp2 = n;
        out = (lowp(v.hp, 0.5f) * 1.2f + osc(300.0f + 900.0f * frand()) * 0.05f) * env * 0.5f;
        break;
    }
    case SFX_GLOOP: {  // wet bubbling burble
        float f = 140.0f + 90.0f * std::sin(TAU * 9.0f * t) + 120.0f * k;
        float env = std::sin(3.14159f * k);
        out = std::tanh(osc(f) * 2.0f) * env * 0.35f + lowp(noise(), 0.05f) * env * 0.5f;
        break;
    }
    case SFX_CHITTER: {  // insectoid clicks
        float gate = std::fmod(t * 38.0f, 1.0f) < 0.35f ? 1.0f : 0.0f;
        float env = (1 - k);
        float n = noise();
        v.hp = n - v.lp2; v.lp2 = n;
        out = (v.hp * 0.6f + osc(2400.0f + 600.0f * std::sin(t * 30)) * 0.3f) * gate * env * 0.4f;
        break;
    }
    case SFX_RUMBLE: {  // grinding stone groan
        float env = std::sin(3.14159f * k);
        float f = 55.0f + 10.0f * std::sin(TAU * 3.0f * t);
        float s = osc(f) + 0.5f * osc2(f * 1.51f);
        out = (std::tanh(s * 2.5f) * 0.4f + lowp(noise(), 0.03f) * 1.5f) * env * 0.6f;
        break;
    }
    case SFX_CROAK: {  // throaty croak
        float pulse = std::fmod(t * 28.0f, 1.0f);
        float env = std::sin(3.14159f * k);
        float f = 260.0f - 80.0f * k;
        out = osc(f) * std::exp(-pulse * 6.0f) * env * 0.6f + lowp(noise(), 0.2f) * env * 0.15f;
        break;
    }
    case SFX_CHIRP: {  // bird: a few quick up-sweeping notes
        float notes = 3.0f + std::floor(v.pitch * 2.0f);
        float ph = t / d * notes, kk = ph - std::floor(ph);
        float f = (2600.0f + 1800.0f * kk) * (1.0f + 0.15f * std::floor(ph));
        v.ph += f / SR; v.ph -= std::floor(v.ph);
        out = std::sin(TAU * v.ph) * std::sin(3.14159f * kk) * (kk < 0.8f ? 1.0f : 0.0f) * 0.22f;
        break;
    }
    case SFX_CRITTER: {  // tiny squeak
        float f = 1800.0f + 1200.0f * std::sin(3.14159f * k);
        out = osc(f) * std::sin(3.14159f * k) * 0.25f;
        break;
    }
    case SFX_HITMARK: {  // confirm tick: a small, bright wooden knock
        out = (pluck(1174.7f, t, 40.0f) * 0.3f + lowp(noise(), 0.6f) * std::exp(-t * 600.0f) * 0.4f) * 0.8f;
        break;
    }
    default: break;
    }
    return out * v.vol;
}

// ---------------- Music ----------------
enum Inst { I_PAD, I_BASS, I_BELL, I_FLUTE, I_KICK, I_SHAKER, I_HEART, I_SHIMMER, I_DRONE, I_COUNT };
struct Note {
    bool on = false;
    int inst;
    float freq, t, dur, vol, pan;
    float ph[3] = {0, 0, 0};
    float lp = 0;
};
Note g_notes[64];
float g_bus[I_COUNT], g_busTarget[I_COUNT];
float g_padCutoff = 1200.0f, g_padCutTarget = 1200.0f;
float g_masterLP = 0, g_masterLPa = 1.0f, g_masterLPTarget = 1.0f;
float g_duck = 1.0f;
// Mix: ambience and music step back whenever something that matters happens (damage, hits, enemies).
float g_combat = 0;  // 1 right after a combat/enemy sound, fades over ~1.5 s
float g_danger = 0;
static bool isCombatSfx(Sfx s) {
    switch (s) {
    case SFX_HURT: case SFX_MOB_HIT: case SFX_MOB_DIE: case SFX_HITMARK: case SFX_SHOOT:
    case SFX_CHITTER: case SFX_CROAK: case SFX_GLOOP: case SFX_HOP: return true;
    default: return false;
    }
}
static bool isAmbientSfx(Sfx s) { return s == SFX_CHIRP; }
// ambience
float g_wind = 0, g_birds = 0, g_insects = 0, g_waterAmb = 0, g_rainAmb = 0, g_rainLP = 0, g_rainHP = 0;
float g_windLP[2] = {0, 0}, g_windLP2[2] = {0, 0}, g_waterLP = 0, g_cricketPh = 0, g_ambT = 0;
float g_chirpT = 2.0f;

struct Scale { int root; int n; int s[7]; };
const Scale SCALES[5] = {
    {50, 5, {0, 2, 4, 7, 9}},           // Meadows: D major pentatonic
    {45, 7, {0, 2, 3, 5, 7, 9, 10}},    // Forest: A dorian
    {52, 7, {0, 1, 4, 5, 7, 8, 10}},    // Desert: E phrygian dominant
    {48, 7, {0, 2, 4, 6, 7, 9, 11}},    // Highlands: C lydian
    {49, 5, {0, 3, 5, 7, 10}},          // Snowcaps: C# minor pentatonic
};
int g_scale = 0, g_pendingScale = 0;
long long g_sample = 0;
int g_step = -1;
int g_chordDeg = 0, g_prog = 0, g_fluteDeg = 7;
float g_bpm = 68.0f;

float scaleNote(int deg, int octave) {
    const Scale& sc = SCALES[g_scale];
    int o = deg >= 0 ? deg / sc.n : -((-deg + sc.n - 1) / sc.n);
    int i = deg - o * sc.n;
    return (float)(sc.root + sc.s[i] + 12 * (o + octave));
}

void trigger(int inst, float midi, float dur, float vol, float pan) {
    if (g_bus[inst] < 0.005f && g_busTarget[inst] < 0.005f) return;
    for (auto& n : g_notes)
        if (!n.on) {
            n = Note{};
            n.on = true;
            n.inst = inst;
            n.freq = mtof(midi);
            n.dur = dur;
            n.vol = vol;
            n.pan = pan;
            for (float& p : n.ph) p = frand();
            return;
        }
}

void sequencerStep(int step) {
    // step: 16th notes; 16 per bar
    int inBar = step % 16;
    int bar = step / 16;
    if (inBar == 0 && bar % 2 == 0) {
        g_scale = g_pendingScale;
        static const int progs[4][4] = {{0, 3, 4, 2}, {0, 5, 3, 4}, {0, 2, 5, 3}, {0, 4, 1, 3}};
        if (bar % 8 == 0) g_prog = (int)(frand() * 4) & 3;
        g_chordDeg = progs[g_prog][(bar / 2) % 4];
        float beat = 60.0f / g_bpm;
        float d = beat * 8.0f;
        trigger(I_PAD, scaleNote(g_chordDeg, 0), d, 0.22f, -0.4f);
        trigger(I_PAD, scaleNote(g_chordDeg + 2, 0), d, 0.18f, 0.4f);
        trigger(I_PAD, scaleNote(g_chordDeg + 4, 0), d, 0.16f, 0.0f);
        trigger(I_PAD, scaleNote(g_chordDeg, 1), d, 0.1f, 0.2f);
        trigger(I_DRONE, scaleNote(0, -1), d, 0.25f, 0.0f);
    }
    float beat = 60.0f / g_bpm;
    if (inBar == 0 || inBar == 8 || (inBar == 14 && frand() < 0.3f)) trigger(I_BASS, scaleNote(g_chordDeg, -1), beat * 1.6f, 0.5f, 0.0f);
    if (inBar % 2 == 0 && frand() < 0.16f) {
        int deg = g_chordDeg + (int)(frand() * 7);
        trigger(I_BELL, scaleNote(deg, 2), beat * 3.0f, 0.22f, frand() * 1.4f - 0.7f);
    }
    if (inBar % 4 == 0 && frand() < 0.35f) {
        g_fluteDeg += (int)(frand() * 5) - 2;
        if (g_fluteDeg < 3) g_fluteDeg = 5;
        if (g_fluteDeg > 12) g_fluteDeg = 9;
        trigger(I_FLUTE, scaleNote(g_fluteDeg, 1), beat * (1.0f + (int)(frand() * 3)), 0.2f, 0.25f);
    }
    if (inBar == 0 || inBar == 8 || (inBar == 10 && frand() < 0.5f)) trigger(I_KICK, 40, 0.4f, 0.8f, 0.0f);
    if (inBar % 2 == 1) trigger(I_SHAKER, 0, 0.08f, inBar % 4 == 3 ? 0.35f : 0.2f, 0.3f);
    if (inBar % 4 == 0) {
        trigger(I_HEART, 30, 0.18f, 0.9f, 0.0f);
    }
    if (inBar % 4 == 1) trigger(I_HEART, 30, 0.16f, 0.6f, 0.0f);
    if (inBar == 4 && frand() < 0.5f) trigger(I_SHIMMER, scaleNote(g_chordDeg + (int)(frand() * 5), 3), beat * 6.0f, 0.12f, frand() * 1.6f - 0.8f);
}

float noteSample(Note& n, float& panOut) {
    float t = n.t, d = n.dur;
    float out = 0;
    panOut = n.pan;
    auto adv = [&](int i, float f) { n.ph[i] += f / SR; n.ph[i] -= std::floor(n.ph[i]); return n.ph[i]; };
    switch (n.inst) {
    case I_PAD: {
        float a = clamp01(t / 1.8f), r = clamp01((d + 2.5f - t) / 2.5f);
        float env = a * r;
        float s = 0;
        for (int i = 0; i < 3; i++) {
            float det = (1.0f + (i - 1) * 0.004f) * (1.0f + 0.003f * std::sin(TAU * 4.8f * t + i) * clamp01(t / 1.2f));  // bowed: a little vibrato
            float ph = adv(i, n.freq * det);
            s += (2.0f * ph - 1.0f);
        }
        float aLP = 1.0f - std::exp(-TAU * g_padCutoff / SR);
        n.lp += aLP * (s - n.lp);
        out = n.lp * env * 0.33f;
        if (t > d + 2.5f) n.on = false;
        break;
    }
    case I_DRONE: {
        float a = clamp01(t / 3.0f), r = clamp01((d + 3.0f - t) / 3.0f);
        out = (std::sin(TAU * adv(0, n.freq)) + 0.5f * std::sin(TAU * adv(1, n.freq * 1.059f))) * a * r * 0.35f;
        if (t > d + 3.0f) n.on = false;
        break;
    }
    case I_BASS: {  // plucked low string
        float o = std::sin(TAU * adv(0, n.freq)) + 0.35f * std::sin(TAU * adv(1, n.freq * 2.0f)) * std::exp(-t * 6.0f);
        out = o * clamp01(t / 0.006f) * std::exp(-t * 2.4f) * 0.85f;
        if (t > d) n.on = false;
        break;
    }
    case I_BELL: {  // plucked string (harp / guitar): harmonics with the bright ones fading first
        float o = 0;
        for (int h = 1; h <= 5; h++) o += std::sin(TAU * n.freq * h * t + h) * std::exp(-t * (1.2f + 1.6f * h)) / (float)h;
        out = o * clamp01(t / 0.003f) * 1.1f;
        if (t > d) n.on = false;
        break;
    }
    case I_FLUTE: {
        float a = clamp01(t / 0.18f), r = clamp01((d + 0.4f - t) / 0.4f);
        float vib = 1.0f + 0.006f * std::sin(TAU * 5.0f * t) * clamp01(t / 0.6f);
        float s = std::sin(TAU * adv(0, n.freq * vib)) + 0.2f * std::sin(TAU * adv(1, n.freq * 2.0f * vib));
        n.lp += 0.05f * (noise() - n.lp);
        out = (s + n.lp * 0.6f) * a * r;
        if (t > d + 0.4f) n.on = false;
        break;
    }
    case I_KICK: {  // frame drum: a low skin thump with a soft slap
        float f = 62.0f + 70.0f * std::exp(-t * 18.0f);
        n.lp += 0.2f * (noise() - n.lp);
        out = std::sin(TAU * adv(0, f)) * std::exp(-t * 9.0f) + n.lp * std::exp(-t * 40.0f) * 0.8f;
        if (t > d) n.on = false;
        break;
    }
    case I_SHAKER: {
        float nz = noise();
        float hp = nz - n.lp;
        n.lp = nz;
        out = hp * std::exp(-t * 45.0f) * 0.6f;
        if (t > d) n.on = false;
        break;
    }
    case I_HEART: {
        float f = 50.0f + 25.0f * std::exp(-t * 20.0f);
        out = std::sin(TAU * adv(0, f)) * std::exp(-t * 14.0f) * clamp01(t / 0.005f);
        if (t > d) n.on = false;
        break;
    }
    case I_SHIMMER: {
        float a = clamp01(t / 1.5f), r = clamp01((d + 2.0f - t) / 2.0f);
        float trem = 0.7f + 0.3f * std::sin(TAU * 6.0f * t);
        out = (std::sin(TAU * adv(0, n.freq)) + 0.4f * std::sin(TAU * adv(1, n.freq * 2.01f))) * a * r * trem;
        if (t > d + 2.0f) n.on = false;
        break;
    }
    default: n.on = false;
    }
    return out * n.vol;
}

void updateTargets(const MusicState& m) {
    float day = 1.0f - m.night;
    int b = m.biome < 0 || m.biome > 4 ? 0 : m.biome;
    g_pendingScale = b;
    static const float bell[5] = {0.7f, 0.6f, 0.35f, 0.5f, 0.85f};
    static const float flute[5] = {0.55f, 0.3f, 0.7f, 0.6f, 0.2f};
    static const float bass[5] = {0.45f, 0.55f, 0.5f, 0.5f, 0.25f};
    g_busTarget[I_PAD] = 0.6f;
    g_busTarget[I_DRONE] = 0.15f + 0.35f * m.night + 0.3f * (1 - m.hp) + (b == 4 ? 0.2f : 0.0f);
    g_busTarget[I_BASS] = bass[b] * (0.6f + 0.4f * day) + 0.3f * m.danger;
    g_busTarget[I_BELL] = bell[b] * (0.4f + 0.6f * day) * (1.0f - 0.6f * m.danger);
    g_busTarget[I_FLUTE] = flute[b] * day * (1.0f - m.danger) * (0.5f + 0.5f * m.hp);
    g_busTarget[I_KICK] = m.danger * 0.9f;
    g_busTarget[I_SHAKER] = m.danger * 0.7f + (b == 2 ? 0.15f * day : 0.0f);
    g_busTarget[I_HEART] = clamp01((0.45f - m.hp) / 0.35f);
    g_busTarget[I_SHIMMER] = 0.15f + 0.6f * m.night + 0.3f * m.altitude;
    g_padCutTarget = (500.0f + 1700.0f * day + 800.0f * m.altitude) * (0.45f + 0.55f * m.hp);
    g_masterLPTarget = m.underwater > 0.5f ? 0.04f : 1.0f;
    g_bpm = 66.0f + 26.0f * m.danger;
}

// ---------------- Reverb (Schroeder) ----------------
struct Comb { float buf[4000]; int n, i = 0; float fb, lp = 0; float tick(float x) { float y = buf[i]; lp += 0.35f * (y - lp); buf[i] = x + lp * fb; if (++i >= n) i = 0; return y; } };
struct Allpass { float buf[1200]; int n, i = 0; float tick(float x) { float y = buf[i]; float o = -x + y; buf[i] = x + y * 0.5f; if (++i >= n) i = 0; return o; } };
Comb g_combL[4], g_combR[4];
Allpass g_apL[2], g_apR[2];
void initReverb() {
    const int cl[4] = {1557, 1617, 1491, 1422}, ap[2] = {556, 441};
    for (int k = 0; k < 4; k++) {
        memset(g_combL[k].buf, 0, sizeof g_combL[k].buf);
        memset(g_combR[k].buf, 0, sizeof g_combR[k].buf);
        g_combL[k].n = cl[k] * 2;
        g_combR[k].n = cl[k] * 2 + 46;
        g_combL[k].fb = g_combR[k].fb = 0.84f;
    }
    for (int k = 0; k < 2; k++) {
        memset(g_apL[k].buf, 0, sizeof g_apL[k].buf);
        memset(g_apR[k].buf, 0, sizeof g_apR[k].buf);
        g_apL[k].n = ap[k];
        g_apR[k].n = ap[k] + 23;
    }
}

void render(int16_t* out, int frames) {
    SfxCmd cmds[64];
    int nc = 0;
    MusicState ms;
    float vM, vMu, vS;
    EnterCriticalSection(&g_cs);
    nc = g_qn;
    memcpy(cmds, g_queue, sizeof(SfxCmd) * nc);
    g_qn = 0;
    ms = g_musicShared;
    vM = g_vMaster; vMu = g_vMusic; vS = g_vSfx;
    LeaveCriticalSection(&g_cs);
    for (int c = 0; c < nc; c++) {
        Voice* slot = nullptr;
        for (auto& v : g_voices) if (!v.on) { slot = &v; break; }
        if (!slot) { slot = &g_voices[0]; for (auto& v : g_voices) if (v.t / v.dur > slot->t / slot->dur) slot = &v; }
        *slot = Voice{};
        slot->on = true;
        slot->type = cmds[c].s;
        slot->dur = sfxDuration(cmds[c].s) / std::max(0.3f, cmds[c].pitch);
        slot->vol = cmds[c].vol;
        slot->pitch = cmds[c].pitch;
        slot->pan = cmds[c].pan;
        if (isCombatSfx(cmds[c].s) && cmds[c].vol > 0.08f) g_combat = 1.0f;
        if (cmds[c].s == SFX_HURT) slot->vol *= 1.25f;  // taking damage always cuts through
    }
    updateTargets(ms);
    float smooth = 1.0f - std::exp(-(float)frames / (SR * 1.5f));
    for (int i = 0; i < I_COUNT; i++) g_bus[i] += (g_busTarget[i] - g_bus[i]) * smooth;
    g_padCutoff += (g_padCutTarget - g_padCutoff) * smooth;
    g_masterLPa += (g_masterLPTarget - g_masterLPa) * (1.0f - std::exp(-(float)frames / (SR * 0.2f)));
    float sa = 1.0f - std::exp(-(float)frames / (SR * 0.8f));
    g_wind += (ms.wind - g_wind) * sa;
    g_birds += (ms.birds - g_birds) * sa;
    g_insects += (ms.insects - g_insects) * sa;
    g_waterAmb += (ms.water - g_waterAmb) * sa;
    g_rainAmb += (ms.rain - g_rainAmb) * sa;
    // Random birdsong chirps, panned around the listener.
    g_chirpT -= (float)frames / SR;
    if (g_chirpT <= 0 && ms.paused < 0.5f) {
        g_chirpT = 0.6f + frand() * (6.0f - 5.0f * g_birds);
        if (g_birds > 0.05f && frand() < g_birds) {
            for (auto& v : g_voices)
                if (!v.on) {
                    v = Voice{};
                    v.on = true;
                    v.type = SFX_CHIRP;
                    v.pitch = frand();
                    v.dur = 0.25f + 0.35f * frand();
                    v.vol = 0.25f + 0.5f * frand();
                    v.pan = frand() * 1.6f - 0.8f;
                    break;
                }
        }
    }
    g_combat *= std::exp(-(float)frames / (SR * 1.5f));
    g_danger += (ms.danger - g_danger) * sa;
    float duckTarget = ms.paused > 0.5f ? 0.35f : 1.0f;
    g_duck += (duckTarget - g_duck) * smooth;

    const double samplesPerStep = SR * 60.0 / g_bpm / 4.0;
    static double stepAcc = 0;
    for (int f = 0; f < frames; f++) {
        stepAcc += 1.0;
        if (stepAcc >= samplesPerStep || g_step < 0) {
            stepAcc = 0;
            g_step++;
            sequencerStep(g_step);
        }
        float mL = 0, mR = 0;
        for (auto& n : g_notes) {
            if (!n.on) continue;
            float pan;
            float s = noteSample(n, pan) * g_bus[n.inst];
            n.t += 1.0f / SR;
            mL += s * (0.5f - pan * 0.5f) * 1.4f;
            mR += s * (0.5f + pan * 0.5f) * 1.4f;
        }
        float sL = 0, sR = 0, aL = 0, aR = 0;  // gameplay effects, and ambience (its own bus)
        for (auto& v : g_voices) {
            if (!v.on) continue;
            float s = sfxSample(v);
            v.t += 1.0f / SR;
            if (v.t >= v.dur) v.on = false;
            float& L = isAmbientSfx(v.type) ? aL : sL;
            float& R = isAmbientSfx(v.type) ? aR : sR;
            L += s * (0.5f - v.pan * 0.5f) * 1.6f;
            R += s * (0.5f + v.pan * 0.5f) * 1.6f;
        }
        // Ambience: wind (band-limited noise with gusts), crickets, water lapping.
        g_ambT += 1.0f / SR;
        float gust = 0.6f + 0.4f * std::sin(g_ambT * 0.37f) * std::sin(g_ambT * 0.11f + 1.0f);
        float wa = g_wind * gust;
        for (int c = 0; c < 2; c++) {
            float n = noise();
            g_windLP[c] += (0.02f + 0.03f * wa) * (n - g_windLP[c]);
            g_windLP2[c] += 0.004f * (g_windLP[c] - g_windLP2[c]);
        }
        float windL = (g_windLP[0] - g_windLP2[0]) * wa * 1.6f, windR = (g_windLP[1] - g_windLP2[1]) * wa * 1.6f;
        float crick = 0;
        if (g_insects > 0.01f) {
            g_cricketPh += 4600.0f / SR;
            g_cricketPh -= std::floor(g_cricketPh);
            float chirp = std::fmod(g_ambT * 2.2f, 1.0f) < 0.35f ? 1.0f : 0.0f;
            float trill = std::fmod(g_ambT * 32.0f, 1.0f) < 0.5f ? 1.0f : 0.0f;
            crick = std::sin(TAU * g_cricketPh) * chirp * trill * g_insects * 0.025f;
        }
        g_waterLP += 0.015f * (noise() - g_waterLP);
        float lap = g_waterLP * g_waterAmb * (0.6f + 0.4f * std::sin(g_ambT * 1.3f)) * 1.2f;
        float rainS = 0;
        if (g_rainAmb > 0.01f) {  // rain: bright hiss plus random droplet ticks
            float n = noise();
            g_rainHP = n - g_rainLP;
            g_rainLP += 0.3f * (n - g_rainLP);
            float drop = frand() < 0.002f * g_rainAmb ? noise() * 0.6f : 0.0f;
            rainS = (g_rainHP * 0.18f + g_rainLP * 0.12f + drop) * g_rainAmb;
        }
        // Ambience bus: well under the gameplay sounds, and it steps further back in a fight.
        float ambGain = 0.5f * (1.0f - 0.65f * g_combat) * (1.0f - 0.4f * g_danger);
        sL += (aL + windL + crick * 0.8f + lap + rainS) * ambGain;
        sR += (aR + windR + crick + lap * 0.9f + rainS * 0.95f) * ambGain;
        // reverb: music heavy, sfx light
        float rin = (mL + mR) * 0.5f * 0.6f + (sL + sR) * 0.5f * 0.15f;
        float rl = 0, rr = 0;
        for (int k = 0; k < 4; k++) { rl += g_combL[k].tick(rin); rr += g_combR[k].tick(rin); }
        for (int k = 0; k < 2; k++) { rl = g_apL[k].tick(rl); rr = g_apR[k].tick(rr); }
        // Music sits under everything (0.6 trim on top of the slider) and dips a little in a fight.
        float musGain = 0.6f * vMu * g_duck * (1.0f - 0.3f * g_combat);
        float L = (mL * 0.7f + rl * 0.35f) * musGain + sL * vS;
        float R = (mR * 0.7f + rr * 0.35f) * musGain + sR * vS;
        g_masterLP += g_masterLPa * (L - g_masterLP);
        static float lpR = 0;
        lpR += g_masterLPa * (R - lpR);
        L = std::tanh(g_masterLP * vM);  // soft limiter; less drive so busy moments don't flatten everything
        R = std::tanh(lpR * vM);
        out[f * 2] = (int16_t)(L * 30000.0f);
        out[f * 2 + 1] = (int16_t)(R * 30000.0f);
    }
    g_sample += frames;
}

DWORD WINAPI audioThread(void*) {
    SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_TIME_CRITICAL);
    for (int i = 0; i < NBUF; i++) {
        render(g_pcm[i], BUF_FRAMES);
        waveOutWrite(g_wo, &g_hdr[i], sizeof(WAVEHDR));
    }
    while (g_run) {
        WaitForSingleObject(g_event, 50);
        for (int i = 0; i < NBUF; i++)
            if (g_hdr[i].dwFlags & WHDR_DONE) {
                render(g_pcm[i], BUF_FRAMES);
                g_hdr[i].dwFlags &= ~WHDR_DONE;
                waveOutWrite(g_wo, &g_hdr[i], sizeof(WAVEHDR));
            }
    }
    return 0;
}

}  // namespace

namespace audio {

bool init() {
    InitializeCriticalSection(&g_cs);
    initReverb();
    WAVEFORMATEX fmt{};
    fmt.wFormatTag = WAVE_FORMAT_PCM;
    fmt.nChannels = 2;
    fmt.nSamplesPerSec = SR;
    fmt.wBitsPerSample = 16;
    fmt.nBlockAlign = 4;
    fmt.nAvgBytesPerSec = SR * 4;
    g_event = CreateEventA(nullptr, FALSE, FALSE, nullptr);
    if (waveOutOpen(&g_wo, WAVE_MAPPER, &fmt, (DWORD_PTR)g_event, 0, CALLBACK_EVENT) != MMSYSERR_NOERROR) return false;
    for (int i = 0; i < NBUF; i++) {
        g_hdr[i] = WAVEHDR{};
        g_hdr[i].lpData = (LPSTR)g_pcm[i];
        g_hdr[i].dwBufferLength = BUF_FRAMES * 4;
        waveOutPrepareHeader(g_wo, &g_hdr[i], sizeof(WAVEHDR));
    }
    g_run = true;
    g_thread = CreateThread(nullptr, 0, audioThread, nullptr, 0, nullptr);
    return true;
}

void shutdown() {
    if (!g_run) return;
    g_run = false;
    SetEvent(g_event);
    WaitForSingleObject(g_thread, 1000);
    waveOutReset(g_wo);
    for (int i = 0; i < NBUF; i++) waveOutUnprepareHeader(g_wo, &g_hdr[i], sizeof(WAVEHDR));
    waveOutClose(g_wo);
}

void play(Sfx s, float vol, float pitch, float pan) {
    if (!g_run || vol < 0.01f) return;
    EnterCriticalSection(&g_cs);
    if (g_qn < 64) g_queue[g_qn++] = {s, vol, pitch, pan < -1 ? -1 : (pan > 1 ? 1 : pan)};
    LeaveCriticalSection(&g_cs);
}

void setMusic(const MusicState& m) {
    if (!g_run) return;
    EnterCriticalSection(&g_cs);
    g_musicShared = m;
    LeaveCriticalSection(&g_cs);
}

void setVolumes(float master, float music, float sfx) {
    EnterCriticalSection(&g_cs);
    g_vMaster = master;
    g_vMusic = music;
    g_vSfx = sfx;
    LeaveCriticalSection(&g_cs);
}

}  // namespace audio

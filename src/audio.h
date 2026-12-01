#pragma once
// Fully procedural audio: every sound effect and all music is synthesized in code (no audio files).
// Output goes through the Windows built-in waveOut API on a mixer thread.

enum Sfx {
    SFX_SHOOT, SFX_HARVEST_WOOD, SFX_HARVEST_STONE, SFX_HARVEST_ORE, SFX_HARVEST_GEM, SFX_BREAK,
    SFX_MOB_HIT, SFX_MOB_DIE, SFX_HURT, SFX_PICKUP, SFX_JUMP, SFX_LAND, SFX_STEP, SFX_HOP,
    SFX_UI, SFX_SPLASH,
    SFX_GLOOP, SFX_CHITTER, SFX_RUMBLE, SFX_CROAK, SFX_CHIRP, SFX_CRITTER, SFX_HITMARK, SFX_PLACE, SFX_COUNT
};

struct MusicState {
    int biome = 0;          // world.h Biome
    float hp = 1.0f;        // 0..1
    float danger = 0.0f;    // 0..1, nearby aggressive mobs
    float night = 0.0f;     // 0 day .. 1 night
    float underwater = 0.0f;
    float paused = 0.0f;
    float altitude = 0.0f;  // 0..1 normalized height
    // ambience
    float wind = 0.3f;      // 0..1 gust strength
    float birds = 0.0f;     // 0..1 birdsong density (day, wooded)
    float insects = 0.0f;   // 0..1 night insects
    float water = 0.0f;     // 0..1 nearby water
    float rain = 0.0f;      // 0..1 rainfall
};

namespace audio {
bool init();
void shutdown();
void play(Sfx s, float vol = 1.0f, float pitch = 1.0f, float pan = 0.0f);
void setMusic(const MusicState& m);
void setVolumes(float master, float music, float sfx);
}

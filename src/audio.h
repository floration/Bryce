#pragma once
// Fully procedural audio: every sound effect and all music is synthesized in code (no audio files).
// Output goes through the Windows built-in waveOut API on a mixer thread.

enum Sfx {
    SFX_SHOOT, SFX_HARVEST_WOOD, SFX_HARVEST_STONE, SFX_HARVEST_ORE, SFX_HARVEST_GEM, SFX_BREAK,
    SFX_MOB_HIT, SFX_MOB_DIE, SFX_HURT, SFX_PICKUP, SFX_JUMP, SFX_LAND, SFX_STEP, SFX_HOP,
    SFX_UI, SFX_SPLASH, SFX_COUNT
};

struct MusicState {
    int biome = 0;          // world.h Biome
    float hp = 1.0f;        // 0..1
    float danger = 0.0f;    // 0..1, nearby aggressive mobs
    float night = 0.0f;     // 0 day .. 1 night
    float underwater = 0.0f;
    float paused = 0.0f;
    float altitude = 0.0f;  // 0..1 normalized height
};

namespace audio {
bool init();
void shutdown();
void play(Sfx s, float vol = 1.0f, float pitch = 1.0f, float pan = 0.0f);
void setMusic(const MusicState& m);
void setVolumes(float master, float music, float sfx);
}

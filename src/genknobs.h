// World-generation knobs: the numbers that shape continents, mountain belts, hills, plains, rivers, lakes,
// features and climate. Defaults are the tuned world; build\worldgen.ini (name = value lines) overrides them and
// the game reloads it live (saving the file regenerates the world around you; F9 forces a reload, Shift+F9 rolls
// a random variation, F10 the next seed). tools\genvary renders many variations side by side without the game.
// Each knob: name, default, and the range a random variation draws from.
#pragma once

#define GEN_KNOBS(K)                                                                                   \
    /* continents */                                                                                   \
    K(cont_amp, 420.0f, 250.0f, 650.0f)        /* height swing of the continental swells */          \
    K(cont_bias, 0.43f, 0.36f, 0.52f)          /* higher = more sea */                                \
    K(cont_scale, 8000.0f, 4000.0f, 14000.0f)  /* continent size, blocks */                           \
    K(cont_warp, 4000.0f, 0.0f, 8000.0f)       /* how much coasts are bent out of round */            \
    K(lowland_cap, 40.0f, 20.0f, 80.0f)        /* interiors flatten above this height */              \
    /* mountain belts */                                                                               \
    K(belt_scale, 7000.0f, 3000.0f, 12000.0f)  /* spacing of the belts, blocks */                     \
    K(belt_warp, 2600.0f, 0.0f, 5000.0f)       /* how much belts wander */                            \
    K(belt_width, 0.05f, 0.02f, 0.10f)         /* belt width */                                       \
    K(belt_width_var, 0.04f, 0.0f, 0.08f)      /* belts widen and narrow by this much */             \
    K(belt_active, 0.30f, 0.15f, 0.45f)        /* lower = more belts are raised */                    \
    K(belt_active_scale, 9000.0f, 4000.0f, 16000.0f)                                                   \
    K(mount_height, 600.0f, 300.0f, 900.0f)    /* main crest height */                                \
    K(mount_spur, 90.0f, 30.0f, 200.0f)        /* spurs and side ridges */                            \
    K(mount_summit, 300.0f, 0.0f, 500.0f)      /* extra on the rare great summits */                  \
    K(ridge_scale, 520.0f, 250.0f, 1000.0f)    /* ridge spacing inside a belt */                      \
    K(massif_mix, 0.7f, 0.0f, 1.0f)            /* broad massifs instead of knife ridges */            \
    /* hills and plains */                                                                             \
    K(hill_scale, 300.0f, 150.0f, 600.0f)                                                              \
    K(hill_thresh, 0.47f, 0.40f, 0.55f)        /* higher = fewer hills */                             \
    K(hill_amp, 480.0f, 200.0f, 800.0f)                                                                \
    K(plains_scale, 2600.0f, 1200.0f, 5000.0f)                                                         \
    K(plains_lo, 0.33f, 0.20f, 0.50f)          /* higher = fewer plains */                            \
    K(plains_flatten, 0.9f, 0.5f, 1.0f)        /* how flat plains get */                              \
    /* rivers and lakes */                                                                             \
    K(river_main_scale, 3200.0f, 1500.0f, 6000.0f)                                                     \
    K(river_stream_scale, 1300.0f, 600.0f, 2500.0f)                                                    \
    K(river_width, 4.5f, 2.5f, 8.0f)           /* main river half width */                            \
    K(lake_chance, 0.45f, 0.0f, 0.8f)                                                                  \
    /* features */                                                                                     \
    K(terrace_lo, 0.68f, 0.55f, 0.9f)          /* higher = fewer terraced districts */                \
    K(spire_chance, 0.13f, 0.0f, 0.3f)                                                                 \
    K(crag_lo, 0.87f, 0.80f, 0.97f)            /* higher = fewer crags */                             \
    K(sinkhole_chance, 0.2f, 0.0f, 0.4f)                                                               \
    K(ravine_lo, 0.55f, 0.40f, 0.80f)          /* higher = fewer ravines */                           \
    K(fjords, 1.0f, 0.0f, 1.0f)                                                                        \
    /* climate */                                                                                      \
    K(temp_scale, 5200.0f, 2500.0f, 10000.0f)                                                          \
    K(temp_amp, 2.4f, 1.0f, 3.5f)                                                                      \
    K(moist_scale, 3800.0f, 2000.0f, 8000.0f)                                                          \
    K(moist_amp, 2.4f, 1.0f, 3.5f)                                                                     \
    K(temp_lapse, 900.0f, 500.0f, 1500.0f)     /* blocks of climb per unit of cooling */

struct GenKnobs {
#define GK_FIELD(n, d, lo, hi) float n = d;
    GEN_KNOBS(GK_FIELD)
#undef GK_FIELD
    // Reads name = value lines (# comments); unknown names are reported in err. Returns false if unreadable.
    bool load(const char* path, char* err = nullptr, int errLen = 0);
    bool save(const char* path, const char* header = nullptr) const;
    // A random variation: each knob moves toward a random point of its range by amount (0 none, 1 anywhere).
    void vary(unsigned rngSeed, float amount);
    bool operator==(const GenKnobs& o) const;
};

// World-generation knobs: the numbers that shape continents, mountain belts, hills, plains, rivers, lakes,
// features and climate. Defaults are the tuned world; build\worldgen.ini (name = value lines) overrides them and
// the game reloads it live (saving the file regenerates the world around you; F9 forces a reload, Shift+F9 rolls
// a random variation, F10 the next seed). tools\genvary renders many variations side by side without the game.
// Each knob: name, default, and the range a random variation draws from.
#pragma once

#define GEN_KNOBS(K)                                                                                   \
    /* continents */                                                                                   \
    K(cont_amp, 220.0f, 150.0f, 500.0f)        /* height swing of the coast noise */                  \
    K(cont_bias, 0.47f, 0.40f, 0.60f)           /* higher = more sea */                                \
    K(cont_scale, 5000.0f, 2500.0f, 10000.0f)  /* coast/inland-sea noise size */                           \
    K(cont_warp, 4000.0f, 0.0f, 8000.0f)       /* how much coasts are bent out of round */            \
    K(seaways, 1.0f, 0.0f, 2.0f)               /* straits joining the seas through low land */        \
    K(coast_jag, 1.6f, 0.0f, 2.0f)            /* raggedness of coastlines: bays, headlands, inlets */\
    K(coast_features, 1.5f, 0.0f, 2.0f)       /* offshore islets, peninsulas, capes and island chains along plate edges */\
    K(seamounts, 1.0f, 0.0f, 2.0f)            /* underwater mountains on the deep floor */\
    K(sandbars, 1.0f, 0.0f, 2.0f)             /* sandbars and barrier islands along calm coasts */\
    K(shelf, 1.0f, 0.0f, 1.0f)                /* wide shallow shelves off calm coasts */\
    K(interior_tilt, 45.0f, 0.0f, 120.0f)     /* plateaus and basins across continent interiors */\
    K(lowland_cap, 40.0f, 20.0f, 80.0f)        /* interiors flatten above this height */              \
    /* world scale */                                                                                  \
    K(world_scale, 0.5f, 0.25f, 1.0f)          /* horizontal size of everything big (1 = original, 0.5 = half): plates,\
                                                  continents, ranges, climate, rivers' spacing; heights unchanged */ \
    /* tectonic plates */                                                                              \
    K(plate_scale, 11000.0f, 6000.0f, 20000.0f) /* plate size, blocks */                              \
    K(plate_size_var, 1.4f, 0.0f, 2.0f)        /* 0 = plates all alike, higher = some huge, some tiny */\
    K(plate_great, 4.0f, 0.0f, 6.0f)          /* how far the rare great plates reach (in plate sizes) */\
    K(plate_great_share, 0.05f, 0.0f, 0.2f)  /* share of plate seeds that are great plates */\
    K(cont_cluster, 6.0f, 2.0f, 12.0f)        /* continents cluster over this many plates */\
    K(cont_cluster_amt, 0.6f, 0.0f, 1.0f)     /* 0 = plates pick continents independently, 1 = continents cluster */\
    K(crust_scale, 4.5f, 1.0f, 6.0f)          /* continental crust patches, in continent-noise sizes */\
    K(plate_warp, 5000.0f, 0.0f, 9000.0f)      /* how much plate edges wander */                      \
    K(plate_land, 0.24f, 0.2f, 0.9f)            /* share of plates that are continental */             \
    K(plate_lift, 150.0f, 30.0f, 250.0f)        /* continental plates stand this far above oceanic */  \
    K(range_width, 2000.0f, 1000.0f, 4000.0f)  /* half width of a collision range */                  \
    K(great_ranges, 0.4f, 0.0f, 2.0f)        /* how many giant ranges (continent collisions only) */\
    K(old_ranges, 1.6f, 0.0f, 2.0f)          /* worn ranges along old seams inside continents */    \
    K(coast_range, 1100.0f, 500.0f, 2000.0f)   /* coastal range distance inland over a subduction */  \
    K(trench_depth, 140.0f, 0.0f, 300.0f)      /* ocean trench off a subducting coast */              \
    K(rift_depth, 70.0f, 0.0f, 160.0f)         /* rift valley depth where plates part on land */      \
    K(rift_width, 900.0f, 300.0f, 2000.0f)                                                             \
    K(fault_depth, 45.0f, 0.0f, 120.0f)        /* fault ravines where plates slide past */            \
    K(interior_lo, 1500.0f, 500.0f, 4000.0f)   /* plains begin this far from a plate edge */          \
    K(interior_hi, 4000.0f, 2000.0f, 9000.0f)  /* ...and are full this far in */                      \
    K(mount_height, 600.0f, 300.0f, 900.0f)    /* main crest height */                                \
    K(mount_spur, 90.0f, 30.0f, 200.0f)        /* spurs and side ridges */                            \
    K(mount_summit, 300.0f, 0.0f, 500.0f)      /* extra on the rare great summits */                  \
    K(ridge_scale, 520.0f, 250.0f, 1000.0f)    /* ridge spacing inside a belt */                      \
    K(massif_mix, 0.7f, 0.0f, 1.0f)            /* broad massifs instead of knife ridges */            \
    /* erosion and weirdness */                                                                        \
    K(erosion_scale, 6000.0f, 2500.0f, 12000.0f) /* size of young / worn regions */                   \
    K(erosion_amount, 1.0f, 0.0f, 2.0f)        /* 0 = all alike, 2 = strong contrast */               \
    K(weird_scale, 6000.0f, 2500.0f, 12000.0f) /* size of strange districts */                        \
    K(hoodoo_lo, 0.79f, 0.55f, 0.90f)          /* higher = rarer hoodoo patches */                    \
    K(weird_lo, 0.70f, 0.5f, 0.85f)             /* higher = fewer strange districts */                 \
    /* volcanism */                                                                                    \
    K(archipelago, 1.0f, 0.0f, 2.0f)          /* island chains and volcanoes in the open ocean */\
    K(volcano_amount, 1.0f, 0.0f, 2.0f)        /* 0 none, 1 normal, 2 a fiery world */                \
    K(hotspot_lo, 0.68f, 0.55f, 0.85f)         /* higher = fewer volcanic hotspots */                 \
    K(volcano_cones, 1.0f, 0.0f, 1.0f)         /* 0 = no true volcanoes, only lava fields and lakes */\
    /* hills and plains */                                                                             \
    K(age_scale, 20000.0f, 8000.0f, 40000.0f)  /* size of geological age provinces */                 \
    K(hill_scale, 300.0f, 150.0f, 600.0f)                                                              \
    K(hill_thresh, 0.47f, 0.40f, 0.55f)        /* higher = fewer hills */                             \
    K(hill_amp, 480.0f, 200.0f, 800.0f)                                                                \
    K(hill_country, 1.0f, 0.0f, 2.0f)         /* rolling hill districts between the plains */          \
    K(plains_scale, 2600.0f, 1200.0f, 5000.0f) /* variety in the plate interiors */                   \
    K(plains_flatten, 0.9f, 0.5f, 1.0f)        /* how flat plains get */                              \
    K(flats, 3.0f, 0.0f, 3.0f)                /* how much open flat building ground */ \
    K(flats_scale, 4000.0f, 1500.0f, 9000.0f)  /* size of open-flat districts */ \
    /* rivers and lakes */                                                                             \
    K(river_main_scale, 3200.0f, 1500.0f, 6000.0f)                                                     \
    K(river_stream_scale, 1300.0f, 600.0f, 2500.0f)                                                    \
    K(river_min_acc, 2.5f, 2.0f, 30.0f)       /* cells of land draining through before a creek shows */ \
    K(canyons, 1.0f, 0.0f, 3.0f)              /* how often big rivers cut deep canyons (rare) */ \
    K(tablelands, 1.0f, 0.0f, 3.0f)           /* high flat-topped plateaus with cliff edges (rare) */ \
    K(river_width, 4.5f, 2.5f, 8.0f)           /* main river half width */                            \
    K(lake_chance, 0.45f, 0.0f, 0.8f)                                                                  \
    /* features */                                                                                     \
    K(terrace_lo, 0.8f, 0.55f, 0.9f)          /* higher = fewer terraced districts */                \
    K(spire_chance, 0.13f, 0.0f, 0.3f)                                                                 \
    K(crag_lo, 0.87f, 0.80f, 0.97f)            /* higher = fewer crags */                             \
    K(sinkhole_chance, 0.07f, 0.0f, 0.4f)                                                               \
    K(ravine_lo, 0.80f, 0.40f, 0.80f)          /* higher = fewer ravines */                           \
    K(fjords, 1.0f, 0.0f, 1.0f)                                                                        \
    /* climate */                                                                                      \
    K(temp_scale, 20800.0f, 8000.0f, 40000.0f)                                                          \
    K(temp_amp, 1.7f, 1.0f, 3.5f)                                                                      \
    K(moist_scale, 15200.0f, 6000.0f, 32000.0f)                                                          \
    K(moist_amp, 2.4f, 1.0f, 3.5f)                                                                     \
    K(rain_geo, 1.0f, 0.0f, 1.5f)              /* 0 = moisture is pure noise, 1 = wet coasts, dry interiors, rain shadows */\
    K(clim_size_var, 1.0f, 0.0f, 1.0f)        /* 0 = climate zones all one size, 1 = some regions fine-grained */\
    K(ocean_temper, 1.0f, 0.0f, 1.0f)         /* the sea evens temperature: mild coasts, extreme interiors */ \
    K(temp_lapse, 900.0f, 500.0f, 1500.0f)     /* blocks of climb per unit of cooling */ \
    K(year_days, 32.0f, 8.0f, 120.0f)          /* world days in a year (four seasons) */ \
    K(year_start, 0.3f, 0.0f, 1.0f)            /* where in the year a new world starts (0 midwinter, 0.25 spring, 0.5 midsummer) */ \
    K(season_amp, 1.0f, 0.0f, 2.0f)            /* how strong the seasons are (0 none) */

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

// Crops and trees, headless part (phase 8): what each crop likes and how fast it grows in given conditions. The
// world side (tilling, planting, growth over time, trees from saplings, the quern) is in farm.cpp.
#include "build.h"
#include <algorithm>
#include <cmath>

//                                  name          tMin   tLo   tHi   tMax  rLo   rHi  tender paddy days
const CropDef CROP_DEF[FARM_CROPS] = {
    {"Wheat",      0.25f, 0.35f, 0.60f, 0.75f, 0.25f, 0.60f, false, false, 4},
    {"Barley",     0.20f, 0.30f, 0.55f, 0.72f, 0.20f, 0.60f, false, false, 3},
    {"Flax",       0.25f, 0.35f, 0.60f, 0.72f, 0.30f, 0.70f, false, false, 4},
    {"Cotton",     0.45f, 0.60f, 0.80f, 0.90f, 0.20f, 0.55f, true,  false, 5},
    {"Potatoes",   0.20f, 0.30f, 0.55f, 0.68f, 0.35f, 0.75f, true,  false, 4},
    {"Carrots",    0.20f, 0.30f, 0.55f, 0.70f, 0.30f, 0.70f, false, false, 3},
    {"Beans",      0.35f, 0.45f, 0.70f, 0.80f, 0.30f, 0.70f, true,  false, 3},
    {"Rice",       0.50f, 0.60f, 0.85f, 0.95f, 0.60f, 1.00f, true,  true,  5},
    {"Maize",      0.40f, 0.50f, 0.75f, 0.85f, 0.35f, 0.75f, true,  false, 5},
    {"Squash",     0.40f, 0.50f, 0.75f, 0.85f, 0.35f, 0.75f, true,  false, 4},
    {"Sugar cane", 0.55f, 0.65f, 0.90f, 0.98f, 0.50f, 0.95f, true,  false, 6},
    {"Coffee",     0.55f, 0.62f, 0.80f, 0.90f, 0.50f, 0.90f, true,  false, 6},
    {"Cacao",      0.60f, 0.68f, 0.90f, 0.98f, 0.60f, 1.00f, true,  false, 6},
    {"Grapes",     0.38f, 0.45f, 0.68f, 0.78f, 0.20f, 0.55f, false, false, 6},
    {"Hops",       0.28f, 0.35f, 0.55f, 0.68f, 0.35f, 0.70f, false, false, 5},
};
// (saplings: any tree, in a mild season)
static const CropDef SAPLING_DEF = {"Sapling", 0.18f, 0.30f, 0.75f, 0.92f, 0.15f, 1.0f, false, false, 5};

static float band(float v, float lo0, float lo1, float hi1, float hi0) {
    if (v <= lo0 || v >= hi0) return 0;
    if (v < lo1) return (v - lo0) / (lo1 - lo0);
    if (v > hi1) return (hi0 - v) / (hi0 - hi1);
    return 1;
}
// Rain the plot gets: the place's rain, or what water close by makes up (a watered field counts as moist).
static float rainOf(const CropDef& d, const GrowCond& c) { return c.watered ? std::max(c.rain, d.paddy ? d.rLo + 0.01f : std::min(d.rHi, 0.55f)) : c.rain; }

GrowRate cropRate(int crop, const GrowCond& c) {
    const CropDef& d = crop < 0 ? SAPLING_DEF : CROP_DEF[crop];
    GrowRate r{};
    r.dies = d.tender && c.frost;
    r.tempF = band(c.temp, d.tMin, d.tLo, d.tHi, d.tMax);
    float rain = rainOf(d, c);
    // too dry slows it a lot, too wet only somewhat; a paddy crop without standing water nearby barely grows
    r.rainF = rain < d.rLo ? std::max(0.15f, rain / d.rLo) : rain > d.rHi ? std::max(0.5f, 1 - (rain - d.rHi) * 2) : 1.0f;
    if (d.paddy && !c.watered) r.rainF = std::min(r.rainF, 0.25f);
    r.perDay = r.dies ? 0 : r.tempF * r.rainF / d.days * (crop < 0 ? 1.0f : 0.35f + 0.65f * std::min(1.2f, c.fert));
    if (crop >= 0) r.perDay *= std::min(1.0f, std::max(0.0f, c.light));  // (crops rest in midwinter's short days)
    return r;
}

std::string growReason(int crop, const GrowCond& c, float progress) {
    const CropDef& d = crop < 0 ? SAPLING_DEF : CROP_DEF[crop];
    GrowRate r = cropRate(crop, c);
    std::string n = d.name;
    if (progress >= 1 && crop >= 0) return n + ": ripe. Break it to harvest (it gives seed to plant again).";
    if (r.dies) return n + ": the frost is killing it. It's a tender crop: plant it when it's warmer.";
    std::string why;
    if (crop >= 0 && c.light < 0.05f && !r.dies) return n + ": resting. The midwinter days are too short for crops; a lit grow light beside it, or a greenhouse, keeps things growing.";
    if (r.tempF <= 0) why = c.temp < d.tMin ? "too cold to grow at all" : "too hot to grow at all";
    else if (r.tempF < 0.7f) why = c.temp < d.tLo ? "a bit cold, growing slowly" : "a bit hot, growing slowly";
    if (crop >= 0 && c.light < 0.7f) why += std::string(why.empty() ? "" : "; ") + "the short winter days slow it";
    if (d.paddy && !c.watered) why += std::string(why.empty() ? "" : "; ") + "rice wants water right beside the field";
    else if (r.rainF < 0.7f) why += std::string(why.empty() ? "" : "; ") + (rainOf(d, c) < d.rLo ? "too dry: dig a ditch so water is within 4 blocks" : "too wet here");
    if (crop >= 0 && c.fert < 0.6f) why += std::string(why.empty() ? "" : "; ") + "the soil is worn out: dig in compost, or grow beans on it a season";
    if (why.empty()) why = "growing well";
    if (r.perDay > 0) {
        float days = (1 - progress) / r.perDay;
        char b[64];
        snprintf(b, sizeof b, " (about %.1f days to %s)", days, crop < 0 ? "a tree" : "ripe");
        why += b;
    }
    return n + ": " + why + ".";
}

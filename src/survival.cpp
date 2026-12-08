// Survival needs: the rules (see survival.h). All rates are from the design doc "Bryce survival needs", per real
// minute on the 24-minute day, at Normal difficulty.
#include "survival.h"
#include "lang.h"  // (TRN: the names below are translated where they are shown)
#include "content.h"
#include "blocks.h"
#include "build.h"  // (bread, phase 8)
#include "unique_data.h"
#include <algorithm>
#include <cmath>
#include <cstring>

namespace surv {

static float clamp01(float v) { return v < 0 ? 0 : v > 1 ? 1 : v; }
static float clampN(float v, float lo = 0, float hi = 100) { return v < lo ? lo : v > hi ? hi : v; }
static float smooth(float a, float b, float x) { float t = clamp01((x - a) / (b - a)); return t * t * (3 - 2 * t); }

// ---------------- difficulty ----------------
const char* diffName(int d) {
    static const char* N[DIFF_N] = {TRN("Peaceful"), TRN("Easy"), TRN("Normal"), TRN("Expert"), TRN("Master")};
    return N[d >= 0 && d < DIFF_N ? d : NORMAL];
}
const DiffRules& diffRules(int d) {
    static const DiffRules R[DIFF_N] = {
        //  needs  damage  sick  weak  pred  neutrals  keep
        {0.0f, 1.0f, 0.0f, 0.0f, 0, false, 2},   // Peaceful: nothing attacks, only health counts, nothing lost
        {0.5f, 0.5f, 0.5f, 0.5f, 3, false, 1},   // Easy
        {1.0f, 1.0f, 1.0f, 1.0f, 5, false, 0},   // Normal
        {1.5f, 1.5f, 1.5f, 1.5f, 6, true, 0},    // Expert
        {2.0f, 2.0f, 2.0f, 2.0f, 8, true, 0},    // Master
    };
    return R[d >= 0 && d < DIFF_N ? d : NORMAL];
}
float diffRate(int d) { return diffRules(d).needs; }

// ---------------- the day ----------------
float daylightFrac(float yearT) {
    float c = -std::cos(6.2831853f * yearT);  // -1 midwinter .. +1 midsummer
    return (12.0f + 8.0f * c) / 24.0f;        // 4 .. 20 minutes of the 24
}
float sunriseClock(float yearT) { return 0.5f - daylightFrac(yearT) * 0.5f; }
float sunsetClock(float yearT) { return 0.5f + daylightFrac(yearT) * 0.5f; }
float sunTime(float t, float yearT) {
    float f = daylightFrac(yearT), rise = 0.5f - f * 0.5f, set = 0.5f + f * 0.5f;
    t -= std::floor(t);
    if (t >= rise && t <= set) return 0.25f + 0.5f * (t - rise) / f;
    float n = t > set ? t - set : t + 1 - set;  // into the night
    float s = 0.75f + 0.5f * n / (1 - f);
    return s - std::floor(s);
}

// ---------------- names ----------------
const char* needName(int n) {
    static const char* N[NEED_N] = {TRN("Health"), TRN("Food"), TRN("Water"), TRN("Rest"), TRN("Salt"), TRN("Diet"), TRN("Warmth"), TRN("Air")};
    return N[n >= 0 && n < NEED_N ? n : 0];
}
const char* sickName(int s) {
    static const char* N[SICK_N] = {TRN("Stomach upset"), TRN("Food poisoning"), TRN("Mushroom poisoning"), TRN("Severe mushroom poisoning"), TRN("Venom"),
                                    TRN("Infected wound"), TRN("Fever"), TRN("Heatstroke"), TRN("Blood poisoning")};
    return N[s >= 0 && s < SICK_N ? s : 0];
}
const char* groupName(int g) { static const char* N[3] = {TRN("staples"), TRN("protein"), TRN("produce")}; return N[g % 3]; }
const char* tempName(float t) {
    return t < 8 ? TRN("very cold") : t < 20 ? TRN("cold") : t < 35 ? TRN("cool") : t <= 65 ? TRN("normal") : t <= 80 ? TRN("warm") : t <= 92 ? TRN("hot") : TRN("very hot");
}

State::State() { shown = (1 << N_HEALTH) | (1 << N_FOOD) | (1 << N_WATER) | (1 << N_TEMP); }

float vitamins(const State& s) { return std::min({s.staple, s.protein, s.produce}); }
int lowGroup(const State& s) { return s.staple <= s.protein && s.staple <= s.produce ? 0 : s.protein <= s.produce ? 1 : 2; }
bool hasSick(const State& s, int kind) { for (auto& k : s.sick) if (k.kind == kind) return true; return false; }
float sickLeft(const State& s, int kind) { for (auto& k : s.sick) if (k.kind == kind) return k.left; return 0; }
void cure(State& s, int kind) { s.sick.erase(std::remove_if(s.sick.begin(), s.sick.end(), [&](const Sickness& k) { return k.kind == kind; }), s.sick.end()); }
float sickChance(const State& s, float p) { return std::min(1.0f, p * diffRules(s.diff).sickness); }

// How long each sickness lasts (seconds; < 0 until treated), and the first-time line that teaches its cause.
static float sickLength(int k) {
    switch (k) {
    case S_UPSET: return 60; case S_FOOD_POISON: return 180; case S_MUSH_MILD: return 120; case S_MUSH_SEVERE: return 150;
    case S_VENOM: return 20; case S_FEVER: return 1440; case S_WOUND: case S_HEATSTROKE: case S_BLOOD_POISON: return -1;
    }
    return 60;
}
static const char* sickLine(int k) {
    switch (k) {
    case S_UPSET: return "Your stomach is upset. Still lowland water isn't always clean.";
    case S_FOOD_POISON: return "You feel sick. Something you ate was bad. Cook meat on a fire.";
    case S_MUSH_MILD: return "The world swims. That mushroom was not a good one.";
    case S_MUSH_SEVERE: return "Something you ate is very wrong. Crushed charcoal might stop it, soon.";
    case S_VENOM: return "Venom! It burns and slows you.";
    case S_WOUND: return "The bite is getting infected. A bandage would stop it.";
    case S_FEVER: return "You have a fever. Sleep warm, drink, and wait it out.";
    case S_HEATSTROKE: return "Heatstroke! Get into shade, drink, or swim.";
    case S_BLOOD_POISON: return "The wound has gone bad: blood poisoning. Bandage it and rest.";
    }
    return "";
}
void addSick(State& s, int kind, std::vector<std::string>& msgs, float scale) {
    if (s.diff == PEACEFUL) return;
    float len = sickLength(kind);
    if (len > 0) {
        float v = vitamins(s);
        len *= scale * (v < 10 ? 1.5f : (s.staple > 60 && s.protein > 60 && s.produce > 60) ? 0.75f : 1.0f);
    }
    for (auto& k : s.sick)
        if (k.kind == kind) {  // again: the timer starts over (a second dose of a mild mushroom turns severe)
            if (kind == S_MUSH_MILD) { k.kind = S_MUSH_SEVERE; k.left = sickLength(S_MUSH_SEVERE); k.age = 0; msgs.push_back(sickLine(S_MUSH_SEVERE)); return; }
            if (len > 0) k.left = std::max(k.left, len);
            return;
        }
    Sickness n;
    n.kind = (uint8_t)kind;
    n.left = len;
    s.sick.push_back(n);
    msgs.push_back(sickLine(kind));
}

// ---------------- one frame ----------------
static void unlock(State& s, int n, std::vector<std::string>& center) {
    if (s.shown & (1u << n)) return;
    s.shown |= (uint16_t)(1u << n);
    s.newTag[n] = 25;
    switch (n) {
    case N_REST: center.push_back("New need: Rest. Sleep in a bed, or nap anywhere."); break;
    case N_SALT: center.push_back("New need: Salt. Meat, fish, shellfish or a pinch of salt."); break;
    case N_DIET: center.push_back("New need: Diet. Eat staples, protein and produce, not just one."); break;
    default: break;
    }
}
static void lowHint(State& s, int n, float v, const char* line, std::vector<std::string>& msgs) {
    uint16_t bit = (uint16_t)(1u << n);
    if (v > 50) s.warned &= (uint16_t)~bit;
    else if (!(s.warned & bit)) { s.warned |= bit; msgs.push_back(line); }
}

void tick(State& s, const Activity& a, float dt, Effects& e, std::vector<std::string>& msgs, std::vector<std::string>& center, float rnd) {
    e = Effects{};
    for (auto& t : s.newTag) t = std::max(0.0f, t - dt);
    if (s.diff == PEACEFUL) {  // only health: every other need counts as full
        s.hunger = s.thirst = s.rest = 100; s.salt = 70; s.staple = s.protein = s.produce = 70; s.air = 100; s.temp = 50;
        s.sick.clear(); s.wet = 0; s.weakT = 0; s.weak = 0;
        s.shown = 1 << N_HEALTH;
        e.regen = 0.5f;
        return;
    }
    s.shown |= (1 << N_FOOD) | (1 << N_WATER) | (1 << N_TEMP);
    const float rate = diffRate(s.diff), m = dt / 60.0f;  // per-minute rates x this
    const bool hot = s.temp > 65, cold = s.temp < 35, hard = a.sprint || a.swim || a.work;
    const bool wellFed = s.staple > 60 && s.protein > 60 && s.produce > 60;
    const float vit = vitamins(s);
    bool fever = hasSick(s, S_FEVER) || hasSick(s, S_BLOOD_POISON), poison = hasSick(s, S_FOOD_POISON);
    float sickHunger = 1, sickThirst = 1;
    for (auto& k : s.sick) {
        if (k.kind == S_UPSET) sickThirst *= 1.5f;
        if (k.kind == S_FOOD_POISON) sickThirst *= 2;
        if (k.kind == S_FEVER || k.kind == S_BLOOD_POISON) { sickThirst *= 2; sickHunger *= 1.25f; }
        if (k.kind == S_HEATSTROKE) sickThirst *= 2;
    }
    const float weakMul = s.weakT > 0 ? 1.25f : 1.0f;
    // hunger: 2 a minute; effort, cold, low salt, exhaustion, bad air and sickness make it fall faster
    float hm = 1;
    if (a.sprint) hm *= 2.5f;
    if (a.swim) hm *= 2;
    if (a.work) hm *= 1.75f;
    if (cold) hm *= 1.5f;
    if (s.salt < 30) hm *= 1.25f;
    if (s.rest < 10) hm *= 1.2f;
    if (s.air < 40) hm *= 1.25f;
    if (wellFed) hm *= 0.9f;
    hm *= sickHunger * weakMul;
    s.hunger = clampN(s.hunger - (2.0f * hm * m + 0.15f * a.jumps) * rate);
    // thirst: 4 a minute; effort, heat, too much salt, sickness
    float tm = 1;
    if (a.sprint || a.swim) tm *= 1.5f;
    if (a.work) tm *= 1.25f;
    if (hot) tm *= 1.75f;
    if (s.salt > 85) tm *= 1.5f;
    if (s.air < 40) tm *= 1.25f;
    tm *= sickThirst * weakMul;
    s.thirst = clampN(s.thirst - 4.0f * tm * m * rate);
    // rest: 1.5 a minute awake (35 a world day)
    float rm = a.night ? 1.25f : 1.0f;
    if (hard) rm *= 1.5f;
    if (fever || poison || s.air < 70) rm *= 1.5f;
    s.rest = clampN(s.rest - 1.5f * rm * m * rate);
    // salt: 10 a world day, sweat takes more
    float sm = (hard ? 2.0f : 1.0f) * (hot ? 2.0f : 1.0f);
    s.salt = clampN(s.salt - 10.0f / 24.0f * sm * m * rate);
    // the diet groups: 17 a world day each
    float vd = 17.0f / 24.0f * m * rate;
    s.staple = clampN(s.staple - vd); s.protein = clampN(s.protein - vd); s.produce = clampN(s.produce - vd);

    // wet: soaked in water or rain; dries in 2 minutes (30 s by a fire)
    if (a.inWater || a.rainOn) s.wet = 1;
    else s.wet = std::max(0.0f, s.wet - dt / (a.nearFire ? 30.0f : 120.0f));
    // body temperature drifts toward how warm the spot feels, 1 point every 6 s (twice as fast wet)
    s.felt = a.feltTemp - (s.wet > 0 ? 15 : 0);
    float step = dt / 6.0f * (s.wet > 0 ? 2.0f : 1.0f);
    if (std::fabs(s.felt - s.temp) <= step) s.temp = s.felt;
    else s.temp += s.felt > s.temp ? step : -step;
    s.temp = clampN(s.temp);
    // air: falls in bad air, refills 15 a second in open air (thin air holds it at 70)
    float wasAir = s.air;
    if (a.airDrain > 0) s.air = clampN(s.air - a.airDrain * dt);
    else s.air = std::min(a.airCap, s.air + 15 * dt);
    if (s.air > a.airCap) s.air = std::max(a.airCap, s.air - 15 * dt);
    if (s.air < 100 && (s.air < wasAir || s.air < 99)) s.shown |= 1 << N_AIR; else s.shown &= (uint16_t)~(1u << N_AIR);

    // unlocking: rest at its first low, salt when it leaves the healthy band, diet when a group runs poor
    if (s.rest < 50) unlock(s, N_REST, center);
    if (s.salt < 30 || s.salt > 85) unlock(s, N_SALT, center);
    if (vit < 25) unlock(s, N_DIET, center);
    // the first warning, once each time a need falls past 50
    lowHint(s, N_FOOD, s.hunger, "Your stomach growls.", msgs);
    lowHint(s, N_WATER, s.thirst, "Your mouth is dry.", msgs);
    if (s.shown & (1 << N_REST)) lowHint(s, N_REST, s.rest + 25, "You're getting tired.", msgs);  // (at 25: tired)
    {   // salt: a band (low below 30, too salty above 85)
        uint16_t bit = 1 << N_SALT;
        if (s.salt >= 30 && s.salt <= 85) s.warned &= (uint16_t)~bit;
        else if (!(s.warned & bit)) { s.warned |= bit; msgs.push_back(s.salt < 30 ? "Your muscles cramp: you need salt." : "Too salty: you're thirstier."); }
    }
    {
        uint16_t bit = 1 << N_DIET;
        if (vit > 30) s.warned &= (uint16_t)~bit;
        else if (vit < 25 && !(s.warned & bit)) {
            s.warned |= bit;
            int g = lowGroup(s);
            msgs.push_back(g == 0 ? "You need staples: roots, grain, beans or nuts." : g == 1 ? "You need protein: meat, fish, eggs or beans." : "You need fruit or greens.");
        }
    }
    {
        uint16_t bit = 1 << N_TEMP;
        if (s.temp >= 35 && s.temp <= 65) s.warned &= (uint16_t)~bit;
        else if (!(s.warned & bit)) { s.warned |= bit; msgs.push_back(s.temp < 35 ? "You're getting cold. Find shelter or a fire." : "You're getting hot. Find shade and water."); }
    }

    // sicknesses: timers, their effects, and how each can kill
    float sickDmg = 0;
    const char* sickWhy = nullptr;
    auto dot = [&](float per, const char* why) { sickDmg += dt / per; sickWhy = why; };
    bool feverNow = false;
    for (auto& k : s.sick) {
        k.age += dt;
        k.tick += dt;
        switch (k.kind) {
        case S_UPSET:
            if (k.age < dt * 1.5f) s.hunger = clampN(s.hunger - 10);
            if (s.hunger < 10 || s.thirst < 10) dot(20, "You wasted away, sick and starving.");
            break;
        case S_FOOD_POISON:
            if (k.tick >= 30) { k.tick = 0; s.hunger = clampN(s.hunger - 8); s.thirst = clampN(s.thirst - 6); msgs.push_back("You throw up."); }
            if (s.thirst < 25) dot(10, "Food poisoning dried you out.");
            break;
        case S_MUSH_MILD:
            if (k.age < dt * 1.5f) s.hunger = clampN(s.hunger - 10);
            e.wobble = std::max(e.wobble, 0.7f);
            dot(15, "The mushroom poisoned you.");
            break;
        case S_MUSH_SEVERE:
            if (k.age > 30) dot(3, "Death cap poisoning.");
            break;
        case S_VENOM:
            dot(2, "The venom killed you.");
            break;
        case S_WOUND:
            if (k.age > 60 && !hasSick(s, S_FEVER)) feverNow = true;
            if (k.age > 1440) { k.kind = S_BLOOD_POISON; k.age = 0; msgs.push_back(sickLine(S_BLOOD_POISON)); }
            break;
        case S_BLOOD_POISON:
            dot(6, "Blood poisoning.");
            break;
        case S_FEVER:
            e.wobble = std::max(e.wobble, 0.35f);
            if (s.temp > 80 || s.temp < 20) dot(15, "The fever took you.");
            break;
        case S_HEATSTROKE:
            e.wobble = std::max(e.wobble, 0.5f);
            if (k.age > 120) dot(8, "Heatstroke.");
            if (s.temp < 80 && s.thirst > 50) k.left = 0.01f;
            break;
        }
        if (k.left > 0) k.left = std::max(0.0f, k.left - dt);
    }
    // a sickness with a timer ends when it runs out; the "until treated" ones (left < 0) stay
    s.sick.erase(std::remove_if(s.sick.begin(), s.sick.end(), [](const Sickness& k) { return k.left == 0; }), s.sick.end());
    if (feverNow) addSick(s, S_FEVER, msgs);  // (an infected wound turns to fever after a minute)
    // heatstroke: hot with thirst below 25 for over a minute; a chill: wet and cold for 3 minutes gives a fever
    if (s.temp > 80 && s.thirst < 25) s.heatT += dt; else s.heatT = 0;
    if (s.heatT > 60 && !hasSick(s, S_HEATSTROKE)) addSick(s, S_HEATSTROKE, msgs);
    if (s.wet > 0 && s.temp < 20) s.coldWetT += dt; else s.coldWetT = std::max(0.0f, s.coldWetT - dt);
    if (s.coldWetT > 180 && !hasSick(s, S_FEVER)) { s.coldWetT = 0; if (rnd < sickChance(s, 0.5f)) addSick(s, S_FEVER, msgs); }

    // need damage (never more than 1 point every 2 seconds together)
    float need = 0;
    if (s.hunger <= 0) { s.graceFood += dt; if (s.graceFood > 60) { need += dt / 6; s.cause = C_HUNGER; } } else s.graceFood = 0;
    if (s.thirst <= 0) { s.graceWater += dt; if (s.graceWater > 30) { need += dt / 4; s.cause = C_THIRST; } } else s.graceWater = 0;
    if (s.salt < 10) { s.saltSickT += dt; if (s.saltSickT > DAY_LEN) { need += dt / 10; s.cause = C_SALT; } } else s.saltSickT = 0;
    if (s.temp < 8) { need += dt / 5; s.cause = C_COLD; }
    if (s.temp > 92) { need += dt / 5; s.cause = C_HEAT; }
    need = std::min(need, dt * 0.5f);
    float airDmg = s.air <= 0 ? 2 * dt : 0;
    e.damage = need + airDmg + sickDmg;
    if (airDmg > 0) { s.cause = C_AIR; e.killer = "You choked on bad air."; }
    else if (sickDmg > 0 && sickDmg >= need) { s.cause = C_SICK; e.killer = sickWhy; }
    else if (need > 0) {
        e.killer = s.cause == C_HUNGER ? "You starved." : s.cause == C_THIRST ? "You died of thirst." : s.cause == C_SALT ? "Salt sickness killed you." :
                   s.cause == C_COLD ? "You froze to death." : "You died of the heat.";
    }

    // one penalty at a time: the worst need's slower work or walking
    struct Pen { float move, work; };
    Pen best{1, 1};
    auto pen = [&](float mv, float wk) { if (std::min(mv, wk) < std::min(best.move, best.work)) best = {mv, wk}; };
    if (s.hunger < 25) pen(1, 0.8f);
    if (s.thirst < 25) pen(0.9f, 1);
    if (s.salt < 10) pen(0.85f, 0.85f); else if (s.salt < 30) pen(1, 0.85f);
    if (s.temp < 20 && s.temp >= 8) pen(0.9f, 0.9f);
    if (s.air < 15) pen(0.75f, 1);
    if (s.rest < 25) pen(1, 0.9f);
    if (hasSick(s, S_VENOM)) pen(0.8f, 1);
    if (hasSick(s, S_HEATSTROKE)) pen(0.85f, 1);
    e.moveMul = best.move; e.workMul = best.work;
    // the view
    if (s.temp < 20) e.shiver = s.temp < 8 ? 1.0f : 0.5f;
    if (s.salt < 10) e.wobble = std::max(e.wobble, 0.25f);
    e.dim = s.air < 40 ? smooth(40, 0, s.air) : 0;
    if (s.rest < 10) {
        s.blinkT -= dt;
        if (s.blinkT < -1) s.blinkT = 30;
        e.blink = s.blinkT < 0 ? 1 - std::fabs(s.blinkT + 0.5f) * 2 : 0;
    } else s.blinkT = 30;
    e.collapse = s.rest <= 0;
    // health: regenerates 0.5 a second only fed, watered and well
    e.maxHp = maxHealth(s);
    bool regen = s.hunger > 30 && s.thirst > 30 && s.sick.empty() && s.air >= 40 && s.rest >= 10 && s.weakT <= 0;
    e.regen = regen ? 0.5f * (wellFed ? 1.5f : vit < 10 ? 0.25f : vit < 25 ? 0.5f : 1.0f) : 0;
    // weakened (after dying) wears off after a world day
    if (s.weakT > 0) { s.weakT -= dt; if (s.weakT <= 0) { s.weak = 0; msgs.push_back("You feel your strength come back."); } }
    (void)a.hp;
}

void healed(State& s, float hp) { if (hp > 0 && s.diff != PEACEFUL) s.hunger = clampN(s.hunger - 0.1f * hp); }

float maxHealth(const State& s) {
    float m = 100;
    if (s.diff != PEACEFUL && vitamins(s) < 10) m = 70;
    if (s.weakT > 0) m = std::min(m, s.weak >= 3 ? 30.0f : s.weak == 2 ? 45.0f : 60.0f);
    return m;
}

// ---------------- food and drink ----------------
//                                 hunger thirst  S    P    F   salt  risk           chance rich
static const Food F_RED_RAW      {15,   0,     0,  15,  0,   1,  S_FOOD_POISON, 0.20f, false};
static const Food F_WHITE_RAW    {12,   0,     0,  12,  0,   1,  S_FOOD_POISON, 0.20f, false};
static const Food F_ORGAN_RAW    {12,   0,     0,  10,  8,   1,  S_FOOD_POISON, 0.35f, false};
static const Food F_FISH_RAW     {12,   0,     0,  15,  0,   2,  S_FOOD_POISON, 0.15f, false};
static const Food F_FAT          { 8,   0,     0,   0,  0,   0,  0, 0, true};
static const Food F_GRUB_RAW     { 6,   0,     0,   6,  0,   1,  S_FOOD_POISON, 0.10f, false};
static const Food F_HONEY        {12,   0,     0,   0,  5,   0,  0, 0, true};
static const Food F_BERRIES      { 6,   3,     0,   0, 10,   0,  0, 0, false};
static const Food F_FRUIT        {10,   8,     0,   0, 15,   0,  0, 0, false};
static const Food F_ROOT_RAW     {10,   0,    12,   0,  0,   0,  0, 0, false};
static const Food F_BEANS_RAW    { 5,   0,     5,   5,  0,   0,  S_UPSET, 0.30f, false};
static const Food F_GRAIN_RAW    { 4,  -1,     6,   0,  0,   0,  0, 0, false};
static const Food F_NUTS         { 8,   0,     3,   7,  2,   0,  0, 0, true};   // (v98: picked from trees)
static const Food F_COCONUT      {10,   8,     0,   2,  6,   0,  0, 0, true};
static const Food F_BREAD        {22,  -2,    24,   2,  0,   1,  0, 0, false};  // (phase 8: flour baked on a campfire)
static const Food F_SQUASH       { 8,   3,     4,   0, 10,   0,  0, 0, false};
static const Food F_CANE         { 4,   4,     0,   0,  2,   0,  0, 0, true};
static const Food F_MUSHROOM     { 6,   0,     0,   0, 10,   0,  0, 0, false};
static const Food F_MUSH_BAD     { 4,   0,     0,   0,  0,   0,  S_MUSH_MILD, 1.0f, false};
static const Food F_DEATH_CAP    { 4,   0,     0,   0,  0,   0,  S_MUSH_SEVERE, 1.0f, false};
static const Food F_EGG          {15,   0,     0,  15,  0,   2,  S_FOOD_POISON, 0.10f, false};
static const Food F_SEAFOOD      {12,   0,     0,  12,  0,   5,  S_FOOD_POISON, 0.15f, false};
static const Food F_DROP_FOOD    {15,   0,     0,  12,  0,   2,  S_FOOD_POISON, 0.10f, false};
// cooked on the campfire (the design's food table)
static const Food F_RED_COOKED   {35,   0,     0,  20,  0,   3,  0, 0, false};
static const Food F_FOWL_COOKED  {30,   0,     0,  20,  0,   3,  0, 0, false};
static const Food F_ORGAN_COOKED {20,   0,     0,  15, 10,   3,  0, 0, false};
static const Food F_FISH_COOKED  {25,   0,     0,  20,  0,   4,  0, 0, false};
static const Food F_GRUB_ROAST   {10,   0,     0,  10,  0,   1,  0, 0, false};
static const Food F_ROAST_VEG    {20,   0,    20,   0,  0,   0,  0, 0, false};
static const Food F_BEANS_COOKED {15,   0,    10,  10,  0,   0,  0, 0, false};
static const Food F_GRAIN_PARCH  {12,  -2,    15,   0,  0,   0,  0, 0, false};
static const Food F_MUSH_COOKED  {10,   0,     0,   0, 15,   0,  0, 0, false};
static const Food F_STEW         {50,  30,    15,  15, 15,   4,  0, 0, false};

const Food* foodOf(int item) {
    if (const Food* c = contentFood(item)) return c;  // (the tech tree's food, drink and medicine, content.h)
    switch (item) {
    case IT_COOKED_MEAT: return &F_RED_COOKED;
    case IT_COOKED_FOWL: return &F_FOWL_COOKED;
    case IT_COOKED_ORGAN: return &F_ORGAN_COOKED;
    case IT_COOKED_FISH: return &F_FISH_COOKED;
    case IT_ROAST_GRUBS: return &F_GRUB_ROAST;
    case IT_ROAST_ROOTS: return &F_ROAST_VEG;
    case IT_COOKED_BEANS: return &F_BEANS_COOKED;
    case IT_PARCHED_GRAIN: return &F_GRAIN_PARCH;
    case IT_COOKED_MUSHROOMS: return &F_MUSH_COOKED;
    case IT_STEW: return &F_STEW;
    case IT_RAW_MEAT: return &F_RED_RAW;
    case IT_WHITE_MEAT: case IT_DARK_MEAT: return &F_WHITE_RAW;
    case IT_ORGAN_MEAT: return &F_ORGAN_RAW;
    case IT_RAW_FISH: return &F_FISH_RAW;
    case IT_FAT: case IT_BLUBBER: return &F_FAT;
    case IT_GRUB: return &F_GRUB_RAW;
    case IT_HONEYCOMB: return &F_HONEY;
    case IT_BERRIES: return &F_BERRIES;
    case blockItem(B_WILD_GRAPES): return &F_FRUIT;
    case blockItem(B_WILD_POTATO): case blockItem(B_WILD_CARROT): return &F_ROOT_RAW;
    case blockItem(B_WILD_BEANS): return &F_BEANS_RAW;
    case blockItem(B_WILD_WHEAT): case blockItem(B_WILD_BARLEY): case blockItem(B_WILD_RICE): case blockItem(B_WILD_MAIZE): return &F_GRAIN_RAW;
    case blockItem(B_WILD_SQUASH): return &F_SQUASH;
    case IT_BREAD: return &F_BREAD;
    case IT_APPLE: case IT_CHERRIES: case IT_OLIVES: case IT_DATES: case IT_BANANA: return &F_FRUIT;
    case IT_NUTS: return &F_NUTS;
    case IT_COCONUT: return &F_COCONUT;
    case blockItem(B_SUGAR_CANE): return &F_CANE;
    case blockItem(B_BUTTON_MUSHROOM): case blockItem(B_FIELD_MUSHROOM): case blockItem(B_MOREL): case blockItem(B_CHANTERELLE):
    case blockItem(B_PORCINI): case blockItem(B_OYSTER_MUSHROOM): case blockItem(B_INKCAP): case blockItem(B_PUFFBALL): return &F_MUSHROOM;
    case blockItem(B_FLY_AGARIC): case blockItem(B_BLUE_GLOWCAP): case blockItem(B_DEEP_PURPLECAP): case blockItem(B_GHOST_FUNGUS): case blockItem(B_GLOWCAP): return &F_MUSH_BAD;
    case blockItem(B_DEATH_CAP): return &F_DEATH_CAP;
    }
    if (item >= ID_UNIQUE && item < ID_UNIQUE + (int)(sizeof(UNIQUE_DROPS) / sizeof(UNIQUE_DROPS[0]))) {
        const UniqueDrop& u = UNIQUE_DROPS[item - ID_UNIQUE];
        if (strcmp(u.use, "food") != 0) return nullptr;
        if (strstr(u.name, "egg") || strstr(u.name, "Egg") || strstr(u.name, "roe")) return &F_EGG;
        if (strstr(u.name, "Crab") || strstr(u.name, "Lobster") || strstr(u.name, "Shrimp") || strstr(u.name, "Trepang") || strstr(u.name, "fin")) return &F_SEAFOOD;
        return &F_DROP_FOOD;
    }
    return nullptr;
}

bool eat(State& s, int item, std::vector<std::string>& msgs, float rnd) {
    const Food* f = foodOf(item);
    if (!f) return false;
    if (s.diff != PEACEFUL && s.hunger > 95 && f->hunger > 0) { msgs.push_back("You're too full to eat."); return false; }
    float h = f->hunger;
    if (f->rich && s.hunger > 80) h = 0;  // (rich food on a full stomach gives nothing more)
    s.hunger = clampN(s.hunger + h);
    s.thirst = clampN(s.thirst + f->thirst);
    s.staple = clampN(s.staple + f->staple);
    s.protein = clampN(s.protein + f->protein);
    s.produce = clampN(s.produce + f->produce);
    s.salt = clampN(s.salt + f->salt);
    if (f->risk && rnd < sickChance(s, f->riskP)) addSick(s, f->risk, msgs);
    return true;
}

bool drink(State& s, int w, float amount, std::vector<std::string>& msgs, float rnd) {
    if (s.diff != PEACEFUL && s.thirst > 98 && w != W_SEA && w != W_BRACKISH) { msgs.push_back("You're not thirsty."); return false; }
    switch (w) {
    case W_FRESH: s.thirst += amount; break;
    case W_STILL: s.thirst += amount; if (rnd < sickChance(s, 0.10f)) addSick(s, S_UPSET, msgs); break;
    case W_POT: s.thirst += amount; if (rnd < sickChance(s, 0.10f)) addSick(s, S_UPSET, msgs); break;
    case W_RAIN: s.thirst += amount; break;
    case W_MUDDY: s.thirst += amount * 10.0f / 8.0f; if (rnd < sickChance(s, 0.30f)) addSick(s, S_FOOD_POISON, msgs); break;
    case W_BRACKISH: s.thirst += amount * 5.0f / 8.0f; s.salt += 10; break;
    case W_SEA: s.thirst -= 10; s.salt += 25; msgs.push_back("Salt water: it only makes you thirstier."); break;
    case W_HOT: s.thirst += amount; break;
    }
    if (s.salt < 30 && w != W_SEA && w != W_BRACKISH) s.salt -= 1;  // (plain water while low on salt washes more out)
    s.thirst = clampN(s.thirst);
    s.salt = clampN(s.salt);
    return true;
}

// ---------------- sleep ----------------
const char* cantSleep(const State& s, bool hostileNear, bool inWater, bool warmShelter) {
    if (inWater) return "You can't sleep in water.";
    if (hostileNear) return "You can't sleep with danger this close.";
    if (s.diff == PEACEFUL) return nullptr;
    if (s.hunger < 10) return "Too hungry to sleep.";
    if (s.thirst < 10) return "Too thirsty to sleep.";
    if (s.air < 70) return "Too smoky to sleep.";
    if (hasSick(s, S_VENOM)) return "The venom keeps you awake.";
    if (s.temp < 20 && !warmShelter) return "Too cold to sleep without a fire or a closed room.";
    return nullptr;
}
void sleep(State& s, float seconds, float restTo, float& hp, float maxHp, std::vector<std::string>& msgs) {
    float min = seconds / 60.0f * diffRate(s.diff) * 0.5f;  // the skipped time drains at half rate
    if (s.diff != PEACEFUL) {
        s.hunger = clampN(s.hunger - 2.0f * min);
        s.thirst = clampN(s.thirst - 4.0f * min);
        s.salt = clampN(s.salt - 10.0f / 24.0f * min);
        float vd = 17.0f / 24.0f * min;
        s.staple = clampN(s.staple - vd); s.protein = clampN(s.protein - vd); s.produce = clampN(s.produce - vd);
        s.rest = std::max(s.rest, restTo);
    }
    if (s.hunger > 30 && s.thirst > 30) { float before = hp; hp = std::min(maxHp, hp + 40); healed(s, hp - before); }
    // sickness timers run and are halved; the weakness runs too
    for (auto& k : s.sick) if (k.left > 0) k.left = std::max(0.01f, (k.left - seconds) * 0.5f);
    if (s.weakT > 0) { s.weakT -= seconds; if (s.weakT <= 0) { s.weakT = 0; s.weak = 0; } }
    s.wet = 0;
    s.coldWetT = 0;
    (void)msgs;
}

// ---------------- death ----------------
void died(State& s) {
    if (s.diff == PEACEFUL) return;
    s.hunger = std::max(s.hunger, 25.0f);
    s.thirst = std::max(s.thirst, 25.0f);
    switch (s.cause) {  // the need that killed comes back at its first warning, not full
    case C_HUNGER: s.hunger = std::max(s.hunger, 49.0f); break;
    case C_THIRST: s.thirst = std::max(s.thirst, 49.0f); break;
    case C_SALT: s.salt = std::max(s.salt, 30.0f); break;
    default: break;
    }
    s.temp = 50; s.felt = 50; s.air = 100; s.wet = 0;
    s.graceFood = s.graceWater = s.saltSickT = s.heatT = s.coldWetT = 0;
    // short sicknesses end; long ones (fever, wounds, blood poisoning) carry over
    s.sick.erase(std::remove_if(s.sick.begin(), s.sick.end(), [](const Sickness& k) { return k.kind != S_FEVER && k.kind != S_WOUND && k.kind != S_BLOOD_POISON; }), s.sick.end());
    if (diffRules(s.diff).weakDays > 0) {
        s.weak = (uint8_t)std::min(3, (s.weakT > 0 ? s.weak : 0) + 1);
        s.weakT = DAY_LEN * diffRules(s.diff).weakDays;
    }
    s.cause = C_OTHER;
}

// ---------------- warnings under the band ----------------
static std::string mmss(float t) {
    int n = (int)std::ceil(std::max(0.0f, t));
    char b[16];
    snprintf(b, sizeof b, "%d:%02d", n / 60, n % 60);
    return b;
}
void warnings(const State& s, std::vector<Warning>& out) {
    out.clear();
    if (s.diff == PEACEFUL) return;
    for (auto& k : s.sick) out.push_back({std::string(sickName(k.kind)) + (k.left > 0 ? " " + mmss(k.left) : ""), true});
    if (s.weakT > 0) out.push_back({std::string("Weakened") + (s.weak > 1 ? " x" + std::to_string(s.weak) : "") + " " + mmss(s.weakT), true});
    if (s.salt < 10) out.push_back({"Salt sick", false}); else if (s.salt < 30) out.push_back({"Low salt", false});
    else if (s.salt > 85) out.push_back({"Too salty", false});
    float v = vitamins(s);
    if (v < 10) out.push_back({"Deficiency", false});
    else if (v < 25) out.push_back({std::string("Poor diet: ") + groupName(lowGroup(s)), false});
    else if (s.staple > 60 && s.protein > 60 && s.produce > 60) out.push_back({"Well fed", false});
    if (s.rest < 10) out.push_back({"Exhausted", false}); else if (s.rest < 25) out.push_back({"Tired", false});
    if (s.wet > 0) out.push_back({"Wet", false});
    if (s.air < 70) out.push_back({s.air < 15 ? "Choking" : "Bad air", false});
    if (s.hunger <= 0) out.push_back({"Starving", true});
    if (s.thirst <= 0) out.push_back({"Dehydrated", true});
}

// ---------------- saving ----------------
template <class T> static void put(FILE* f, const T& v) { fwrite(&v, sizeof(T), 1, f); }
template <class T> static bool get(FILE* f, T& v) { return fread(&v, sizeof(T), 1, f) == 1; }
void save(FILE* f, const State& s) {
    put(f, (uint32_t)1);  // this block's own version
    put(f, s.diff); put(f, s.hunger); put(f, s.thirst); put(f, s.rest); put(f, s.salt);
    put(f, s.staple); put(f, s.protein); put(f, s.produce); put(f, s.temp); put(f, s.air); put(f, s.wet);
    put(f, s.shown); put(f, s.warned); put(f, s.graceFood); put(f, s.graceWater); put(f, s.saltSickT); put(f, s.heatT); put(f, s.coldWetT);
    put(f, s.weakT); put(f, s.weak);
    put(f, (uint32_t)s.sick.size());
    for (auto& k : s.sick) { put(f, k.kind); put(f, k.left); put(f, k.age); put(f, k.tick); }
}
bool load(FILE* f, State& s) {
    uint32_t v = 0, n = 0;
    bool ok = get(f, v) && v == 1;
    ok = ok && get(f, s.diff) && get(f, s.hunger) && get(f, s.thirst) && get(f, s.rest) && get(f, s.salt) && get(f, s.staple) && get(f, s.protein) &&
         get(f, s.produce) && get(f, s.temp) && get(f, s.air) && get(f, s.wet) && get(f, s.shown) && get(f, s.warned) && get(f, s.graceFood) &&
         get(f, s.graceWater) && get(f, s.saltSickT) && get(f, s.heatT) && get(f, s.coldWetT) && get(f, s.weakT) && get(f, s.weak) && get(f, n) && n < 64;
    s.sick.clear();
    for (uint32_t i = 0; ok && i < n; i++) {
        Sickness k;
        ok = get(f, k.kind) && get(f, k.left) && get(f, k.age) && get(f, k.tick);
        if (ok && k.kind < SICK_N) s.sick.push_back(k);
    }
    if (s.diff >= DIFF_N) s.diff = NORMAL;
    return ok;
}

}  // namespace surv

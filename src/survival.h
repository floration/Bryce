#pragma once
// Survival needs (docs: "Bryce survival needs"): hunger, thirst, rest, salt, the three diet groups, body temperature
// and air quality, the named sicknesses, difficulty, death's carry-over and the day's length by season.
// Headless: nothing here touches the window, the world or the player; play.cpp measures the world around the player
// (how warm the spot feels, bad air, what the player is doing) and applies what comes back (damage, regeneration,
// slower work and walking). tests/core_test.cpp checks the rules.
#include <cstdint>
#include <cstdio>
#include <string>
#include <vector>

namespace surv {

// ---------------- difficulty ----------------
enum Diff : uint8_t { PEACEFUL, EASY, NORMAL, EXPERT, MASTER, DIFF_N };
const char* diffName(int d);
float diffRate(int d);  // what every need's drain is multiplied by (Peaceful: 0, needs held full)
// Everything a difficulty changes, in one place (v122 balance pass). The campaign's bills and process times are
// scaled in balance.cpp by the same level (Peaceful: the light bills, Easy half the growth, Master 1.5x).
struct DiffRules {
    float needs;        // need drain x
    float damage;       // damage to the player x (falls, bites, burns)
    float sickness;     // chance of catching a sickness x
    float weakDays;     // weakened after dying: world days (0: not at all)
    int predators;      // predators around you at once (spawn cap)
    bool neutralsAttack;// bears, boars and the like go for you unprovoked
    uint8_t keep;       // on death: 0 everything drops in a pile, 1 you keep your hotbar and what you wear, 2 you keep all
};
const DiffRules& diffRules(int d);

// ---------------- the day ----------------
constexpr float DAY_LEN = 1440.0f;  // a world day: 24 real minutes
// The share of the day the sun is up at a time of year (yearT 0 midwinter .. 0.5 midsummer): 4 minutes of sun at
// midwinter, 20 at midsummer.
float daylightFrac(float yearT);
// Sun time from the clock: 0.25 at sunrise, 0.5 at noon (always clock noon), 0.75 at sunset; the night is stretched
// or squeezed the same way. The sky, the creatures' hours and the sounds of day and night all run on sun time.
float sunTime(float clockT, float yearT);
float sunriseClock(float yearT);  // clock time (0..1) of sunrise
float sunsetClock(float yearT);

// ---------------- needs ----------------
// The needs as the HUD band shows them, in order (bits of State::shown).
enum Need : uint8_t { N_HEALTH, N_FOOD, N_WATER, N_REST, N_SALT, N_DIET, N_TEMP, N_AIR, NEED_N };
const char* needName(int n);

// ---------------- sickness ----------------
enum Sick : uint8_t { S_UPSET, S_FOOD_POISON, S_MUSH_MILD, S_MUSH_SEVERE, S_VENOM, S_WOUND, S_FEVER, S_HEATSTROKE, S_BLOOD_POISON, SICK_N };
const char* sickName(int s);
struct Sickness { uint8_t kind = 0; float left = 0, age = 0, tick = 0; };  // left < 0: until treated

// What killed the player last (for death's carry-over).
enum Cause : uint8_t { C_OTHER, C_HUNGER, C_THIRST, C_SALT, C_COLD, C_HEAT, C_AIR, C_SICK };

struct State {
    uint8_t diff = NORMAL;
    float hunger = 100, thirst = 100, rest = 100, salt = 70;
    float staple = 70, protein = 70, produce = 70;  // the diet groups (vitamins = the lowest)
    float temp = 50, felt = 50, air = 100;
    float wet = 0;              // 0 dry .. 1 soaked (dries in 2 minutes in the open, 30 s by a fire)
    uint16_t shown = 0;         // needs on the band (unlocked as they matter)
    uint16_t warned = 0;        // a need's "low" hint was given (cleared when it is back above 50)
    float newTag[NEED_N] = {};  // seconds left of a need's "new" tag on the band
    float graceFood = 0, graceWater = 0;    // seconds at empty
    float saltSickT = 0, heatT = 0, coldWetT = 0, dustT = 0;
    float weakT = 0; uint8_t weak = 0;      // weakened after dying: seconds left, stacks (1..3)
    float hurtAcc = 0;          // need damage this second (capped)
    float blinkT = 0;           // exhausted: time to the next blink
    uint8_t cause = C_OTHER;    // what was hurting the player last
    std::vector<Sickness> sick;
    State();
};
float vitamins(const State& s);  // the lowest diet group
int lowGroup(const State& s);    // 0 staples, 1 protein, 2 produce: the lowest
const char* groupName(int g);
bool hasSick(const State& s, int kind);
float sickLeft(const State& s, int kind);
void addSick(State& s, int kind, std::vector<std::string>& msgs, float scale = 1);  // starts (or renews) one
void cure(State& s, int kind);
float sickChance(const State& s, float p);  // x the difficulty's sickness (Peaceful none, Easy half, Master double)

// What the player is doing and where (play.cpp fills it each frame).
struct Activity {
    bool sprint = false, swim = false, work = false, inWater = false, rainOn = false, hotWater = false, nearFire = false;
    bool night = false;
    int jumps = 0;
    float feltTemp = 50;  // how warm the spot feels (0 freezing .. 100 overheating, 50 comfortable)
    float airDrain = 0;   // bad air: points a second (0: open air)
    float airCap = 100;   // thin air: 70
    float hp = 100;
};
// What the needs do to the player this frame.
struct Effects {
    float damage = 0;     // health to take away now
    float regen = 0;      // health a second the body may heal now
    float maxHp = 100;
    float moveMul = 1, workMul = 1;   // walking and breaking/striking speed (only the worst penalty applies)
    float wobble = 0, shiver = 0, dim = 0, blink = 0;  // what the view does (0..1)
    bool collapse = false;            // rest ran out: you fall asleep where you stand
    const char* killer = "You died.";  // what to say if this damage kills
};
// One frame. msgs gets the hint lines (once each); center gets lines for the middle of the screen.
void tick(State& s, const Activity& a, float dt, Effects& e, std::vector<std::string>& msgs, std::vector<std::string>& center, float rnd);
// Health was regenerated: each point costs 0.1 hunger.
void healed(State& s, float hp);

// ---------------- food and drink ----------------
struct Food { float hunger, thirst, staple, protein, produce, salt; uint8_t risk; float riskP; bool rich; };
// What eating an item does (null: not food). Each creature's own drop of the "food" kind counts (eggs, roe ...).
const Food* foodOf(int item);
// Eat one: false (and a message) if too full. rnd in 0..1 decides the risk.
bool eat(State& s, int item, std::vector<std::string>& msgs, float rnd);
enum Water : uint8_t { W_FRESH, W_STILL, W_MUDDY, W_BRACKISH, W_SEA, W_HOT, W_POT, W_RAIN };
// A drink: a sip by hand (W_FRESH/W_STILL/...: +8), a pot (+50), the rain (+amount). Returns false if it can't be drunk.
bool drink(State& s, int water, float amount, std::vector<std::string>& msgs, float rnd);

// ---------------- sleep ----------------
// Why you can't sleep now (null: you can).
const char* cantSleep(const State& s, bool hostileNear, bool inWater, bool warmShelter);
// Sleep for some world seconds and wake rested to restTo; hp is healed (up to 40) if fed and watered.
void sleep(State& s, float seconds, float restTo, float& hp, float maxHp, std::vector<std::string>& msgs);

// ---------------- death ----------------
// Dying: needs carry over (hunger and thirst at least 25; the one that killed back at its first warning), short
// sicknesses end, long ones stay, and the player is weakened for a day (stacks up to 3).
void died(State& s);
float maxHealth(const State& s);

// ---------------- the HUD's warnings ----------------
struct Warning { std::string text; bool bad; };  // bad: a sickness (red), else a warning (gold)
void warnings(const State& s, std::vector<Warning>& out);
const char* tempName(float t);

void save(FILE* f, const State& s);
bool load(FILE* f, State& s);

}  // namespace surv

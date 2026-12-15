// The game side of the survival needs (the rules are in survival.cpp): how warm the spot feels, bad air, what the
// player is doing, eating, drinking and sleeping, harm and death, the sun's hours.
#include "bryce.h"
#include "content.h"
#include <algorithm>
#include <cmath>

surv::State g_surv;
surv::Effects g_fx;
float g_sunT = 0.3f;
float g_snowGlare = 0;
int winterGround(dv3 feet);  // (winter.cpp)
bool g_sunIsClock = false;
bool g_hasDeathPos = false;
dv3 g_deathPos{0, 0, 0};
float g_sleepFade = 0;
std::string g_sleepLine;
int g_jumps = 0;
bool g_actSprint = false, g_actSwim = false, g_actWork = false;
float g_useProg = 0;  // eating or drinking: 0..1 (the bar under the crosshair)

bool wxRoofed();
float wxDepth();
bool wxSnowing();
bool hostileNear(float r);

static uint32_t g_nrng = 0x51EDF00Du;
static float nrand() { g_nrng ^= g_nrng << 13; g_nrng ^= g_nrng >> 17; g_nrng ^= g_nrng << 5; return (g_nrng & 0xFFFFFF) / 16777216.0f; }

// ---------------- harm ----------------
void hurtPlayer(float dmg, const char* why) {
    if (g_spectator || PL.hp <= 0 || dmg <= 0) return;
    dmg *= surv::diffRules(g_surv.diff).damage;  // (Easy half, Expert 1.5x, Master double)
    PL.hp -= dmg;
    if (dmg >= 1) padRumble(0.25f + std::min(0.75f, dmg / 25.0f), 0.12f + std::min(0.35f, dmg / 60.0f));  // (a pad shakes with a blow, not with a burn tick)
    if (PL.hp <= 0) killPlayer(why);
}
// A creature's bite or sting: venom and infected wounds.
void bitten(float dmg, bool venom, float size, bool scavenger) {
    std::vector<std::string> m;
    if (venom) surv::addSick(g_surv, surv::S_VENOM, m, clampf(size, 0.5f, 2.0f));
    if (dmg > 10 && nrand() < surv::sickChance(g_surv, scavenger ? 0.25f : 0.10f)) surv::addSick(g_surv, surv::S_WOUND, m);
    for (auto& s : m) say(s, false);
}

// ---------------- the place ----------------
static bool solidAt(int x, int y, int z) { return solidBlock(W.get(x, y, z)); }
// A closed room: a roof, and walls close on all four sides at head height.
static bool closedRoom() {
    if (!wxRoofed()) return false;
    int x = (int)std::floor(g_eye.x), y = (int)std::floor(g_eye.y), z = (int)std::floor(g_eye.z);
    static const int D[4][2] = {{1, 0}, {-1, 0}, {0, 1}, {0, -1}};
    for (auto& d : D) {
        bool wall = false;
        for (int i = 1; i <= 6 && !wall; i++) wall = solidAt(x + d[0] * i, y, z + d[1] * i) && solidAt(x + d[0] * i, y - 1, z + d[1] * i);
        if (!wall) return false;
    }
    return true;
}
struct Place { float felt = 50, airDrain = 0, airCap = 100; bool nearFire = false, closed = false, hotWater = false; };
static Place g_place;
bool playerNearFire() { return g_place.nearFire; }  // (tutorial.cpp: the first night's tips)
static float g_dustT = 0;
static void samplePlace(float dt) {
    static float t = 0;
    if ((t -= dt) > 0) return;
    t = 0.5f;
    extern float g_wxTemp, g_localWind, g_storm;
    Place P;
    // the air where you stand: the season's temperature here (cold uplands and winters included), warmer by day
    float f = 50 + (g_wxTemp - 0.5f) * 85;
    // day and night: 6 either way, up to 11 in a cold winter (long clear nights: v124)
    f += (6 + 5 * (1 - smoothstepf(0.15f, 0.4f, g_wxTemp))) * std::sin((g_sunT - 0.25f) * 2 * PI);
    float depth = wxDepth();
    if (depth > 4) {  // caves settle toward a steady cool 45 below about 20 blocks, then warm with depth
        float deep = std::min(85.0f, 45 + std::max(0.0f, depth - 200) / 40);
        f += (deep - f) * smoothstepf(4, 20, depth);
    }
    bool roofed = wxRoofed();
    P.closed = closedRoom();
    if (!roofed) f -= 6 * g_localWind + 8 * g_storm;  // the open wind
    if (roofed && depth < 6) f += P.closed ? 10 : 5;   // a roof over your head; a closed room
    // heat around: lava, a firing kiln, hot rock and vents (scanned in a box around you)
    int px = (int)std::floor(PL.pos.x), py = (int)std::floor(PL.pos.y), pz = (int)std::floor(PL.pos.z);
    float heat = 0, fumes = 0;
    int roofFires = 0;
    for (int dy = -2; dy <= 3; dy++)
        for (int dz = -5; dz <= 5; dz++)
            for (int dx = -5; dx <= 5; dx++) {
                BlockId b = W.get(px + dx, py + dy, pz + dz);
                float d = std::sqrt((float)(dx * dx + dy * dy + dz * dz));
                if (isLava(b) && d <= 4.5f) { heat = std::max(heat, 40.0f); fumes = 1; }
                else if (b == B_KILN && d <= 5) {
                    auto it = g_pot.kilns.find(blockKey(px + dx, py + dy, pz + dz));
                    if (it != g_pot.kilns.end() && it->second.phase == pot::FIRING) { heat = std::max(heat, 15.0f); P.nearFire = true; if (P.closed) fumes = std::max(fumes, 1.5f); }
                } else if (b == B_SMELTER_LIT && d <= 5) { heat = std::max(heat, 15.0f); P.nearFire = true; if (P.closed) fumes = std::max(fumes, 1.5f);
                } else if (b == B_CAMPFIRE_LIT && d <= 5.5f) {
                    heat = std::max(heat, 25.0f * clampf(1.15f - d / 6.0f, 0.3f, 1.0f));  // up to +25, more the closer
                    P.nearFire = true;
                    if (W.roofOver(px + dx, py + dy, pz + dz)) roofFires++;  // no open sky over it: its smoke stays in
                } else if ((b == B_HOT_ROCK || b == B_GEYSER) && d <= 2.5f) heat = std::max(heat, 10.0f);
                else if (isContentBlock(b) && d <= 5) {  // (the tech tree's hearths and braziers)
                    float w = contentWarmthAt(px + dx, py + dy, pz + dz, b);
                    if (w > 0) { heat = std::max(heat, w * clampf(1.15f - d / 6.0f, 0.3f, 1.0f)); P.nearFire = true; }
                }
                else if (b == B_SULFUR && d <= 2.5f && roofed) fumes = std::max(fumes, 0.5f);
            }
    f += heat;
    if (roofFires > 0 && P.closed) fumes = std::max(fumes, std::min(3.0f, 1.0f + roofFires));  // smoke from a fire in a closed room
    if (heat >= 15) P.nearFire = true;
    if (g_actSprint || g_actWork) f += 5;  // effort warms
    f += armorWarmth();                    // hide and fur
    BlockId body = W.get(px, (int)std::floor(PL.pos.y + 0.4f), pz);
    P.hotWater = body == B_HOT_WATER;
    if (P.hotWater) f += 20;
    P.felt = clampf(f, 0, 100);
    // the air: gas pockets at your head, fumes near lava in a closed space, rock dust deep in a tunnel, thin air high up
    float drain = 0;
    for (int dy = -1; dy <= 0; dy++) {
        BlockId g = W.get((int)std::floor(g_eye.x), (int)std::floor(g_eye.y) + dy, (int)std::floor(g_eye.z));
        drain = std::max(drain, g == B_METHANE ? 1.0f : g == B_CO2 ? 3.0f : g == B_SOUR_GAS ? 6.0f : 0.0f);
    }
    if (fumes > 0 && (roofed || depth > 2)) drain += fumes;
    if (g_dustT > 0) drain += 0.5f;
    drain += mineStaleAir(0.5f);  // (sampled every half second)  // (v111: stale air in deep closed workings)
    if (wornTag("gasmask")) drain *= 0.25f;  // (the tech tree's gas mask)
    P.airDrain = drain;
    P.airCap = PL.pos.y > 700 ? 70.0f : 100.0f;
    g_place = P;
}
// Rock dust: breaking rock in a deep dead-end tunnel (play.cpp calls this as rock breaks).
void rockDust() { if (wxRoofed() && wxDepth() > 20) g_dustT = 20; }

// ---------------- water in front of you ----------------
static int g_aimWX = 0, g_aimWZ = 0;  // (the water aimedWater found: x and z)
bool seasonIce(int x, int y, int z);   // (winter.cpp)
static BlockId aimedWater(int& wy) {
    for (float t = 0.3f; t < REACH; t += 0.2f) {
        dv3 q = g_eye + g_fwd * t;
        int x = (int)std::floor(q.x), y = (int)std::floor(q.y), z = (int)std::floor(q.z);
        BlockId b = W.get(x, y, z);
        if (solidBlock(b)) return B_AIR;
        if (isWaterPlant(b)) b = B_WATER;
        if (isLiquid(b) && (isWaterLike(b) || b == B_WATER || b == B_HOT_WATER || b == B_BRINE || b == B_SLUSH || b == B_MUDDY_WATER || b == B_BRACKISH_WATER || b == B_SALT_WATER)) { wy = y; g_aimWX = x; g_aimWZ = z; return b; }
    }
    return B_AIR;
}
static int waterKind(BlockId b, int y) {
    switch (b) {
    case B_SALT_WATER: case B_BRINE: return surv::W_SEA;
    case B_BRACKISH_WATER: return surv::W_BRACKISH;
    case B_MUDDY_WATER: return surv::W_MUDDY;
    case B_HOT_WATER: return surv::W_HOT;
    case B_SLUSH: return surv::W_FRESH;
    default: return y > 80 ? surv::W_FRESH : surv::W_STILL;  // (mountain water is clean; lowland water now and then upsets you)
    }
}

// ---------------- eating, drinking (hold the right button) ----------------
enum Use { U_NONE, U_EAT, U_SIP, U_POT, U_SKIN };
static int g_use = U_NONE, g_useItem = -1, g_useSlot = -1;
static float g_useT = 0;
static void flush(std::vector<std::string>& m, bool good) { for (auto& s : m) say(s, good); m.clear(); }

// Right click (play.cpp): returns true if it starts eating or drinking, or a nap.
bool needsUse(bool hit, int x, int y, int z, bool crouch) {
    int held = heldItem();
    if (held >= 0 && surv::foodOf(held)) { g_use = U_EAT; g_useItem = held; g_useSlot = PL.sel; g_useT = 0; return true; }
    if ((held == IT_POT_WATER || held == IT_POT_BOILED) && !crouch) { g_use = U_POT; g_useItem = held; g_useSlot = PL.sel; g_useT = 0; return true; }
    if (held >= IT_SKIN_EMPTY && held <= IT_SKIN_FULL) {
        int wy;
        BlockId w = aimedWater(wy);
        if (w != B_AIR && held != IT_SKIN_FULL) {  // fill it
            if (w == B_SALT_WATER || w == B_BRINE) { say("That's salt water: not worth carrying.", false); return true; }
            PK.s[PL.sel] = Slot{(int16_t)IT_SKIN_FULL, 1};
            sndPlay(SND_SPLASH, 0.4f, 1.2f);
            say("You fill the waterskin: four drinks.");
            return true;
        }
        if (held != IT_SKIN_EMPTY) { g_use = U_SKIN; g_useItem = held; g_useSlot = PL.sel; g_useT = 0; return true; }
        say("The waterskin is empty: right-click water with it to fill it.", false);
        return true;
    }
    if (held < 0) {
        if (crouch && hit && y <= (int)std::floor(PL.pos.y) && std::fabs(x + 0.5 - PL.pos.x) < 2.5 && std::fabs(z + 0.5 - PL.pos.z) < 2.5) {
            extern bool trySleep(bool forced);
            trySleep(false);
            return true;
        }
        int wy;
        if (aimedWater(wy) != B_AIR) { g_use = U_SIP; g_useItem = -1; g_useSlot = PL.sel; g_useT = 0; return true; }
    }
    return false;
}
static void updateUse(float dt, bool held) {
    g_useProg = 0;
    if (g_use == U_NONE) return;
    if (!held || PL.sel != g_useSlot || heldItem() != g_useItem || g_screen != SCR_NONE) { g_use = U_NONE; return; }
    float need = g_use == U_SIP ? 1.0f : 1.5f;
    g_useT += dt;
    g_useProg = std::min(1.0f, g_useT / need);
    {  // bites and gulps as it goes
        static float chewT = 0;
        if ((chewT -= dt) <= 0 && g_useT < need - 0.15f) {
            bool eat = g_use == U_EAT;
            chewT = eat ? 0.32f : 0.42f;
            sndPlay(eat ? SND_EAT : SND_DRINK, eat ? 0.55f : 0.45f, 0.85f + 0.3f * sndRand());
        }
    }
    if (g_useT < need) return;
    std::vector<std::string> m;
    if (g_use != U_EAT) g_tutDrank = true;  // (first steps: a drink)
    if (g_use == U_EAT) {
        if (surv::eat(g_surv, g_useItem, m, nrand())) {
            takeHeld(1);
            if (g_useItem == IT_STEW) giveOrDrop(IT_POT, 1, PL.pos);
            if (int lo = contentLeftover(g_useItem); lo >= 0) giveOrDrop(lo, 1, PL.pos);  // (content: the bowl or bottle back)
            if (int c = contentCures(g_useItem); c >= 0 && surv::hasSick(g_surv, c)) { surv::cure(g_surv, c); m.push_back(std::string("The ") + surv::sickName(c) + " eases."); }
            if (contentHasTag(g_useItem, "cureall") && !g_surv.sick.empty()) { g_surv.sick.clear(); m.push_back("Every sickness fades."); }
            sndPlay(SND_EAT, 0.6f, 0.8f);
            if (heldItem() != g_useItem) g_use = U_NONE;
        } else g_use = U_NONE;
    } else if (g_use == U_POT) {
        if (surv::drink(g_surv, g_useItem == IT_POT_BOILED ? surv::W_FRESH : surv::W_POT, 50, m, nrand())) { takeHeld(1); giveOrDrop(IT_POT, 1, PL.pos); sndPlay(SND_DRINK, 0.5f, 0.9f); }
        g_use = U_NONE;
    } else if (g_use == U_SKIN) {
        if (surv::drink(g_surv, surv::W_POT, 25, m, nrand())) { PK.s[PL.sel] = Slot{(int16_t)(g_useItem - 1), 1}; sndPlay(SND_DRINK, 0.5f, 1.0f); }
        g_use = U_NONE;
    } else if (g_use == U_SIP) {
        int wy;
        BlockId b = aimedWater(wy);
        if (b == B_AIR) g_use = U_NONE;
        else {
            int k = waterKind(b, wy);
            if (surv::drink(g_surv, k, 8, m, nrand())) {
                sndPlay(SND_DRINK, 0.45f, 1.1f);
                if (k == surv::W_HOT) { say("Ow! The spring water is scalding.", false); hurtPlayer(3, "You were scalded."); }
                else if (seasonIce(g_aimWX, wy, g_aimWZ)) {  // (v124: through the ice, the water chills you)
                    g_surv.temp = std::max(0.0f, g_surv.temp - 1.5f);
                    static double saidT = -1e9;
                    if (g_time - saidT > 600) { saidT = g_time; say("You break the ice to drink. The water is bitterly cold: boil a pot of it by the fire instead.", false); }
                }
            } else g_use = U_NONE;
        }
    }
    flush(m, false);
    g_useT = 0;
}

// ---------------- sleep ----------------
// Where you sleep (doc: Sleep): a bed or bedroll under a roof and warm gives 100, a bedroll under a roof 85,
// a bedroll in the open 60, the bare ground 40. A bed (frame and mattress) does a little better cold or in the open.
bool g_hasBed = false;
int g_bedPos[3] = {0, 0, 0};
static int g_sleepBed = -1;  // (the bed block slept in, -1 the ground)
static int g_bedX, g_bedY, g_bedZ;
bool trySleep(bool forced);
bool sleepInBed(int x, int y, int z) {
    BlockId b = W.get(x, y, z);
    extern float g_rain;
    bool roof = W.roofOver(x, y, z);
    if (!roof && g_rain > 0.3f && !wxSnowing()) { say(b == B_BED ? "The bed is soaked: put a roof over it." : "Rain soaks the bedroll: you can't sleep in it under the open sky.", false); return false; }
    g_sleepBed = b; g_bedX = x; g_bedY = y; g_bedZ = z;
    bool ok = trySleep(false);
    g_sleepBed = -1;
    return ok;
}
void bedGone(int x, int y, int z) {
    if (g_hasBed && g_bedPos[0] == x && g_bedPos[1] == y && g_bedPos[2] == z) {
        g_hasBed = false;
        say("That was your bed: you'll wake at the riverbank now, until you sleep a night in another.", false);
    }
}
bool trySleep(bool forced) {
    bool night = g_sunT < 0.25f || g_sunT > 0.75f;
    std::vector<std::string> m;
    bool inBed = !forced && g_sleepBed >= 0;
    bool warm = g_place.closed || g_place.nearFire;
    bool roof = inBed && W.roofOver(g_bedX, g_bedY, g_bedZ);
    if (!forced) {
        if (const char* why = surv::cantSleep(g_surv, hostileNear(16), PL.inWater, warm)) { say(why, false); return false; }
        if (!night && g_surv.rest >= 30) { say("You're not tired enough to nap: sleep at night, or nap once you're tired (rest below 30).", false); return false; }
    }
    extern float g_yearT;
    float skip;
    if (night) {
        float rise = surv::sunriseClock(g_yearT);
        float d = rise - g_tod;
        d -= std::floor(d);
        skip = d * surv::DAY_LEN + 8;
    } else skip = surv::DAY_LEN / 6;  // a nap: 4 world hours
    float restTo = 40;  // the bare ground
    if (inBed) {
        bool bed = g_sleepBed == B_BED;
        restTo = roof && warm ? 100 : roof ? (bed ? 90 : 85) : (bed ? 65 : 60);
    }
    surv::sleep(g_surv, skip, restTo, PL.hp, surv::maxHealth(g_surv), m);
    // a chill: sleeping wet or cold (warm bedding under a roof keeps it off; a fire or a closed room halves it)
    if (!(inBed && roof) && (g_surv.wet > 0 || g_surv.temp < 35) && nrand() < surv::sickChance(g_surv, warm ? 0.15f : 0.3f)) surv::addSick(g_surv, surv::S_FEVER, m);
    bool newSpawn = false;
    if (inBed && night) {  // a full night in a bed makes it your respawn point
        newSpawn = !(g_hasBed && g_bedPos[0] == g_bedX && g_bedPos[1] == g_bedY && g_bedPos[2] == g_bedZ);
        g_hasBed = true;
        g_bedPos[0] = g_bedX; g_bedPos[1] = g_bedY; g_bedPos[2] = g_bedZ;
    }
    for (float t = 0; t < skip; t += 5) { updateStations(std::min(5.0f, skip - t)); updateFires(std::min(5.0f, skip - t)); updateSmelters(std::min(5.0f, skip - t)); contentWorldUpdate(std::min(5.0f, skip - t)); }  // (kilns, racks and fires keep working)
    g_time += skip;
    g_tod = std::fmod(g_tod + skip / surv::DAY_LEN, 1.0f);
    g_sleepFade = 3.0f;
    if (forced) g_sleepLine = "You collapse from exhaustion and sleep where you stand.";
    else if (!night) g_sleepLine = inBed ? "You nap for a few hours in your bed." : "You nap for a few hours.";
    else if (!inBed) g_sleepLine = "You sleep on the bare ground until morning. You wake stiff.";
    else if (restTo >= 100) g_sleepLine = "You sleep warm and dry until morning, and wake fully rested.";
    else if (roof) g_sleepLine = "You sleep under the roof, but the cold keeps waking you. A fire or a closed room would help.";
    else g_sleepLine = "You sleep under the open sky until morning. A roof over the bed would rest you better.";
    say(g_sleepLine);
    if (newSpawn) say("This is your bed now: if you die, you'll wake here.");
    flush(m, false);
    g_use = U_NONE;
    return true;
}

// ---------------- each frame ----------------
void updateNeeds(float dt, bool rmbHeld) {
    g_sleepFade = std::max(0.0f, g_sleepFade - dt);
    if (g_spectator || PL.hp <= 0) { g_jumps = 0; g_use = U_NONE; g_useProg = 0; g_fx = surv::Effects{}; return; }
    g_dustT = std::max(0.0f, g_dustT - dt);
    samplePlace(dt);
    extern float g_rain;
    surv::Activity a;
    a.sprint = g_actSprint; a.swim = g_actSwim; a.work = g_actWork; a.jumps = g_jumps;
    g_jumps = 0;
    a.inWater = PL.inWater;
    a.night = g_sunT < 0.25f || g_sunT > 0.75f;
    a.rainOn = g_rain > 0.3f && !wxRoofed() && !wxSnowing() && wxDepth() < 1 && !contentHasTag(heldItem(), "umbrella") && !wornTag("rainproof");
    a.hotWater = g_place.hotWater;
    a.nearFire = g_place.nearFire;
    a.feltTemp = g_place.felt;
    a.airDrain = g_place.airDrain;
    a.airCap = g_place.airCap;
    a.hp = PL.hp;
    std::vector<std::string> msgs, center;
    surv::tick(g_surv, a, dt, g_fx, msgs, center, nrand());
    for (auto& s : msgs) say(s, false);
    extern void notice(const std::string& s);
    for (auto& s : center) notice(s);
    // health: regeneration (fed and watered), the maximum (weakened, deficient), and the needs' harm
    if (PL.hp > g_fx.maxHp) PL.hp = g_fx.maxHp;
    if (!PL.headInWater && g_fx.regen > 0 && PL.hp < g_fx.maxHp) {
        float h = std::min(g_fx.maxHp - PL.hp, g_fx.regen * dt);
        PL.hp += h;
        surv::healed(g_surv, h);
    }
    if (g_fx.damage > 0) hurtPlayer(g_fx.damage, g_fx.killer);
    if (PL.hp <= 0) return;
    // the rain: look up into a downpour with an empty hand to drink
    if (heldItem() < 0 && g_rain > 0.6f && a.rainOn && PL.pitch > 0.9f && g_surv.thirst < 98) {
        std::vector<std::string> m;
        surv::drink(g_surv, surv::W_RAIN, 2 * dt, m, 1);
    }
    updateUse(dt, rmbHeld);
    if (g_fx.collapse) trySleep(true);
    // (v130) snow glare: on snow or ice under a clear midday sky, without snow goggles, the eyes start to ache and the
    // view whitens at the edges over a minute or two. Shade, a roof, cloud, evening or goggles let it fade.
    {
        static bool told = false;
        int ground = PL.onGround && !PL.inWater ? winterGround(PL.pos) : 0;
        bool bright = g_sunT > 0.32f && g_sunT < 0.68f && !wxRoofed() && wxDepth() < 1 && !wxSnowing() && g_rain < 0.3f;
        bool glare = ground != 0 && bright && !wornTag("goggles");
        g_snowGlare = clampf(g_snowGlare + (glare ? dt / 100 : -dt / 15), 0, 1);
        if (glare && g_snowGlare > 0.4f && !told) {
            told = true;
            say("The glare off the snow makes your eyes ache. Snow goggles (a bone and cordage) or some shade would help.", false);
        }
        if (g_snowGlare <= 0) told = false;
    }
}

// The sun's hours (app.cpp, each frame): 4 to 20 minutes of sun a day by the season.
void updateSun() {
    extern float g_yearT;
    g_sunT = g_sunIsClock ? g_tod : surv::sunTime(g_tod, g_yearT);
}

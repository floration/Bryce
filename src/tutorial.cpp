// First steps and the stage tracker, on the right of the screen. H hides it or shows it again. Kept per world (save.cpp).
//
// First steps (v114, onboarding): a guided first day and night. Each goal is checked against what you have and have done;
// goals already met are passed at once. Under the goal, tips show for a while when something happens for the first
// time in a world: the first dusk and night, getting soaked or cold, the first knife or axe in the hand, the first dawn.
//
// Stages (onboarding): once the first steps are done, the box follows the design's 15 stages (Stone Age to the interstellar
// seed). Each stage has a few milestones: things you have held (g_known), so a station counts once you have made it.
// The next milestone is shown with what it takes and where it is made; a row of 15 marks shows how far you are.
// Milestones name tree.json ids; one that no longer resolves (cut from the game) is skipped.
#include "bryce.h"
#include "pack.h"
#include "content.h"
#include <cstring>

bool g_tutDrank = false;  // (needs.cpp: a drink was finished)
bool playerNearFire();    // (needs.cpp)
extern float g_yearT;
static int s_step = 0;
static bool s_hidden = false;
static float s_doneT = 0;   // (the "well done" line after the last first-steps goal)
static uint32_t s_tips = 0; // tips already given in this world (bits: TIP_*)
static std::string s_tip;   // the tip on show
static float s_tipT = 0;    // its seconds left
static bool s_sawNight = false;
static int s_stage = -1;    // the stage under way (index into STAGES; NSTAGES: all done); -1 not worked out yet
static float s_stageT = 0;  // the "stage done" line
static std::string s_stageLine;

static int have(int item) { return PK.count(item); }
static bool haveAny(std::initializer_list<int> items) { for (int i : items) if (have(i) > 0) return true; return false; }
static bool fireLit() { for (auto& kv : g_fires) if (kv.second.burn > 0) return true; return false; }
static bool isNight() { return g_sunT < 0.24f || g_sunT > 0.77f; }

// ---------------- first steps ----------------
struct Goal { const char* text; bool (*done)(); };
static const Goal GOALS[] = {
    {"Gather flint and sticks: look down for flint pebbles and fallen sticks on the ground and left-click them (2 flint, 4 sticks).",
     [] { return have(IT_FLINT) >= 2 && have(IT_STICK) >= 4; }},
    {"Press E to open your pack and make a Flint knife (1 flint, 1 stick).",
     [] { return haveAny({IT_KNIFE, IT_COPPER_KNIFE, IT_BRONZE_KNIFE, IT_IRON_KNIFE}); }},
    {"Drink: with empty hands, look at fresh water (a stream or lake, not the sea) and hold right-click. Watch your thirst on the band at the top.",
     [] { return g_tutDrank; }},
    {"With the knife in hand, cut tall grass for fibre. Twist 3 fibre into Cordage (E).",
     [] { return have(IT_CORDAGE) > 0 || haveAny({IT_AXE, IT_COPPER_AXE, IT_BRONZE_AXE, IT_IRON_AXE}); }},
    {"Make a Stone axe (1 flint, 2 sticks, 1 cordage). It fells trees for logs.",
     [] { return haveAny({IT_AXE, IT_COPPER_AXE, IT_BRONZE_AXE, IT_IRON_AXE}); }},
    {"Before dark: make a Campfire (4 sticks, 3 stones from loose stones), place it, then hold flint and right-click it to light it.",
     [] { return fireLit(); }},
    {"A roof: with the knife, cut 4 reeds by the water and bundle them into Thatch (E). Thatch overhead keeps rain off you and your bed.",
     [] { return g_known.has(cubeItem(B_THATCH)) || g_hasBed; }},
    {"Hunt for hides or a fur (knife or axe, hold left-click on an animal). Make a Bedroll (2 hides, or 1 fur pelt, and 4 fibre), put it under a roof and right-click it at night to sleep.",
     [] { return g_hasBed; }},
};
static const int NGOALS = sizeof GOALS / sizeof GOALS[0];

// ---------------- tips (once per world) ----------------
enum : uint32_t {
    TIP_WELCOME = 1, TIP_DUSK = 2, TIP_NIGHT = 4, TIP_DAWN = 8, TIP_WET = 16, TIP_COLD = 32, TIP_KNIFE = 64, TIP_AXE = 128,
    TIP_HUNGRY = 256, TIP_LOGS = 512, TIP_BEDROLL = 1024, TIP_DARK = 2048,
    TIP_AUTUMN = 4096, TIP_WINTER = 8192, TIP_ICE = 16384, TIP_SNOW = 32768, TIP_FREEZE = 65536,  // (v124: the first winter)
};
static void tip(uint32_t bit, const std::string& s, float secs = 22) {
    if (s_tips & bit) return;
    s_tips |= bit;
    s_tip = s; s_tipT = secs;
    if (s_hidden) say(s);
}
static int minutesTo(float clock) {  // real minutes until the clock reaches this time of day
    float d = clock - g_tod;
    d -= std::floor(d);
    return std::max(1, (int)std::lround(d * surv::DAY_LEN / 60));
}
// The first autumn and winter (v124): what changes, once per world, by the season where you stand.
int winterGround(dv3 feet);  // (winter.cpp)
static void winterTips(float dt) {
    static float t = 0;
    if ((t -= dt) > 0) return;  // (once a second)
    t = 1;
    if (g_time < 2 * surv::DAY_LEN) return;  // (not on the first days: the first night's tips come first)
    Gen::Season se = W.gen.seasonAt((float)PL.pos.x, (float)PL.pos.z, (float)PL.pos.y, g_yearT);
    if (se.tempBase > 0.66f) return;  // (the tropics: no winter to speak of)
    bool cold = se.swing * 2 > 0.12f && se.tempBase - se.swing < 0.4f;  // (a place with a real winter)
    if (!cold) return;
    if (!(s_tips & TIP_AUTUMN) && se.season == Gen::SEASON_AUTUMN && se.leaf != Gen::LEAF_GREEN)
        tip(TIP_AUTUMN, "Autumn: the leaves are turning, and winter is coming. Crops stop in midwinter and berries are gone until summer. "
                        "Lay food by that keeps (dried berries, jam, jerky, smoked fish), make fur clothes, and stack firewood by a closed shelter.", 30);
    if (!(s_tips & TIP_WINTER) && se.season == Gen::SEASON_WINTER && se.temp < 0.32f)
        tip(TIP_WINTER, "Winter. Long cold nights: a fire, a closed room or a full set of furs keeps you alive. Being cold makes you hungry faster, "
                        "and short days rest the crops in the fields. A greenhouse, cold frame or grow light still grows food.", 30);
    if (!(s_tips & TIP_FREEZE) && (g_surv.shown >> surv::N_TEMP & 1) && g_surv.temp < 12 && se.season == Gen::SEASON_WINTER)
        tip(TIP_FREEZE, "You're freezing: below the band's red you start to lose health. Get to a fire or a closed room now. Wet clothes freeze you twice as fast.", 24);
    int g = PL.onGround ? winterGround(PL.pos) : 0;
    if (!(s_tips & TIP_ICE) && g == 2)
        tip(TIP_ICE, "The water has frozen over: you can walk across it, but it's slippery (crampons grip). Don't swim under it: there's no coming up for air.", 24);
    if (!(s_tips & TIP_SNOW) && g == 1 && !wornTag("snowshoes"))
        tip(TIP_SNOW, "Deep snow slows you down. Snowshoes (4 sticks, 2 cordage, with a knife) let you walk on top of it.", 22);
}
static void tips(float dt) {
    if (s_tipT > 0) s_tipT -= dt;
    bool early = g_time < 3 * surv::DAY_LEN;  // (the first three days: a guided first night)
    if (!(s_tips & TIP_WELCOME)) {
        if (!early || s_step > 0) { s_tips |= TIP_WELCOME; return; }  // (an older world: no welcome)
        if (g_time < 2) return;
        int m = minutesTo(surv::sunsetClock(g_yearT));
        tip(TIP_WELCOME, TRF("Day one. The sun sets in about %d minutes. Before dark you want water, a sharp edge, "
            "and a fire: follow the goals here. (H hides this box; it comes back with H.)", m), 26);
        return;
    }
    if (early) {
        if (!(s_tips & TIP_DUSK) && g_sunT > 0.68f && g_sunT < 0.77f) {
            tip(TIP_DUSK, fireLit() ? "The sun is getting low. Stay close to your fire tonight: it keeps you warm, dries you and lights the dark. "
                                      "Right-click it to add sticks or logs as fuel."
                                    : "The sun is getting low. Light a campfire before dark: 4 sticks and 3 stones make one (E). Place it, "
                                      "then hold flint and right-click it.");
        }
        if (isNight() && g_sunT > 0.5f) s_sawNight = true;
        if (!(s_tips & TIP_NIGHT) && g_sunT > 0.78f) {
            tip(TIP_NIGHT, "Night. It gets colder and very dark; stay by your fire. Without a bed you can still sleep on the ground: "
                           "empty hands, crouch, and right-click the ground at your feet. A bedroll under a roof rests you far better.", 28);
        }
        if (!(s_tips & TIP_DAWN) && s_sawNight && g_sunT > 0.25f && g_sunT < 0.45f) {
            tip(TIP_DAWN, g_hasBed ? "Morning. You made it through the night."
                                   : "Morning: you made it through the first night. Today, hunt for 2 hides for a Bedroll, and put "
                                     "thatch over where you sleep. A night in a bedroll makes it your respawn point.", 24);
        }
        if (!(s_tips & TIP_DARK) && isNight() && !playerNearFire() && !fireLit() && s_step >= 5)
            tip(TIP_DARK, "It's dark and you have no fire. Make a Campfire (4 sticks, 3 stones) and light it with flint, or a Torch (2 sticks, 1 fat from an animal).");
    }
    if (!(s_tips & TIP_WET) && g_surv.wet > 0.6f)
        tip(TIP_WET, "You're soaked. Wet clothes chill you: dry off by a fire (fast) or under a roof. Sleeping wet or cold can bring on a fever.");
    if (!(s_tips & TIP_COLD) && (g_surv.shown >> surv::N_TEMP & 1) && g_surv.temp < 30)
        tip(TIP_COLD, "You're getting cold (the band at the top). Stand by a lit campfire, get indoors, or wear hides and furs.");
    if (!(s_tips & TIP_HUNGRY) && (g_surv.shown >> surv::N_FOOD & 1) && g_surv.hunger < 45)
        tip(TIP_HUNGRY, "Hungry: berries are safe to eat raw. Meat and fish need cooking: right-click a lit campfire and lay them on it, then hold right-click with the food in hand to eat.");
    winterTips(dt);
    int held = heldItem();
    if (!(s_tips & TIP_KNIFE) && held == IT_KNIFE)
        tip(TIP_KNIFE, "The flint knife: hold left-click on tall grass for fibre and on reeds for reeds. It also skins animals for hides and meat.");
    if (!(s_tips & TIP_AXE) && held == IT_AXE)
        tip(TIP_AXE, "The stone axe: hold left-click on a tree trunk for logs. With the axe in your pack, a log splits into 3 planks (E).");
    if (!(s_tips & TIP_LOGS) && have(IT_PLANKS) >= 4 && !g_known.has(IT_WORKBENCH))
        tip(TIP_LOGS, "Planks: a Workbench (4 planks, 4 sticks, 1 cordage) opens building pieces, chests and the first stations.");
    if (!(s_tips & TIP_BEDROLL) && have(blockItem(B_BEDROLL)) > 0 && !g_hasBed)
        tip(TIP_BEDROLL, "You have a bedroll. Place it with thatch or any roof over it, then right-click it at night. Rain soaks a bedroll in the open.");
}

// ---------------- stages ----------------
struct Mile { const char* text; const char* ids[4]; };  // text null: worked out from the recipe; done when any id is known
struct Stage { const char* name; Mile m[6]; };
static const Stage STAGES[] = {
    {"Stone Age", {{"A flint knife (first steps).", {"knife"}}, {"A stone axe (first steps).", {"axe"}},
                   {"A lit campfire near water (first steps).", {"campfire"}}}},
    {"Homestead", {{"A Bedroll (2 hides or 1 fur pelt, and 4 fibre, by hand): sleep in it under a roof.", {"bedroll", "bed"}},
                   {"Thatch (4 reeds, knife) for a roof over your bed.", {"thatch"}},
                   {"A Workbench (4 planks, 4 sticks, 1 cordage, axe): building pieces and stations.", {"workbench"}},
                   {"A Waterskin (1 hide, 1 sinew, knife) to carry four drinks.", {"skin"}},
                   {"Storage: a Basket (8 reeds) or a Chest (8 planks) at the workbench.", {"basket", "chest", "crate"}}}},
    {"Pottery and Fuel", {{"A Potter's bench (3 planks, 2 stones) at the workbench. Dig clay on the riverbank.", {"potbench"}},
                          {"A Drying rack (6 sticks, 2 cordage) at the workbench.", {"rack"}},
                          {"A Rough kiln (6 stones, 4 clay) at the workbench.", {"kiln"}},
                          {"A Fired pot: shape clay on the potter's bench, dry it on the rack, fire it in the kiln with a log.", {"pot"}},
                          {"Charcoal: a Charcoal clamp (6 dirt, 6 sticks, digging tool) chars logs slowly with no fuel. You need it to smelt copper.", {"charcoal"}}}},
    {"Copper and Bronze", {{"A Smelter (8 stones, 4 clay, 2 fireclay) at the workbench. Fireclay is the pale clay in a cutbank a few steps back from the river where you woke, and under coal seams.", {"smelter"}},
                           {"A Stone anvil (6 stones, hammer) at the workbench.", {"anvil"}},
                           {"Copper: green copper rock (malachite) in the smelter, burning charcoal. Some lies a short walk from where you woke; green stains and rusty gossan on the land show more.", {"cu"}},
                           {"Bronze: copper and tin ingots in the smelter together. Dark tin gravel lies in the stream bed past the clay bank.", {"bz"}}}},
    {"Mechanical Power", {{nullptr, {"wheel", "windmill", "tidemill"}}, {nullptr, {"shafts"}},
                          {"A machine under load: a Gristmill, Sawmill or Ore crusher.", {"gristmill", "sawmill", "crusher"}}}},
    {"Ironworks", {{nullptr, {"bloomery"}}, {nullptr, {"bellows"}}, {"Iron: smelt iron ore into a bloom (smelter or bloomery), then hammer the bloom into iron at the anvil.", {"fe"}},
                   {nullptr, {"forge"}}, {nullptr, {"steel"}}}},
    {"Precision Machining", {{nullptr, {"toolsteel"}}, {nullptr, {"lathe"}}, {nullptr, {"shaftsb"}}}},
    {"Steam", {{nullptr, {"boiler"}}, {nullptr, {"engine"}}}},
    {"Local DC", {{nullptr, {"wire"}}, {nullptr, {"dynamo"}}, {nullptr, {"motor"}}}},
    {"AC and Electrical Control", {{nullptr, {"alternator"}}, {nullptr, {"transformer"}}, {nullptr, {"relay"}}}},
    {"Electronics", {{nullptr, {"tubebench"}}, {nullptr, {"tubes"}}}},
    {"Computing", {{nullptr, {"computer"}}, {nullptr, {"gantry"}}}},
    {"Chips and Automated Construction", {{nullptr, {"wafer"}}, {nullptr, {"fab"}}, {nullptr, {"chips"}}}},
    {"Self-Replicating Industry", {{nullptr, {"datacenter"}}, {nullptr, {"seedkit"}}, {nullptr, {"lineage"}},
                                   {"Prove the seed: plant it on open, dry, level land and stay near while it raises a daughter and a granddaughter by itself.", {"@proven"}}}},
    {"Interstellar Seed Mission", {{nullptr, {"physics"}}, {nullptr, {"drive"}}, {nullptr, {"ship"}},
                                   {"Launch the seed ship under the open sky with a proven seed aboard, and watch the landed seed make its first batch.", {"victory"}}}},
};
static const int NSTAGES = sizeof STAGES / sizeof STAGES[0];

static int refId(const char* t) {
    static std::unordered_map<std::string, int> cache;
    auto it = cache.find(t);
    if (it != cache.end()) return it->second;
    int id = contentResolve(CRef(t));
    if (id <= -100) id = -1;  // (a group: not a milestone)
    return cache[t] = id;
}
static bool mileUsed(const Stage& st, int i) {  // the milestone exists in this build
    const Mile& m = st.m[i];
    if (!m.ids[0]) return false;
    if (m.ids[0][0] == '@') return true;  // (a state, not an item: tutorial flags below)
    for (const char* t : m.ids) if (t && refId(t) >= 0) return true;
    return false;
}
bool voyageSeedProven();  // (voyage.cpp)
static bool mileDone(const Mile& m) {
    if (m.ids[0] && !strcmp(m.ids[0], "@proven")) return voyageSeedProven();
    for (const char* t : m.ids) if (t) { int id = refId(t); if (id >= 0 && g_known.has(id)) return true; }
    return false;
}
static bool stageDone(int s) {
    for (int i = 0; i < 6; i++) if (mileUsed(STAGES[s], i) && !mileDone(STAGES[s].m[i])) return false;
    return true;
}
static int stageNow() { int s = 0; while (s < NSTAGES && stageDone(s)) s++; return s; }

// What a milestone takes, from its recipe: "Make a Dynamo: 4 copper wire, ... (at the Machine shop)."
static std::string madeText(int id);
static std::string mileText(const Mile& m) {
    if (m.text) return m.text;
    int id = -1;
    for (const char* t : m.ids) if (t && (id = refId(t)) >= 0) break;
    if (id < 0) return "";
    std::string s = madeText(id);
    // (v132) the chain: the station it is made at, if you have never had one, and what that station is made at
    int cur = id;
    for (int depth = 0; depth < 3; depth++) {
        int at = -1;
        for (auto& r : contentRecipes()) if (r.out == cur) { at = r.at; break; }
        if (at < 0) for (auto& p : contentProcs()) if (p.out == cur) { at = p.at; break; }
        if (at < 0 || g_known.has(at)) break;
        s += " " + TRF("First a %s: %s", itemLabel(at).c_str(), madeText(at).c_str());
        cur = at;
    }
    return s;
}
static std::string madeText(int id) {
    std::string nm = itemLabel(id);
    auto& rs = contentRecipes();
    for (int i = 0; i < (int)rs.size(); i++) {
        if (rs[i].out != id) continue;
        int at = rs[i].at;
        std::string where = at == AT_HAND ? TR("by hand (E)") : at == AT_BENCH ? TR("at the workbench") : at == AT_ANVIL ? TR("at the anvil")
                          : at == AT_CAMPFIRE ? TR("on a campfire") : at == AT_SMELTER ? TR("in a smelter") : TRF("at the %s", itemLabel(at).c_str());
        return TRF("Make %s %s: %s.", nm.c_str(), where.c_str(), contentInputsText(i).c_str());
    }
    for (auto& p : contentProcs()) {
        if (p.out != id) continue;
        std::string s = TRF("Make %s in the %s: ", nm.c_str(), p.at == AT_SMELTER ? TR("smelter") : p.at == AT_CAMPFIRE ? TR("campfire") : itemLabel(p.at).c_str());
        for (int k = 0; k < 2; k++) if (p.inN[k] > 0) s += (k ? ", " : "") + std::to_string(p.inN[k]) + " " + contentRefName(p.in[k]);
        return s + ".";
    }
    return TRF("Make %s. The recipe book (E) shows what it takes once you have held its parts.", nm.c_str());
}

// ---------------- save ----------------
void tutorialClear() {
    s_step = 0; s_hidden = false; s_doneT = 0; g_tutDrank = false;
    s_tips = 0; s_tip.clear(); s_tipT = 0; s_sawNight = false; s_stage = -1; s_stageT = 0;
}
// The step and hidden (v114); onboarding appends the tips given and whether a night was seen (save.cpp's rule: a part
// grows only at its end). A v114-v118 world has no tips part: it is past the welcome.
void tutorialSave(FILE* f) {
    int32_t st = s_step; uint8_t h = s_hidden, n = s_sawNight;
    fwrite(&st, 4, 1, f); fwrite(&h, 1, 1, f);
    fwrite(&s_tips, 4, 1, f); fwrite(&n, 1, 1, f);
}
bool tutorialLoad(FILE* f) {
    int32_t st = 0; uint8_t h = 0, n = 0; uint32_t tp = TIP_WELCOME;
    if (fread(&st, 4, 1, f) != 1 || fread(&h, 1, 1, f) != 1 || st < 0 || st > NGOALS) return false;
    if (savePartHasMore(f) && (fread(&tp, 4, 1, f) != 1 || fread(&n, 1, 1, f) != 1)) return false;
    s_step = st; s_hidden = h != 0; s_tips = tp; s_sawNight = n != 0;
    return true;
}

// ---------------- each frame ----------------
void tutorialUpdate(float dt, bool toggleKey) {
    if (g_worldDir.empty() || g_smoke) return;
    if (toggleKey) {
        s_hidden = !s_hidden;
        say(s_hidden ? "Goals hidden (H to show them)." : "Goals shown (H to hide them).");
    }
    if (s_doneT > 0) s_doneT -= dt;
    if (s_stageT > 0) s_stageT -= dt;
    int stepWas = s_step;
    while (s_step < NGOALS && GOALS[s_step].done()) {
        s_step++;
        if (s_step == NGOALS) { s_doneT = 14; say("First steps done. The box now follows the 15 stages of the climb; the recipe book (E) shows what you can make, the field guide (J) keeps what you find."); }
        else if (!s_hidden) say("Goal done.");
    }
    if (s_step == stepWas + 1) sndSting(STING_GOAL);  // (one goal just done: a little chime; none for a world loading in)
    if (g_spectator) return;
    tips(dt);
    // stages: worked out quietly the first time (a loaded world), then each one finished is announced
    static float checkT = 0;
    if ((checkT -= dt) > 0 && s_stage >= 0) return;
    checkT = 0.5f;
    int now = stageNow();
    if (s_stage >= 0 && now > s_stage && s_step >= NGOALS) {
        s_stageLine = TRF("Stage %d done: %s.", now, TR(STAGES[now - 1].name));
        if (now < NSTAGES) s_stageLine += TRF(" Next: %s.", TR(STAGES[now].name));
        notice(s_stageLine);
        sndPlay(SND_CHIME, 0.7f);  // (a stage of the climb done)
        s_stageT = 12;
    }
    s_stage = now;
}

// The box (ui.cpp): false when there is nothing to show. sub: a tip, or ""; done/total: the stage marks.
bool tutorialGoal(std::string& title, std::string& text, std::string& sub, int& done, int& total) {
    if (g_worldDir.empty() || g_smoke || s_hidden) return false;
    sub = s_tipT > 0 ? s_tip : "";
    done = std::max(0, s_stage); total = NSTAGES;
    char b[256];
    if (s_step < NGOALS) {
        snprintf(b, sizeof b, TR("First steps %d of %d  (H hides)"), s_step + 1, NGOALS);
        title = b;
        text = GOALS[s_step].text;
        return true;
    }
    if (s_doneT > 0) {
        title = "First steps: done";
        text = "You have tools, fire and a bed. Next comes the homestead, then pottery and copper: the box follows each stage.";
        return true;
    }
    if (s_stageT > 0) { title = "Stage done"; text = s_stageLine; return true; }
    if (s_stage < 0) return false;
    if (s_stage >= NSTAGES) {
        title = "All 15 stages done";
        text = "The seed has landed on another world. Keep building: everything you made still works.";
        return true;
    }
    const Stage& st = STAGES[s_stage];
    int used = 0, met = 0, next = -1;
    for (int i = 0; i < 6; i++) {
        if (!mileUsed(st, i)) continue;
        used++;
        if (mileDone(st.m[i])) met++;
        else if (next < 0) next = i;
    }
    snprintf(b, sizeof b, TR("Stage %d of %d: %s  (%d/%d)"), s_stage + 1, NSTAGES, TR(st.name), met, used);
    title = b;
    text = next >= 0 ? mileText(st.m[next]) : "";
    return true;
}

#ifdef BRYCE_SELFTEST
// (v132) The self-test walks the tracker: at each stage it marks that stage's milestones held and checks the tracker
// moves on to the next. Returns the first problem, or "" when it reaches the end.
std::string tutorialStagesWalk() {
    Known keep = g_known;
    g_known = Known{};
    struct Back { Known& k; Known v; ~Back() { k = v; } } back{g_known, keep};
    for (int s = 0; s < NSTAGES; s++) {
        if (stageNow() != s) return TRF("expected stage %d (%s), the tracker says %d", s + 1, STAGES[s].name, stageNow() + 1);
        for (int i = 0; i < 6; i++) {
            if (!mileUsed(STAGES[s], i)) continue;
            const Mile& m = STAGES[s].m[i];
            if (m.ids[0] && m.ids[0][0] == '@') { voyageDevKit(true); continue; }
            int id = -1;
            for (const char* t : m.ids) if (t && (id = refId(t)) >= 0) break;
            if (id < 0) return TRF("stage %d milestone %d names nothing in this build", s + 1, i + 1);
            g_known.mark(id);
            if (mileText(m).empty()) return TRF("stage %d milestone %d has no text", s + 1, i + 1);
        }
    }
    if (stageNow() != NSTAGES) return TRF("all milestones held, but the tracker says stage %d", stageNow() + 1);
    return "";
}
#endif

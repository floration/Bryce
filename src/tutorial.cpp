// First steps (v113): a goal tracker for the first night, on the right of the screen. Each goal is checked against what
// you have and have done; goals already met are passed at once. H hides it or shows it again. Kept per world (save.cpp).
#include "bryce.h"
#include "pack.h"

bool g_tutDrank = false;  // (needs.cpp: a drink was finished)
static int s_step = 0;
static bool s_hidden = false;
static float s_doneT = 0;  // (the "well done" line after the last goal)

static int have(int item) { return PK.count(item); }
static bool haveAny(std::initializer_list<int> items) { for (int i : items) if (have(i) > 0) return true; return false; }
static bool fireLit() { for (auto& kv : g_fires) if (kv.second.burn > 0) return true; return false; }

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
    {"Hunt for hides (knife or axe, hold left-click on an animal). Make a Bedroll (2 hides, 4 fibre), put it under a roof and right-click it at night to sleep.",
     [] { return g_hasBed; }},
};
static const int NGOALS = sizeof GOALS / sizeof GOALS[0];

void tutorialClear() { s_step = 0; s_hidden = false; s_doneT = 0; g_tutDrank = false; }
void tutorialSave(FILE* f) { int32_t st = s_step; uint8_t h = s_hidden; fwrite(&st, 4, 1, f); fwrite(&h, 1, 1, f); }
bool tutorialLoad(FILE* f) {
    int32_t st = 0; uint8_t h = 0;
    if (fread(&st, 4, 1, f) != 1 || fread(&h, 1, 1, f) != 1 || st < 0 || st > NGOALS) return false;
    s_step = st; s_hidden = h != 0;
    return true;
}

void tutorialUpdate(float dt, bool toggleKey) {
    if (g_worldDir.empty() || g_smoke) return;
    if (toggleKey) {
        s_hidden = !s_hidden;
        say(s_hidden ? "Goals hidden (H to show them)." : "Goals shown (H to hide them).");
    }
    if (s_doneT > 0) s_doneT -= dt;
    while (s_step < NGOALS && GOALS[s_step].done()) {
        s_step++;
        g_tutDrank = false;
        if (s_step == NGOALS) { s_doneT = 12; say("First steps done. The recipe book (E) shows what you can make next; the field guide (J) keeps what you find."); }
        else if (!s_hidden) say("Goal done.");
    }
}

// The goal shown (ui.cpp): false when there is none to show.
bool tutorialGoal(std::string& title, std::string& text) {
    if (g_worldDir.empty() || g_smoke || s_hidden) return false;
    if (s_step >= NGOALS) {
        if (s_doneT <= 0) return false;
        title = "First steps: done";
        text = "You have tools, fire and a bed. Look in the recipe book (E) for pottery, then copper.";
        return true;
    }
    char b[64];
    snprintf(b, sizeof b, "First steps %d of %d  (H hides)", s_step + 1, NGOALS);
    title = b;
    text = GOALS[s_step].text;
    return true;
}

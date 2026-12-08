// Weapons and armour (v85).
//   Melee: spears reach further, swords hit hardest; both wear like tools and metal ones are mended at the anvil.
//   The bow: hold right click to draw (up to a second), let go to loose an arrow from your pack. Arrows fly with
//   gravity, hit creatures, and can be picked up again where they land (most of the time).
//   Armour: four places (head, body, legs, feet) worn from the pack screen. Each piece cuts creature and hail damage;
//   fur and hide also keep you warm.
#include "bryce.h"
#include "content.h"
#include "content_b2.h"
#include <algorithm>
#include <cmath>

Slot g_armor[4];
std::vector<Arrow> g_arrows;
float g_bowDraw = 0;
bool g_rmbDown = false;  // (app.cpp: the right button held, for drawing the bow)
static uint32_t s_rng = 0x2545F491u;
static float crand() { s_rng ^= s_rng << 13; s_rng ^= s_rng >> 17; s_rng ^= s_rng << 5; return (s_rng & 0xFFFFFF) / 16777216.0f; }

WeaponStats weaponStats(int item) {
    switch (item) {
    case IT_FLINT_SPEAR: return {10, 6.5f, 0.6f};
    case IT_COPPER_SPEAR: return {13, 6.5f, 0.6f};
    case IT_BRONZE_SPEAR: return {16, 6.5f, 0.6f};
    case IT_BRONZE_SWORD: return {18, 5.0f, 0.45f};
    case IT_IRON_SWORD: return {22, 5.0f, 0.45f};
    case IT_BOW: return {3, 5.0f, 0.45f};  // (a bow is a poor club)
    }
    { float d, r, c; if (b2WeaponStats(item, d, r, c)) return {d, r, c}; }  // (the tech tree's swords, daggers, maces, polearms)
    int t = toolKind(item);
    float dmg = t == TOOL_AXE ? 9 : t == TOOL_HAMMER ? 8 : t == TOOL_KNIFE ? 7 : t == TOOL_DIGGER ? 5 : 3;
    if (t != TOOL_NONE) dmg += 3 * (toolTier(item) - 1);  // (metal strikes harder)
    return {dmg, REACH, 0.45f};
}

// ---------------- armour ----------------
static const float ARMOR_CUT[5] = {0.04f, 0.04f, 0.07f, 0.10f, 0.13f};  // each piece: hide, fur, chitin, bronze, iron
static const float ARMOR_WARM[5] = {1.25f, 4.0f, 0, 0, 0};             // each piece: hide +5 a full set, fur +16
float armorCut() {
    float c = 0;
    for (auto& s : g_armor) if (isArmorItem(s.item)) c += ARMOR_CUT[armorMat(s.item)]; else if (s.item >= 0) c += contentWearCut(s.item);
    if (contentHasTag(heldItem(), "shield")) c += contentWearCut(heldItem());  // (a shield in the hand)
    return std::min(0.6f, c);
}
bool wornTag(const char* tag) {
    for (auto& s : g_armor) if (s.item >= 0 && contentHasTag(s.item, tag)) return true;
    return false;
}
float armorWarmth() {
    float w = 0;
    for (auto& s : g_armor) if (isArmorItem(s.item)) w += ARMOR_WARM[armorMat(s.item)]; else if (s.item >= 0) w += contentWearWarmth(s.item);
    return w;
}
float armored(float dmg) { return dmg * (1.0f - armorCut()); }

// ---------------- the bow ----------------
// Each frame with the bow in hand (play.cpp): rmb held draws it; letting go looses an arrow. Returns true while it
// has the right button (nothing else should use it).
bool bowUpdate(float dt, bool) {
    bool rmb = g_rmbDown;
    int held = heldItem(), launcher = b2Launcher(held);  // (the bow, and the tech tree's crossbow, sling and throwing spear)
    if (!launcher || g_spectator || g_screen != SCR_NONE) { g_bowDraw = 0; return false; }
    float bonus = 0;
    int ammo = b2Ammo(launcher, held, PK, &bonus);
    if (rmb) {
        if (g_bowDraw == 0 && ammo < 0) {
            static float t = 0;
            if ((t -= dt) <= 0) { t = 2; say(launcher == B2_CROSSBOW ? "No bolts: make some at the anvil." : launcher == B2_SLING ? "No stones for the sling: carry some cobble." : "No arrows: make some (sticks, flint and feathers).", false); }
            return true;
        }
        g_bowDraw = std::min(1.0f, g_bowDraw + dt * b2DrawRate(launcher, PK));
        return true;
    }
    if (g_bowDraw > 0.15f && ammo >= 0 && PK.remove(ammo, 1)) {
        Arrow a;
        float speed, dmg;
        b2Shot(launcher, g_bowDraw, speed, dmg);
        a.p = g_eye + g_fwd * 0.6f;
        a.v = g_fwd * speed;
        a.dmg = dmg + bonus;
        a.item = ammo;
        g_arrows.push_back(a);
        sndPlay(launcher == B2_JAVELIN ? SND_SWING : SND_BOW, 0.7f, 0.9f + 0.2f * sndRand());
        if (launcher != B2_JAVELIN) wearHeld(1);
    }
    g_bowDraw = 0;
    return false;
}
void updateArrows(float dt) {
    for (size_t i = 0; i < g_arrows.size(); i++) {
        Arrow& a = g_arrows[i];
        a.age += dt;
        a.v.y -= 9.8f * dt;
        v3 step = a.v * dt;
        float sl = len(step);
        bool done = a.age > 8;
        if (!done && sl > 0) {
            v3 dir = step * (1.0f / sl);
            float tm = sl;
            int mi = mobAimed(a.p, dir, sl, &tm);
            if (mi >= 0) {
                hitMob(mi, a.dmg, dir);
                if (crand() < (a.item == IT_ARROW ? 0.6f : 0.9f)) { Drop d{a.p + dir * tm, a.item, 1, 0}; g_drops.push_back(d); }  // (it falls where it hit, mostly)
                g_arrows.erase(g_arrows.begin() + i); i--;
                continue;
            }
            dv3 np = a.p + step;
            if (solidBlock(W.get((int)std::floor(np.x), (int)std::floor(np.y), (int)std::floor(np.z))) || np.y < YMIN) {
                if (crand() < (a.item == IT_ARROW ? 0.85f : 0.95f)) { Drop d{a.p, a.item, 1, 0}; g_drops.push_back(d); }
                sndAt(SND_PLACE, a.p, 0.3f, 2.0f);
                done = true;
            } else a.p = np;
        }
        if (done) { g_arrows.erase(g_arrows.begin() + i); i--; }
    }
}

// Saving (after the smelters)
template <class T> static void putv(FILE* f, const T& v) { fwrite(&v, sizeof(T), 1, f); }
template <class T> static bool getv(FILE* f, T& v) { return fread(&v, sizeof(T), 1, f) == 1; }
void armorSave(FILE* f) { for (auto& s : g_armor) putv(f, s); }
bool armorLoad(FILE* f) {
    for (auto& s : g_armor) if (!getv(f, s)) { for (auto& t : g_armor) t = Slot{}; return false; }
    return true;
}

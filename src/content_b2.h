#pragma once
// Tech tree chunk B2 (content_b2.cpp): the small hooks the game calls for B2's weapons, ranged weapons and mending.
// Headless: the tables live in content_b2.cpp; combat.cpp and metal.cpp call these.
#include "pack.h"

// A content melee weapon (sword, spear, dagger, mace, halberd ...): false if the item is not one.
bool b2WeaponStats(int item, float& dmg, float& reach, float& cooldown);
// Ranged: the launcher kind of a held item (0 none, 1 bow, 2 crossbow, 3 sling, 4 thrown javelin). The built bow is 1.
enum B2Launch { B2_NONE, B2_BOW, B2_CROSSBOW, B2_SLING, B2_JAVELIN };
int b2Launcher(int held);
// The ammunition it would loose from the pack (-1 none) and its extra damage. Special ammo first (venom, fang tips).
int b2Ammo(int launcher, int held, Pack& p, float* dmgAdd);
// Draw speed (a quiver in the pack draws faster), launch speed and damage at a full draw.
float b2DrawRate(int launcher, Pack& p);
float b2FallMul(Pack& p);
bool b2BeeSafe(Pack& p);
void beeSting(bool bumble);  // (play.cpp) a wild nest disturbed without a veil or smoker
void b2Shot(int launcher, float draw, float& speed, float& dmg);
// The ingot that mends a content tool or weapon at the anvil (-1: none or not a content item).
int b2MendMetal(int item);

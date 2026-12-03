// Creature models: each kind built from boxes (MobBox), from its plan, size, colours and name. Pure (no world), so
// tools can photograph them (tools/mob_photo.cpp) as well as the game drawing them (mobs.cpp).
#pragma once
#include "bmath.h"
#include <cstdint>
#include <vector>

enum Plan : uint8_t { PN_QUAD, PN_BIRD, PN_FLYER, PN_FISH, PN_LOW, PN_BUG, PN_SLUG, PN_CRAB, PN_SNAKE, PN_FROG, PN_BIG };
// A model box: the mob's position, an offset in its frame (+Z ahead), half sizes, its yaw and a pitch of its own,
// a colour and a texture (an atlas tile tinted by the colour, -1 plain).
struct MobBox { dv3 p; v3 off, half; float yaw, pitch; v3 col; int tex = -1; };
struct MobLook { const char* name; uint8_t plan; float len, hgt, wid; v3 c1, c2; int species = -1; uint8_t mp = 255, way = 255; };  // (len, hgt, wid in blocks; mp, way: the roster's MobPlan and MobWay)
struct MobPose { dv3 p; float yaw, t, anim; bool hurt, grazing; };  // (t: age in seconds; anim: the walk cycle)
MobLook speciesLook(int species);  // (a roster species, mob_data.h)
void mobModel(const MobLook& b, const MobPose& m, std::vector<MobBox>& out);

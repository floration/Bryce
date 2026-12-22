// The player: walking, swimming, breaking and placing blocks, items on the ground, death and the start.
#include "bryce.h"
#include "content.h"
#include "content_b2.h"
#include "content_b4.h"
#include <algorithm>
#include <cmath>
#include <cstring>

Player PL;
Pack PK;
std::vector<Drop> g_drops;
float g_breakProg = 0;
int g_breakX = 0, g_breakY = -999, g_breakZ = 0;
static float g_useCd = 0;

// (v134) wild bees sting whoever takes their nest bare-faced: a bee veil or a bee smoker in the pack stops it.
void beeSting(bool bumble) {
    if (b2BeeSafe(PK)) return;
    hurtPlayer(bumble ? 3.0f : 7.0f, bumble ? "The bumblebees sting you. A bee veil or a smoker keeps them off." : "The bees swarm out and sting you. A bee veil or a smoker keeps them off.");
}
int heldItem() { return PK.s[PL.sel].item; }
bool takeHeld(int n) {
    Slot& s = PK.s[PL.sel];
    if (s.item < 0 || s.count < n) return false;
    s.count = (int16_t)(s.count - n);
    if (!s.count) s = Slot{};
    return true;
}
void giveOrDrop(int item, int n, dv3 at) {
    if (item < 0 || n <= 0) return;
    int left = PK.add(item, n);
    if (left > 0) {
        g_drops.push_back({at, item, left, 0});
        say(TRF("Your pack is full: %s left on the ground.", itemLabel(item).c_str()), false);
    }
}
void giveOrDrop(const std::vector<Slot>& items, dv3 at) {
    for (auto& s : items) giveSlot(s, at);
}
// A slot with its wear (a used tool): into an empty pack slot, or on the ground as it is.
void giveSlot(const Slot& s, dv3 at) {
    if (s.item < 0 || s.count <= 0) return;
    if (!s.wear) { giveOrDrop(s.item, s.count, at); return; }
    for (auto& p : PK.s) if (p.item < 0) { p = s; return; }
    Drop d{at, s.item, s.count, 0};
    d.wear = s.wear;
    g_drops.push_back(d);
    say(TRF("Your pack is full: %s left on the ground.", itemLabel(s.item).c_str()), false);
}
// Wear the held tool by one use; it breaks at the end of its life.
void wearHeld(int n) {
    Slot& s = PK.s[PL.sel];
    if (toolLife(s.item) <= 0 || g_spectator) return;
    s.wear = (uint16_t)(s.wear + n);
    int life = toolLife(s.item);
    if (s.wear >= life) {
        say(TRF("Your %s breaks.", TR(itemName(s.item))), false);
        sndPlay(SND_TOOL_BREAK, 0.8f, 0.9f + 0.2f * sndRand());
        s = Slot{};
    } else if (s.wear == life - life / 10) say(TRF("Your %s is nearly worn out.", TR(itemName(s.item))), false);
}

// ---------------- movement ----------------
bool seasonIceInBox(dv3 mn, dv3 mx);  // (winter.cpp)
int winterGround(dv3 feet);
float winterMoveMul(int ground), winterGrip(int ground);
static bool g_iceSolid = true;  // winter ice holds you (off while you are in a cell that froze around you)
static bool boxAt(dv3 p) {
    dv3 mn{p.x - P_W / 2, p.y, p.z - P_W / 2}, mx{p.x + P_W / 2, p.y + P_H, p.z + P_W / 2};
    return W.boxHits(mn, mx) || (g_iceSolid && seasonIceInBox(mn, mx));
}

bool g_spectator = false;  // a new world starts on foot (F6 flies)
bool g_xray = false;  // the spectator's ore view (F7)
bool g_caveView = false;  // the spectator's caves view (F8)
float g_flySpeed = 12.0f;
static void edgeHint() {
    double d = WORLD_R - std::max(std::fabs(PL.pos.x), std::fabs(PL.pos.z));
    if (d < 24) g_hint = "The edge of the world: nothing lies beyond.";
}
// Walking into something at most half a block high (a slab, a stair) lifts you onto it.
static bool stepUp(dv3& q, bool onGround) {
    if (!onGround) return false;
    double up = mobRiding() ? 1.05 : 0.55;  // (a mount walks up a whole block)
    double t = W.boxTop({q.x - P_W / 2, q.y, q.z - P_W / 2}, {q.x + P_W / 2, q.y + up, q.z + P_W / 2});
    if (t < -1e29 || t > q.y + up - 0.04) return false;
    dv3 s{q.x, t + 0.001, q.z};
    if (boxAt(s)) return false;
    q = s;
    return true;
}
// A ladder where the player's feet or body are.
bool onLadder() {
    int x = (int)std::floor(PL.pos.x), z = (int)std::floor(PL.pos.z);
    return isLadder(W.get(x, (int)std::floor(PL.pos.y), z)) || isLadder(W.get(x, (int)std::floor(PL.pos.y + 1), z));
}
static void movePlayer(float dt, bool fwd, bool back, bool left, bool right, bool jump, bool sprint, bool crouch);
void updatePlayer(float dt, bool fwd, bool back, bool left, bool right, bool jump, bool sprint, bool crouch) {
    movePlayer(dt, fwd, back, left, right, jump, sprint, crouch);
    edgeHint();
}
static void movePlayer(float dt, bool fwd, bool back, bool left, bool right, bool jump, bool sprint, bool crouch) {
    if (g_spectator) {  // fly where you look; Space up, Shift or C down; through anything
        v3 f{std::sin(PL.yaw) * std::cos(PL.pitch), std::sin(PL.pitch), -std::cos(PL.yaw) * std::cos(PL.pitch)};
        v3 r{std::cos(PL.yaw), 0, std::sin(PL.yaw)};
        v3 want{0, 0, 0};
        if (fwd) want += f;
        if (back) want -= f;
        if (right) want += r;
        if (left) want -= r;
        want += f * g_padMY + r * g_padMX;  // (a pad's left stick)
        if (jump) want += v3{0, 1, 0};
        if (sprint || crouch) want -= v3{0, 1, 0};
        if (dot(want, want) > 1) want = norm(want);
        v3 dv = want * g_flySpeed - PL.vel;
        PL.vel += dv * std::min(1.0f, 10.0f * dt);
        PL.pos += PL.vel * dt;
        PL.pos.y = clampd(PL.pos.y, YMIN, YMAX + 400);
        // the world's edge: flying stops at it too
        const double E = WORLD_R - 0.5;
        PL.pos.x = clampd(PL.pos.x, -E, E);
        PL.pos.z = clampd(PL.pos.z, -E, E);
        PL.onGround = PL.inWater = PL.headInWater = false;
        PL.air = 10; PL.hp = std::max(PL.hp, 1.0f); PL.fallFrom = PL.pos.y;
        return;
    }
    if (PL.hp <= 0) return;
    if (mobRiding() && crouch) { say(TRF("You get down from the %s.", TR(mobRiddenName())), false); mobDismount(); crouch = false; }
    const float rideMul = mobRideMul();
    if (rideMul > 0) crouch = false;
    v3 f{std::sin(PL.yaw), 0, -std::cos(PL.yaw)}, r{std::cos(PL.yaw), 0, std::sin(PL.yaw)};
    v3 want{0, 0, 0};
    if (fwd) want += f;
    if (back) want -= f;
    if (right) want += r;
    if (left) want -= r;
    if (dot(want, want) > 0) want = norm(want);
    else want = f * g_padMY + r * g_padMX;  // (a pad's left stick: tilted gently, a slow walk; it is under 1 long)
    int fx = (int)std::floor(PL.pos.x), fz = (int)std::floor(PL.pos.z);
    BlockId bodyLiq = W.get(fx, (int)std::floor(PL.pos.y + 0.4f), fz);
    if (isWaterPlant(bodyLiq)) bodyLiq = B_WATER;  // (kelp, coral and the rest stand in water)
    PL.inWater = isLiquid(bodyLiq);
    PL.headInWater = isLiquid(W.get((int)std::floor(g_eye.x), (int)std::floor(g_eye.y), (int)std::floor(g_eye.z)));
    LiquidDef LQ = liquidDef(bodyLiq);  // (each liquid drags its own way: mud, tar and quicksand hold you fast)
    float speed = (PL.inWater ? 2.6f * LQ.drag / 0.6f : crouch ? 1.6f : sprint ? 6.2f : 4.3f) * g_fx.moveMul;
    if (rideMul > 0 && !PL.inWater) speed = (sprint ? 6.2f : 4.3f) * rideMul;  // (riding: the animal's pace)
    else speed *= contentMoveMul(heldItem(), bodyLiq, W.get(fx, (int)std::floor(PL.pos.y + 0.05f), fz), W.get(fx, (int)std::floor(PL.pos.y - 0.05f), fz));  // (a held vehicle: content_b4.h)
    int wg = PL.onGround && !PL.inWater ? winterGround(PL.pos) : 0;  // (v124: deep snow and ice underfoot)
    if (rideMul <= 0) speed *= winterMoveMul(wg);
    bool moving = dot(want, want) > 0;
    g_actSprint = sprint && moving && !crouch && !PL.inWater;
    g_actSwim = PL.inWater && (moving || jump);
    float accel = PL.onGround ? 14.0f * winterGrip(wg) : PL.inWater ? 6.0f : 3.5f;
    v3 hv{PL.vel.x, 0, PL.vel.z};
    v3 dv = want * speed - hv;
    float k = std::min(1.0f, accel * dt);
    PL.vel.x += dv.x * k;
    PL.vel.z += dv.z * k;
    if (PL.inWater) {
        PL.vel.y -= (LQ.swim ? 8.0f : 3.0f) * dt;  // (the thick ones: you sink slowly and can barely climb out)
        PL.vel.y *= std::pow(LQ.swim ? 0.2f : 0.02f, dt);
        if (jump) PL.vel.y = std::min(PL.vel.y + (LQ.swim ? 22.0f : 9.0f) * dt, LQ.swim ? 3.2f : 1.2f);
        PL.fallFrom = PL.pos.y;
        if (LQ.heat > 0) hurtPlayer(LQ.heat * 4.0f * dt, bodyLiq == B_ACID ? "You dissolved." : "You were scalded.");
    } else if (onLadder()) {  // climbing: Space or walking into it goes up, crouch holds on, else a slow slide
        PL.vel.y = jump || fwd ? 3.0f : crouch ? 0.0f : std::max(PL.vel.y - 28.0f * dt, -2.2f);
        PL.fallFrom = PL.pos.y;
    } else if (int am = rideMul > 0 ? 0 : contentAirMode(heldItem(), nullptr); am == 1) {  // (v115: a held aircraft flies)
        float climb = jump ? 7.0f : crouch ? -7.0f : 0.0f;
        PL.vel.y += (climb - PL.vel.y) * std::min(1.0f, 4.0f * dt);
        PL.fallFrom = PL.pos.y;
    } else if (am == 2 && !PL.onGround) {  // (the glider: a slow sink, and the glider's speed forward)
        float gm = 1;
        contentAirMode(heldItem(), &gm);
        PL.vel.y = std::max(PL.vel.y - 28.0f * dt, -2.5f);
        if (moving) { PL.vel.x = want.x * 4.3f * gm; PL.vel.z = want.z * 4.3f * gm; }
        PL.fallFrom = PL.pos.y;
    } else {
        PL.vel.y -= 28.0f * dt;
        if (jump && PL.onGround) { PL.vel.y = rideMul > 0 ? 10.4f : 8.4f; g_jumps++; }  // clears 1.25 blocks (2 on a horse)
    }
    PL.vel.y = std::max(PL.vel.y, -40.0f);
    // Move one axis at a time against the blocks (winter ice too, unless you're already in a cell that froze over).
    g_iceSolid = false;
    g_iceSolid = !seasonIceInBox({PL.pos.x - P_W / 2, PL.pos.y, PL.pos.z - P_W / 2}, {PL.pos.x + P_W / 2, PL.pos.y + P_H, PL.pos.z + P_W / 2});
    dv3 p = PL.pos;
    bool wasGround = PL.onGround;
    PL.onGround = false;
    float steps = std::ceil(len(PL.vel) * dt / 0.4f);
    int n = std::max(1, (int)steps);
    for (int i = 0; i < n; i++) {
        double h = (double)dt / n;
        dv3 q = p;
        q.x += PL.vel.x * h;
        if (crouch && wasGround && !boxAt({q.x, q.y - 0.6f, q.z}) && !W.boxHits({q.x - P_W / 2, q.y - 0.6f, q.z - P_W / 2}, {q.x + P_W / 2, q.y - 0.01f, q.z + P_W / 2})) q.x = p.x;
        if (boxAt(q) && !stepUp(q, wasGround)) { q.x = p.x; PL.vel.x = 0; }
        q.z += PL.vel.z * h;
        if (crouch && wasGround && !W.boxHits({q.x - P_W / 2, q.y - 0.6f, q.z - P_W / 2}, {q.x + P_W / 2, q.y - 0.01f, q.z + P_W / 2})) q.z = p.z;
        if (boxAt(q) && !stepUp(q, wasGround)) { q.z = p.z; PL.vel.z = 0; }
        q.y += PL.vel.y * h;
        if (boxAt(q)) {
            if (PL.vel.y < 0) {
                // come to rest on top of what was hit (a slab or a stair is half a block)
                double t = W.boxTop({q.x - P_W / 2, q.y, q.z - P_W / 2}, {q.x + P_W / 2, p.y + 0.001, q.z + P_W / 2});
                q.y = t > -1e29 ? t : std::floor(q.y) + 1.0;
                if (boxAt(q)) q.y = p.y;
                PL.onGround = true;
            }
            else q.y = p.y;
            PL.vel.y = 0;
        }
        p = q;
    }
    // A step onto a ledge when walking into a block with one free above (swimming out onto a bank).
    PL.pos = p;
    if (PL.onGround) {
        float fall = PL.fallFrom - PL.pos.y;
        if (fall > 3.5f) hurtPlayer((fall - 3.0f) * 9.0f * b2FallMul(PK), "You fell.");
        PL.fallFrom = PL.pos.y;
    } else if (PL.vel.y > 0 || PL.pos.y > PL.fallFrom) {
        PL.fallFrom = std::max(PL.fallFrom, (float)PL.pos.y);
    }
    // Breath and recovery.
    if (PL.headInWater) {
        PL.air -= dt * (wornTag("divehelm") ? 0.2f : 1.0f);  // (a diving helmet: five times the breath)
        if (PL.air < 0) hurtPlayer(10 * dt, "You drowned.");
    } else {
        PL.air = std::min(10.0f, PL.air + dt * 3);  // (health comes back by the survival rules: needs.cpp)
    }
    if (PL.pos.y < YMIN - 8) killPlayer("You fell out of the world.");
}

// ---------------- blocks ----------------
bool aimBlock(int& x, int& y, int& z, int& nx, int& ny, int& nz) {
    return W.raycast(g_eye, g_fwd, REACH, x, y, z, nx, ny, nz, true);
}

bool berriesInSeason(int x, int y, int z);  // (winter.cpp)
static void breakBlock(int x, int y, int z) {
    BlockId b = W.get(x, y, z);
    const BlockDef& d = BLOCKS[b];
    dv3 c = blockCentre(x, y, z);
    if (isStation(b)) stationGone(x, y, z, b);
    W.set(x, y, z, B_AIR);
    buildBroken(x, y, z, b);
    farmBroken(x, y, z, b);
    canvasBroken(x, y, z, b);
    if (b == B_BEE_NEST || b == B_HANGING_HIVE || b == B_BUMBLEBEE_NEST || b == B_CLIFF_HONEYCOMB) beeSting(b == B_BUMBLEBEE_NEST);
    sndAt(SND_BREAK, c, 0.8f, isRock(b) || isHostRock(b) ? 1.3f : isLeaves(b) || isCover(b) ? 1.8f : 1.0f);
    std::vector<std::pair<int, int>> extra;  // (the tech tree's gathering: bark, nuts, herbs, ice and snow blocks ...)
    static auto rnd01 = []() { return (float)(rand() & 32767) / 32768.0f; };
    bool replaced = !g_spectator && contentDrops(b, heldItem(), rnd01, extra);
    for (auto& e : extra) giveOrDrop(e.first, e.second, c);
    if (b == B_PHOSPHORITE && !g_spectator && W.gen.caveTheme(x, y, z) == Gen::CT_GUANO) {  // (a guano cave's floor: the droppings themselves)
        static int guano = contentResolve(CRef("guano"));
        if (guano >= 0) giveOrDrop(guano, 1 + (rand() & 1), c);
    }
    if (replaced) {}
    else if (d.drop == IT_BERRIES && !g_spectator && !berriesInSeason(x, y, z)) {  // (v124: no berries in winter and spring)
        giveOrDrop(IT_STICK, 1, c);  // (v129: the bare twigs are still kindling)
        say(TRF("%s: bare twigs. Berries come in summer and autumn: dry them or make jam to keep for winter.", TR(d.name)), false);
    }
    else if (toolHarvest(x, y, z, b)) {}  // (shears and the sickle)
    else if (d.drop >= 0 && canHarvest(heldItem(), b)) giveOrDrop(d.drop, d.dropN, c);
    else if (d.drop >= 0) say(d.needs == TOOL_AXE ? TRF("%s: you need an axe to get anything from it.", TR(d.name)) : TRF("%s: you need a stone hammer to break off usable stone.", TR(d.name)), false);
    // Ground cover on top falls with it.
    BlockId up = W.get(x, y + 1, z);
    if (isCover(up) || up == B_PILE) {
        if (up == B_PILE) return;  // the pile stays (it floats until emptied)
        W.set(x, y + 1, z, B_AIR);
        if (BLOCKS[up].drop >= 0) giveOrDrop(BLOCKS[up].drop, BLOCKS[up].dropN, c + v3{0, 1, 0});
    }
    // (a runny liquid beside the gap flows into it: fluids.cpp)
    if (isLog(b)) treeFell(x, y, z, b);
    else if (!g_spectator) mineCheckRoof(x, y, z);  // (v109: wide workings underground can cave in)
}

static bool placeBlock(int x, int y, int z, BlockId b) {
    BlockId cur = W.get(x, y, z);
    if (cur != B_AIR && !isLiquid(cur) && !isCover(cur)) return false;
    if (y <= YFLOOR || y >= YMAX) return false;
    // Not inside the player.
    if (!inWorld(x, z)) return false;
    dv3 mn{PL.pos.x - P_W / 2, PL.pos.y, PL.pos.z - P_W / 2}, mx{PL.pos.x + P_W / 2, PL.pos.y + P_H, PL.pos.z + P_W / 2};
    if (solidBlock(b) && mx.x > x && mn.x < x + 1 && mx.y > y && mn.y < y + 1 && mx.z > z && mn.z < z + 1) return false;
    if (isCover(cur) && BLOCKS[cur].drop >= 0) giveOrDrop(BLOCKS[cur].drop, BLOCKS[cur].dropN, blockCentre(x, y, z));
    W.set(x, y, z, b);
    if (b == B_BEACON) beaconPlaced(x, y, z);
    if (isContentBlock(b)) contentPlaced(x, y, z);  // (the tech tree's world hooks: content.h)
    sndAt(SND_PLACE, blockCentre(x, y, z), 0.7f, 0.9f + 0.2f * (float)((x * 7 + z * 3) & 3) / 3);
    if (isStation(b)) {
        float a = (float)std::atan2(PL.pos.x - (x + 0.5), (z + 0.5) - PL.pos.z);  // facing the player
        int f = ((int)std::floor((a + PI / 4) / (PI / 2)) % 4 + 4) % 4;
        g_facing[blockKey(x, y, z)] = (uint8_t)f;
    }
    return true;
}

bool g_crouchNow = false;  // (v129: the crouch this frame's clicks were made with: world_items.cpp's bags)
void updateInteract(float dt, bool lmb, bool rmb, bool crouch) {
    g_crouchNow = crouch;
    g_useCd = std::max(0.0f, g_useCd - dt);
    g_actWork = false;
    if (PL.hp <= 0 || g_screen != SCR_NONE) { g_breakProg = 0; return; }
    int x, y, z, nx, ny, nz;
    bool hit = aimBlock(x, y, z, nx, ny, nz);
    if (hit) {
        BlockId b = W.get(x, y, z);
        if (isStation(b)) stationHint(x, y, z, b);
        else g_hint = BLOCKS[b].name;
    }
    // A creature in the way (nearer than the block): hold the left button to strike it.
    {
        static float atkCd = 0;
        atkCd = std::max(0.0f, atkCd - dt);
        WeaponStats ws = weaponStats(heldItem());
        float tMob = ws.reach;
        int mi = mobAimed(g_eye, g_fwd, ws.reach, &tMob);
        if (mi >= 0) {
            dv3 bc = hit ? blockCentre(x, y, z) : g_eye;
            double bd = hit ? std::sqrt((bc.x - g_eye.x) * (bc.x - g_eye.x) + (bc.y - g_eye.y) * (bc.y - g_eye.y) + (bc.z - g_eye.z) * (bc.z - g_eye.z)) - 0.5 : 1e9;
            if (tMob < bd) {
                g_hint = mobName(mi);
                if (lmb) g_actWork = true;
                if (lmb && atkCd <= 0 && !g_spectator) {
                    bool wears = toolLife(heldItem()) > 0 && heldItem() != IT_BOW;
                    sndPlay(SND_SWING, 0.45f, 0.85f + 0.3f * sndRand());
                    hitMob(mi, ws.dmg, g_fwd);
                    if (wears) wearHeld(1);
                    atkCd = ws.cd / std::max(0.3f, g_fx.workMul);  // (very hungry, cramping or tired: slower swings)
                }
                g_breakProg = 0;
                g_breakY = -999;
                lmb = false;
            }
        }
    }
    // Breaking: hold the left button.
    if (lmb && hit) {
        if (x != g_breakX || y != g_breakY || z != g_breakZ) { g_breakX = x; g_breakY = y; g_breakZ = z; g_breakProg = 0; }
        BlockId b = W.get(x, y, z);
        float hard = BLOCKS[b].hardness;
        if (hard >= 0) {
            hard += depthHardness(b, x, y, z);  // (deep rock is harder)
            g_actWork = true;
            static float digT = 0;  // (the tool's strikes, heard)
            if ((digT -= dt) <= 0 && !g_spectator) { digT = 0.27f; sndAt(digSound(b), blockCentre(x, y, z), 0.55f, 0.88f + 0.24f * sndRand()); }
            int need = tierNeeded(b, x, y, z);
            int have = toolKind(heldItem()) == TOOL_HAMMER ? toolTier(heldItem()) : 0;
            if (need > 1 && have < need && !g_spectator) {  // too hard for what you hold: it won't break
                g_breakProg = 0;
                static float tooHardT = 0;
                if ((tooHardT -= dt) <= 0) { tooHardT = 2.5f; say(TRF("%s is too hard: it needs a %s pick or better.", TR(BLOCKS[b].name), TR(tierName(need))), false); }
            } else {
                g_breakProg += dt * toolSpeed(heldItem(), b) * g_fx.workMul / std::max(0.05f, hard);
                if (g_breakProg >= 1) {
                    codexFoundBlock(b);
                    if (isHostRock(b) || isRock(b)) rockDust();
                    bool used = toolSpeed(heldItem(), b) > 1 || BLOCKS[b].needs != TOOL_NONE;
                    breakBlock(x, y, z);
                    if (used) wearHeld(1);
                    g_breakProg = 0; g_breakY = -999;
                }
            }
        }
    } else {
        g_breakProg = 0;
        g_breakY = -999;
    }
    if (bowUpdate(dt, rmb) || b2Launcher(heldItem())) return;  // (the bow has the right button: draw and loose)
    if (!rmb || g_useCd > 0) return;
    g_useCd = 0.2f;
    int held = heldItem();
    if (!g_spectator && toolUse(held, hit, x, y, z, nx, ny, nz)) return;  // fishing, the cast net, chisel, bug net
    if (hit && !g_spectator && contentUseOn(held, x, y, z)) return;  // (content hooks: put out a fire ... content.h)
    if (hit && isStation(W.get(x, y, z)) && stationUse(x, y, z)) return;
    if (hit && isBuilt(W.get(x, y, z)) && !g_spectator && buildUse(x, y, z)) return;  // doors, gates, the workbench
    if (!g_spectator && mineUse(held, hit, x, y, z)) return;  // (v109: blasting powder)
    if (hit && !g_spectator && !crouch && habitatUse(x, y, z)) return;
    if (hit && !g_spectator && !crouch && ruinUse(x, y, z)) return;  // (v112: carvings and murals)  // (v107: what this habitat suits)
    if (hit && !g_spectator && farmUse(held, x, y, z, nx, ny, nz, crouch)) return;  // till, plant, ask a crop, grind
    if (hit && isBuildItem(held) && buildItemBlock(held)) {
        if (buildPlace(held, x, y, z, nx, ny, nz)) { takeHeld(1); if (held == IT_HABITAT) habitatPlaced(x + nx, y + ny, z + nz); }
        return;
    }
    if (held == IT_POT && potFill()) return;
    if (needsUse(hit, x, y, z, crouch)) return;  // eat, drink (a pot, or a sip of water by hand), nap on the ground
    if (held == IT_POT_WATER) { potPour(); return; }  // (crouch to pour it out)
    if (isDocItem(held)) { g_readDoc = held; g_readBoardKey = -1; g_screen = SCR_READ; return; }
    if (contentUseHeld(held)) return;  // (instruments, fireworks: content.h)
    BlockId pb = itemBlock(held);
    if (pb != B_AIR && hit) {
        int px = x + nx, py = y + ny, pz = z + nz;
        if (isCover(W.get(x, y, z))) { px = x; py = y; pz = z; }  // placing onto grass replaces it
        if (placeBlock(px, py, pz, pb)) takeHeld(1);
    }
}

// ---------------- items on the ground ----------------
void updateDrops(float dt) {
    for (size_t i = 0; i < g_drops.size(); i++) {
        Drop& d = g_drops[i];
        d.age += dt;
        // settle onto the ground
        int x = (int)std::floor(d.p.x), y = (int)std::floor(d.p.y - 0.15f), z = (int)std::floor(d.p.z);
        if (!solidBlock(W.get(x, y, z)) && d.p.y > YMIN) d.p.y -= 4 * dt;
        if (d.age < 1.0f || PL.hp <= 0) continue;
        dv3 c = PL.pos + v3{0, 0.9f, 0};
        if (len(d.p - c) < 1.6f) {
            if (d.wear) {  // a used tool: it keeps its wear
                for (auto& s : PK.s) if (s.item < 0) { s = Slot{(int16_t)d.item, (int16_t)d.count, (uint16_t)d.wear}; d.count = 0; break; }
                if (!d.count) { g_drops.erase(g_drops.begin() + i); i--; }
                continue;
            }
            int left = PK.add(d.item, d.count);
            if (left < d.count) {
                uiSnd(SND_PICKUP, 0.3f, 0.9f + 0.3f * sndRand());
                d.count = left;
                if (!left) { g_drops.erase(g_drops.begin() + i); i--; }
            }
        }
    }
}

// ---------------- what you know (v101) ----------------
Known g_known;
static bool g_knownQuiet = true;  // the first pass after a new world or a load says nothing
void updateKnown() {
    bool fresh = false;
    auto look = [&](int it) { if (it >= 0 && !g_known.has(it)) fresh = true; };
    for (auto& sl : PK.s) look(sl.item);
    look(PK.cursor.item);
    for (auto& a : g_armor) look(a.item);
    if (!fresh) { g_knownQuiet = false; return; }
    std::vector<char> was(RECIPE_COUNT);
    for (int i = 0; i < RECIPE_COUNT; i++) was[i] = recipeKnown(g_known, RECIPES[i]);
    std::vector<int> hand;  // (v128: the tech tree's hand recipes are announced too)
    contentRecipesAt(AT_HAND, hand);
    std::vector<char> wasC(hand.size());
    for (size_t i = 0; i < hand.size(); i++) wasC[i] = contentRecipeKnown(g_known, hand[i]);
    for (auto& sl : PK.s) if (g_known.mark(sl.item) && !g_knownQuiet) researchFirstHeld(sl.item);
    if (g_known.mark(PK.cursor.item) && !g_knownQuiet) researchFirstHeld(PK.cursor.item);
    for (auto& a : g_armor) g_known.mark(a.item);
    std::string line;
    int n = 0;
    for (int i = 0; i < RECIPE_COUNT; i++)
        if (!was[i] && !RECIPES[i].bench && recipeKnown(g_known, RECIPES[i])) {
            if (n++ < 4) line += std::string(line.empty() ? "" : ", ") + TR(RECIPES[i].name);
        }
    for (size_t i = 0; i < hand.size(); i++)
        if (!wasC[i] && contentRecipeKnown(g_known, hand[i]))
            if (n++ < 4) line += std::string(line.empty() ? "" : ", ") + TR(contentRecipes()[hand[i]].src->name);
    if (n > 4) line += TRF(" and %d more", n - 4);
    if (n && !g_knownQuiet) say(TRF("New to make by hand (E): %s.", line.c_str()));
    g_knownQuiet = false;
}
void knownSave(FILE* f) { fwrite("KNOW", 4, 1, f); fwrite(g_known.bits, sizeof g_known.bits, 1, f); }
bool knownLoad(FILE* f) {
    char tag[4];
    if (fread(tag, 4, 1, f) != 1 || memcmp(tag, "KNOW", 4) || fread(g_known.bits, sizeof g_known.bits, 1, f) != 1) { g_known = Known{}; return false; }
    return true;
}

// ---------------- death and the start ----------------
void killPlayer(const char* why) {
    PL.hp = 0;
    say(why, false);
    craftGridReturn();  // (the crafting grid's things go in the pile too)
    deathPile(PL.pos);
    g_deathPos = PL.pos;
    g_hasDeathPos = true;
    g_screen = SCR_NONE;
    bool bed = g_hasBed, hadBed = g_hasBed;
    if (bed) {  // your bed, if it still stands (its chunk may need loading first)
        W.chunk(fdiv(g_bedPos[0], CS), fdiv(g_bedPos[2], CS), true);
        bed = isBed(W.get(g_bedPos[0], g_bedPos[1], g_bedPos[2]));
        if (!bed) g_hasBed = false;
    }
    PL.pos = bed ? dv3{g_bedPos[0] + 0.5, g_bedPos[1] + 1.0, g_bedPos[2] + 0.5} : W.gen.spawnPoint();
    PL.vel = {0, 0, 0};
    PL.fallFrom = PL.pos.y;
    surv::died(g_surv);  // needs carry over; weakened for a day (survival.cpp)
    PL.hp = surv::maxHealth(g_surv);
    PL.air = 10;
    say(bed ? "You wake in your bed." : hadBed ? "Your bed is gone. You wake on the riverbank where you started." : "You wake on the riverbank where you started.");
    if (g_surv.weakT > 0) say(g_surv.weak > 1 ? "You are weaker still. Rest, eat and drink well." : "You are weakened for a day: less health, and it won't come back on its own.", false);
}

void newWorld(uint32_t seed, bool fixture) {
    freeAllMeshes();
    W.reset(seed);
    mobsClear();
    g_pot.clear();
    g_store.clear();
    farmClear();
    contentClear();
    mapClear();
    habitatClear();
    miningClear();
    ruinsClear();
    g_facing.clear();
    g_drops.clear();
    g_arrows.clear();
    beaconsClear();
    fluidsClear();
    for (auto& a : g_armor) a = Slot{};
    PK.clear();
    g_known = Known{};
    g_knownQuiet = true;
    {   // the survival needs start fresh; the difficulty stays as chosen
        uint8_t d = g_surv.diff;
        g_surv = surv::State{};
        g_surv.diff = d;
        g_hasDeathPos = false;
        g_hasBed = false;
    }
    PL = Player{};
    PL.pos = W.gen.spawnPoint();
    PL.fallFrom = PL.pos.y;
    PL.yaw = -PI / 2;  // facing the river (west)
    g_time = 0;
    {   // the first morning: a little after sunrise, whatever the season
        float yt = W.gen.yearAt(0);
        g_tod = surv::sunriseClock(yt) + surv::daylightFrac(yt) * 0.15f;
    }
    g_screen = SCR_NONE;
    int cx, cy, cz;
    W.gen.clayBank(cx, cy, cz);
    say(TRF("A river. On the near bank, about %d blocks along, the earth shows grey: clay.",
             (int)std::round(len(dv3{cx + 0.5, 0, cz + 0.5} - dv3{PL.pos.x, 0, PL.pos.z}))));
    if (fixture) {
        for (int it : {IT_STUDY, IT_POTBENCH, IT_RACK, IT_KILN, IT_PINBOARD}) PK.add(it, 1);
        PK.add(IT_CLAY, 8);
        PK.add(IT_LOG, 6);
        PK.add(IT_PAPER, 8);
        PK.add(IT_KNIFE, 1);
        PK.add(IT_AXE, 1);
        PK.add(pot::newDoc(g_pot.docs, pot::NOTEBOOK, "Field notebook"), 1);
        say("Pottery quick start: the stations, clay, logs, paper and a notebook are in your pack.");
    }
}

// Away time (v122, bryce.h): the world time a job missed while its chunk was not loaded, given back 240 s a frame at most.
float AwayClock::take(int64_t k, float dt) {
    if (world != g_worldDir) { seen.clear(); debt.clear(); world = g_worldDir; }
    auto it = seen.find(k);
    if (it != seen.end()) {
        double gap = g_time - it->second - dt;
        if (gap > 1.0) { float& d = debt[k]; d = std::min(d + (float)gap, 4 * 1440.0f); }  // (four world days at most)
    }
    seen[k] = g_time;
    auto d = debt.find(k);
    if (d == debt.end()) return 0;
    float g = std::min(d->second, 240.0f);
    d->second -= g;
    if (d->second <= 0) debt.erase(d);
    return g;
}

// Bryce: procedural FPS / base-builder prototype. Raw Win32 + Vulkan.
#include "vkr.h"
#include "world.h"
#include "audio.h"
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>
#include <algorithm>

// ============================================================ platform
static Renderer R;
static World W;
static DrawLists DL;
static HWND g_hwnd;
static bool g_running = true, g_captured = false, g_smoke = false;
static bool keys[256], keysPrev[256];
static bool mouseL, mouseR;
static float mdx, mdy;
static int wheel;
static bool g_fullscreen = false;
static WINDOWPLACEMENT g_wpPrev{sizeof(WINDOWPLACEMENT)};

static bool pressed(int k) { return keys[k] && !keysPrev[k]; }

static void clipToWindow() {
    RECT r;
    GetClientRect(g_hwnd, &r);
    POINT a{r.left, r.top}, b{r.right, r.bottom};
    ClientToScreen(g_hwnd, &a);
    ClientToScreen(g_hwnd, &b);
    RECT cr{a.x, a.y, b.x, b.y};
    ClipCursor(&cr);
}
static void setCapture(bool c) {
    if (c == g_captured) return;
    g_captured = c;
    if (c) {
        clipToWindow();
        while (ShowCursor(FALSE) >= 0) {}
    } else {
        ClipCursor(nullptr);
        while (ShowCursor(TRUE) < 0) {}
    }
    mouseL = mouseR = false;
}
static void toggleFullscreen() {
    DWORD style = GetWindowLong(g_hwnd, GWL_STYLE);
    if (!g_fullscreen) {
        MONITORINFO mi{sizeof(mi)};
        if (GetWindowPlacement(g_hwnd, &g_wpPrev) && GetMonitorInfo(MonitorFromWindow(g_hwnd, MONITOR_DEFAULTTOPRIMARY), &mi)) {
            SetWindowLong(g_hwnd, GWL_STYLE, style & ~WS_OVERLAPPEDWINDOW);
            SetWindowPos(g_hwnd, HWND_TOP, mi.rcMonitor.left, mi.rcMonitor.top, mi.rcMonitor.right - mi.rcMonitor.left,
                         mi.rcMonitor.bottom - mi.rcMonitor.top, SWP_NOOWNERZORDER | SWP_FRAMECHANGED);
        }
    } else {
        SetWindowLong(g_hwnd, GWL_STYLE, style | WS_OVERLAPPEDWINDOW);
        SetWindowPlacement(g_hwnd, &g_wpPrev);
        SetWindowPos(g_hwnd, nullptr, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_NOOWNERZORDER | SWP_FRAMECHANGED);
    }
    g_fullscreen = !g_fullscreen;
    if (g_captured) clipToWindow();
}

static LRESULT CALLBACK wndProc(HWND hw, UINT msg, WPARAM wp, LPARAM lp) {
    switch (msg) {
    case WM_INPUT: {
        RAWINPUT ri;
        UINT sz = sizeof(ri);
        if (GetRawInputData((HRAWINPUT)lp, RID_INPUT, &ri, &sz, sizeof(RAWINPUTHEADER)) != (UINT)-1 && ri.header.dwType == RIM_TYPEMOUSE &&
            !(ri.data.mouse.usFlags & MOUSE_MOVE_ABSOLUTE)) {
            mdx += (float)ri.data.mouse.lLastX;
            mdy += (float)ri.data.mouse.lLastY;
        }
        break;
    }
    case WM_KEYDOWN:
    case WM_SYSKEYDOWN:
        if (wp < 256) keys[wp] = true;
        if (msg == WM_SYSKEYDOWN && wp == VK_F4) break;
        return 0;
    case WM_KEYUP:
    case WM_SYSKEYUP:
        if (wp < 256) keys[wp] = false;
        return 0;
    case WM_LBUTTONDOWN:
        if (!g_captured) setCapture(true);
        else mouseL = true;
        return 0;
    case WM_LBUTTONUP: mouseL = false; return 0;
    case WM_RBUTTONDOWN: if (g_captured) mouseR = true; return 0;
    case WM_RBUTTONUP: mouseR = false; return 0;
    case WM_MOUSEWHEEL: wheel += GET_WHEEL_DELTA_WPARAM(wp) / WHEEL_DELTA; return 0;
    case WM_SIZE:
        R.requestResize();
        if (g_captured) clipToWindow();
        return 0;
    case WM_ACTIVATE:
        if (LOWORD(wp) == WA_INACTIVE) {
            setCapture(false);
            memset(keys, 0, sizeof keys);
        }
        return 0;
    case WM_CLOSE: g_running = false; return 0;
    }
    return DefWindowProcA(hw, msg, wp, lp);
}

// ============================================================ game state
struct Player {
    v3 pos{0, 0, 0}, vel{0, 0, 0};
    float yaw = 0, pitch = 0;
    float hp = 100, maxHp = 100;
    bool onGround = false, inWater = false;
    double lastHurt = -100;
    float bob = 0, stepAcc = 0;
};
static Player P;
static int inv[IT_COUNT];
static int tool = 0;  // 0 blaster, 1 harvester
static float fireCd = 0, recoil = 0, toolSwap = 0, harvestTick = 0;
static double gtime = 0;
static float tod = 0.34f;  // time of day 0..1 (0.5 = noon)
static const float DAY_LEN = 720.0f;
static v3 spawnPoint;
static v3 eye, camF, camR, camU;
static m4 VP;
static Frustum FR;
static float g_fps = 60;

struct Msg { std::string s; v3 c; float t; };
static std::vector<Msg> msgs;
struct Particle { v3 p, v, c; float life, max, size; bool grav; float emis; };
static std::vector<Particle> parts;
struct Tracer { v3 a, b, c; float life, max, w; };
static std::vector<Tracer> tracers;

enum MobType { MOB_BLOB, MOB_SPIKER, MOB_GOLEM, MOB_COUNT };
struct MobDef { const char* name; float hp, speed, dmg, radius; v3 color; };
static const MobDef MOB_DEFS[MOB_COUNT] = {{"Gloop", 30, 5.5f, 8, 0.8f, {0.45f, 0.95f, 0.35f}},
                                           {"Spiker", 55, 7.5f, 12, 0.85f, {0.65f, 0.3f, 0.95f}},
                                           {"Monolith", 160, 3.6f, 24, 1.4f, {0.55f, 0.55f, 0.62f}}};
struct Mob {
    v3 pos, knock{0, 0, 0}, center, wanderDir{0, 0, 0};
    int type;
    float hp, yaw = 0, atkCd = 0, hop = 0, hurtT = 0, wanderT = 0, anim = 0;
    bool aggro = false, alive = true;
};
static std::vector<Mob> mobs;
static float spawnT = 3.0f;
static Rng rng(4242);
static float dmgFlash = 0, deathT = 0, danger = 0;
static bool dead = false;
static float helpT = 14.0f;
static bool showHelp = false;
// harvest HUD info
static const Resource* hudRes = nullptr;
static float hudResFrac = 0;

static void msg(const std::string& s, v3 c = {1, 1, 1}) {
    msgs.push_back({s, c, 4.0f});
    if (msgs.size() > 7) msgs.erase(msgs.begin());
}

static void playAt(Sfx s, v3 p, float vol = 1, float pitch = 1) {
    v3 d = p - eye;
    float dist = len(d);
    if (dist > 90) return;
    float att = 1.0f / (1.0f + dist * 0.07f);
    float pan = dist > 0.01f ? clampf(dot(d * (1.0f / dist), camR) * 0.85f, -1, 1) : 0;
    audio::play(s, vol * att, pitch, pan);
}

static void addItem(Item it, int n) {
    if (n <= 0) return;
    inv[it] += n;
    char b[64];
    snprintf(b, sizeof b, "+%d %s", n, ITEM_NAMES[it]);
    msg(b, ITEM_COLORS[it]);
    audio::play(SFX_PICKUP, 0.7f, it >= IT_CRYSTAL ? 1.25f : 1.0f);
}

static void burst(v3 p, v3 c, int n, float speed, float size, float life, bool grav = true, float emis = 0.6f) {
    for (int i = 0; i < n; i++) {
        v3 d = norm({rng.range(-1, 1), rng.range(-0.2f, 1), rng.range(-1, 1)});
        parts.push_back({p, d * speed * rng.range(0.4f, 1.0f), c, life * rng.range(0.6f, 1.0f), life, size * rng.range(0.6f, 1.2f), grav, emis});
    }
}

static float raySphere(v3 o, v3 d, v3 c, float r) {
    v3 oc = o - c;
    float b = dot(oc, d), cc = dot(oc, oc) - r * r, h = b * b - cc;
    if (h < 0) return -1;
    h = std::sqrt(h);
    float t = -b - h;
    if (t < 0) t = -b + h;
    return t < 0 ? -1 : t;
}

// ============================================================ draw helpers
static Instance mkInst(const m4& M, v3 c, float a, float gloss, float refl, float emis, float type) {
    Instance i;
    memcpy(i.m, M.m, sizeof i.m);
    i.col[0] = c.x; i.col[1] = c.y; i.col[2] = c.z; i.col[3] = a;
    i.mat[0] = gloss; i.mat[1] = refl; i.mat[2] = emis; i.mat[3] = type;
    return i;
}
static void addO(MeshId m, const m4& M, v3 c, float gloss = 0.3f, float refl = 0, float emis = 0) { DL.opaque[m].push_back(mkInst(M, c, 1, gloss, refl, emis, 0)); }
static void addB(MeshId m, const m4& M, v3 c, float a, float gloss = 0.3f, float refl = 0, float emis = 0, float type = 0) { DL.blend[m].push_back(mkInst(M, c, a, gloss, refl, emis, type)); }
static void addV(MeshId m, const m4& M, v3 c, float gloss = 0.8f, float refl = 0.5f, float emis = 0) { DL.view[m].push_back(mkInst(M, c, 1, gloss, refl, emis, 0)); }

static float HW, HH;
static void hRect(float x, float y, float w, float h, v4 c) {
    float u = (R.atlasW - 2) / (float)R.atlasW, v = (R.atlasH - 2) / (float)R.atlasH;
    HudVert a{x, y, u, v, c.x, c.y, c.z, c.w}, b{x + w, y, u, v, c.x, c.y, c.z, c.w}, cc{x + w, y + h, u, v, c.x, c.y, c.z, c.w}, d{x, y + h, u, v, c.x, c.y, c.z, c.w};
    DL.hud.insert(DL.hud.end(), {a, b, cc, a, cc, d});
}
static float textW(const char* s, float size) { return strlen(s) * R.fontAdvance * size / R.fontCellH; }
static float hText1(float x, float y, float size, const char* s, v4 c) {
    float sc = size / R.fontCellH, adv = R.fontAdvance * sc, gw = R.fontCellW * sc;
    float x0 = x;
    for (const char* p = s; *p; p++) {
        int ch = (unsigned char)*p;
        if (ch < 32 || ch > 127) ch = '?';
        int idx = ch - 32;
        float u0 = (idx % 16) * R.fontCellW / (float)R.atlasW, v0 = (idx / 16) * R.fontCellH / (float)R.atlasH;
        float u1 = u0 + R.fontCellW / (float)R.atlasW, v1 = v0 + R.fontCellH / (float)R.atlasH;
        if (ch != ' ') {
            HudVert a{x, y, u0, v0, c.x, c.y, c.z, c.w}, b{x + gw, y, u1, v0, c.x, c.y, c.z, c.w}, cc{x + gw, y + size, u1, v1, c.x, c.y, c.z, c.w}, d{x, y + size, u0, v1, c.x, c.y, c.z, c.w};
            DL.hud.insert(DL.hud.end(), {a, b, cc, a, cc, d});
        }
        x += adv;
    }
    return x - x0;
}
static float hText(float x, float y, float size, const char* s, v4 c) {
    hText1(x + 2, y + 2, size, s, {0, 0, 0, c.w * 0.6f});
    return hText1(x, y, size, s, c);
}
static bool project(v3 p, float& sx, float& sy) {
    v4 c = mulv(VP, V4(p, 1));
    if (c.w < 0.1f) return false;
    sx = (c.x / c.w * 0.5f + 0.5f) * HW;
    sy = (c.y / c.w * 0.5f + 0.5f) * HH;
    return true;
}

// ============================================================ gameplay
static void hurtPlayer(float dmg, v3 dir) {
    if (dead) return;
    P.hp -= dmg;
    P.vel += dir * 9.0f + v3{0, 4.5f, 0};
    P.onGround = false;
    dmgFlash = 0.55f;
    P.lastHurt = gtime;
    audio::play(SFX_HURT, 0.9f, rng.range(0.9f, 1.1f));
    if (P.hp <= 0) {
        P.hp = 0;
        dead = true;
        deathT = 4.0f;
        msg("You were knocked out!", {1, 0.4f, 0.3f});
    }
}

static void killMob(Mob& m) {
    m.alive = false;
    const MobDef& d = MOB_DEFS[m.type];
    burst(m.center, d.color, 26, 9, 0.18f, 1.0f);
    playAt(SFX_MOB_DIE, m.center, 1.0f, m.type == MOB_GOLEM ? 0.6f : (m.type == MOB_SPIKER ? 1.2f : 1.0f));
    switch (m.type) {
    case MOB_BLOB: addItem(IT_GEL, rng.irange(1, 3)); break;
    case MOB_SPIKER:
        addItem(IT_GEL, rng.irange(2, 3));
        if (rng.f() < 0.35f) addItem(IT_IRON, rng.irange(1, 2));
        break;
    case MOB_GOLEM:
        addItem(IT_STONE, rng.irange(4, 8));
        if (rng.f() < 0.5f) addItem(IT_CRYSTAL, rng.irange(1, 2));
        if (rng.f() < 0.25f) addItem(IT_GOLD, 1);
        break;
    }
}

static void damageMob(Mob& m, float dmg, v3 dir) {
    m.hp -= dmg;
    m.hurtT = 0.15f;
    m.aggro = true;
    float kb = m.type == MOB_GOLEM ? 2.0f : 7.0f;
    m.knock += v3{dir.x, 0, dir.z} * kb;
    playAt(SFX_MOB_HIT, m.center, 0.8f, m.type == MOB_GOLEM ? 0.6f : rng.range(0.9f, 1.2f));
    if (m.hp <= 0) killMob(m);
}

static m4 viewBasis() { return basis(camR, camU, -camF, eye); }
static v3 gunOffset() {
    float bobX = std::sin(P.bob) * 0.012f, bobY = std::fabs(std::cos(P.bob)) * 0.014f;
    return {0.30f + bobX, -0.27f + bobY - toolSwap * 0.45f, -0.55f + recoil * 0.07f};
}
static v3 muzzleWorld() {
    v3 o = gunOffset() + v3{0, 0.02f, -0.48f};
    v4 w = mulv(viewBasis(), V4(o, 1));
    return {w.x, w.y, w.z};
}

static void fireBlaster() {
    v3 o = eye, d = camF;
    float best = 220;
    Mob* hitMob = nullptr;
    for (auto& m : mobs) {
        if (!m.alive) continue;
        float t = raySphere(o, d, m.center, MOB_DEFS[m.type].radius * 1.1f);
        if (t > 0 && t < best) { best = t; hitMob = &m; }
    }
    float tt = raycastTerrain(o, d, best);
    bool hitSomething = hitMob != nullptr;
    if (tt > 0 && tt < best) { best = tt; hitMob = nullptr; hitSomething = true; }
    W.forNearbyRes(o, 80, [&](Resource& r) {
        float t = raySphere(o, d, r.hitCenter(), r.hitRadius() * 0.75f);
        if (t > 0 && t < best) { best = t; hitMob = nullptr; hitSomething = true; }
    });
    v3 hp = o + d * best;
    tracers.push_back({muzzleWorld(), hp, {0.4f, 0.95f, 1.0f}, 0.09f, 0.09f, 0.025f});
    if (hitMob) {
        damageMob(*hitMob, 12, d);
        burst(hp, MOB_DEFS[hitMob->type].color, 8, 5, 0.1f, 0.4f);
    } else if (hitSomething) {
        burst(hp, {0.6f, 0.9f, 1.0f}, 6, 4, 0.07f, 0.35f, true, 1.5f);
    }
    audio::play(SFX_SHOOT, 0.55f, rng.range(0.95f, 1.05f));
    recoil = 1.0f;
    fireCd = 0.16f;
}

static void harvest(float dt) {
    v3 o = eye, d = camF;
    Resource* target = nullptr;
    float best = 7.0f;
    W.forNearbyRes(o, 10, [&](Resource& r) {
        float t = raySphere(o, d, r.hitCenter(), r.hitRadius());
        if (t > 0 && t < best) { best = t; target = &r; }
    });
    float tt = raycastTerrain(o, d, best);
    if (tt > 0 && tt < best) target = nullptr;
    v3 end = o + d * (target ? best : 6.0f);
    float pulse = 0.5f + 0.5f * std::sin((float)gtime * 40);
    tracers.push_back({muzzleWorld(), end, {1.0f, 0.6f + 0.2f * pulse, 0.2f}, dt * 1.5f, dt * 1.5f, 0.02f + 0.015f * pulse});
    if (!target) return;
    const ResDef& def = RES_DEFS[target->type];
    float power = 1.0f;
    target->hp -= dt * 22.0f * power / def.hardness;
    target->shake = 0.2f;
    hudRes = target;
    hudResFrac = 1.0f - std::max(0.0f, target->hp) / def.hp;
    if (rng.f() < dt * 30) parts.push_back({end, v3{rng.range(-2, 2), rng.range(1, 4), rng.range(-2, 2)}, ITEM_COLORS[def.item], 0.5f, 0.5f, 0.06f, true, 0.4f});
    harvestTick -= dt;
    if (harvestTick <= 0) {
        harvestTick = 0.22f;
        Sfx s = def.item == IT_WOOD ? SFX_HARVEST_WOOD : def.item == IT_STONE ? SFX_HARVEST_STONE : def.item >= IT_CRYSTAL ? SFX_HARVEST_GEM : SFX_HARVEST_ORE;
        audio::play(s, 0.6f, rng.range(0.92f, 1.08f));
    }
    if (target->hp <= 0) {
        target->alive = false;
        W.depleted[target->id] = gtime + 300.0;
        burst(target->hitCenter(), ITEM_COLORS[def.item], 30, 7, 0.16f, 1.1f, true, 0.3f);
        playAt(SFX_BREAK, target->hitCenter(), 1.0f, def.item == IT_WOOD ? 0.8f : 1.1f);
        addItem(def.item, rng.irange(def.minYield, def.maxYield));
        if (target->type >= RES_COPPER && target->type <= RES_GOLD) addItem(IT_STONE, 1);
        hudRes = nullptr;
    }
}

static void updatePlayer(float dt) {
    if (g_captured) {
        const float sens = 0.0011f;
        if (g_smoke) P.pitch = 0.08f;
        P.yaw += mdx * sens;
        P.pitch -= mdy * sens;
        P.pitch = clampf(P.pitch, -1.55f, 1.55f);
    }
    if (dead) {
        deathT -= dt;
        P.vel = {0, 0, 0};
        if (deathT <= 0) {
            dead = false;
            P.hp = P.maxHp;
            P.pos = spawnPoint;
            for (auto& m : mobs) m.aggro = false;
            msg("Back at camp.", {0.8f, 1, 0.8f});
        }
        return;
    }
    v3 fwd{std::sin(P.yaw), 0, -std::cos(P.yaw)}, right{std::cos(P.yaw), 0, std::sin(P.yaw)};
    v3 wish{0, 0, 0};
    if (keys['W']) wish += fwd;
    if (keys['S']) wish -= fwd;
    if (keys['D']) wish += right;
    if (keys['A']) wish -= right;
    if (g_smoke && gtime > 6) wish = fwd;
    if (len(wish) > 0) wish = norm(wish);
    float ground = terrainHeight(P.pos.x, P.pos.z);
    P.inWater = P.pos.y < SEA_LEVEL - 0.9f;
    bool sprint = keys[VK_SHIFT] != 0;
    float speed = (sprint ? 12.0f : 7.0f) * (P.inWater ? 0.55f : 1.0f);
    float accel = P.onGround ? 60.0f : (P.inWater ? 20.0f : 14.0f);
    v3 hv{P.vel.x, 0, P.vel.z};
    v3 target = wish * speed;
    v3 diff = target - hv;
    float dl = len(diff), maxd = accel * dt;
    if (dl > maxd) diff = diff * (maxd / dl);
    // keep momentum from knockback in air
    if (!P.onGround && len(wish) == 0) diff = diff * 0.1f;
    P.vel.x += diff.x;
    P.vel.z += diff.z;
    if (P.inWater) {
        P.vel.y -= 6.0f * dt;
        P.vel.y *= std::exp(-dt * 2.5f);
        if (keys[VK_SPACE]) P.vel.y += 16.0f * dt;
        if (P.pos.y < SEA_LEVEL - 1.6f) P.vel.y += 9.0f * dt;  // buoyancy
    } else {
        P.vel.y -= 24.0f * dt;
    }
    if (keys[VK_SPACE] && P.onGround && !P.inWater) {
        P.vel.y = 8.0f;
        P.onGround = false;
        audio::play(SFX_JUMP, 0.5f);
    }
    v3 np = P.pos + P.vel * dt;
    // Block walking straight up cliffs.
    float gNew = terrainHeight(np.x, np.z);
    if (P.onGround && gNew - P.pos.y > 0.7f && terrainNormal(np.x, np.z).y < 0.55f) {
        np.x = P.pos.x;
        np.z = P.pos.z;
        gNew = ground;
    }
    // Collide with trees and rocks.
    W.forNearbyRes(np, 5, [&](Resource& r) {
        float rad = (r.type <= RES_OAK ? 0.4f : 0.95f) * r.scale + 0.35f;
        float dx = np.x - r.pos.x, dz = np.z - r.pos.z, d2 = dx * dx + dz * dz;
        if (d2 < rad * rad && np.y < r.pos.y + (r.type <= RES_OAK ? 5.0f : 1.4f) * r.scale) {
            float d = std::sqrt(d2) + 1e-4f;
            np.x = r.pos.x + dx / d * rad;
            np.z = r.pos.z + dz / d * rad;
        }
    });
    gNew = terrainHeight(np.x, np.z);
    bool wasGround = P.onGround;
    float fallSpeed = P.vel.y;
    if (np.y <= gNew) {
        np.y = gNew;
        if (P.vel.y < 0) P.vel.y = 0;
        P.onGround = true;
        if (!wasGround && fallSpeed < -9.0f) audio::play(SFX_LAND, clampf(-fallSpeed / 20.0f, 0.3f, 1.0f));
    } else if (np.y - gNew < 0.08f && P.vel.y <= 0) {
        np.y = gNew;
        P.onGround = true;
    } else P.onGround = false;
    if (P.inWater) P.onGround = false;
    if (!P.inWater && np.y < SEA_LEVEL - 0.9f && P.pos.y >= SEA_LEVEL - 0.9f) audio::play(SFX_SPLASH, 0.8f);
    P.pos = np;
    float hs = std::sqrt(P.vel.x * P.vel.x + P.vel.z * P.vel.z);
    if (P.onGround && hs > 0.5f) {
        P.bob += dt * hs * 1.1f;
        P.stepAcc += hs * dt;
        if (P.stepAcc > (sprint ? 2.8f : 2.2f)) {
            P.stepAcc = 0;
            audio::play(SFX_STEP, 0.6f, rng.range(0.85f, 1.15f));
        }
    }
    // Regen
    if (gtime - P.lastHurt > 5.0 && P.hp < P.maxHp) P.hp = std::min(P.maxHp, P.hp + 5.0f * dt);

    // Tools
    int prevTool = tool;
    if (pressed('1')) tool = 0;
    if (pressed('2')) tool = 1;
    if (wheel != 0) tool = (tool + 1) & 1;
    if (g_smoke) tool = ((int)(gtime / 2.0)) & 1;
    if (tool != prevTool) { toolSwap = 1.0f; audio::play(SFX_UI, 0.5f); }
    toolSwap = std::max(0.0f, toolSwap - dt * 4.0f);
    fireCd -= dt;
    recoil = std::max(0.0f, recoil - dt * 8.0f);
    bool trigger = mouseL || (g_smoke && ((int)(gtime * 4)) % 3 == 0);
    hudRes = nullptr;
    if (toolSwap < 0.3f && trigger) {
        if (tool == 0 && fireCd <= 0) fireBlaster();
        if (tool == 1) harvest(dt);
    }
}

static void updateMobs(float dt, float night) {
    // Spawning
    spawnT -= dt;
    int alive = 0;
    for (auto& m : mobs) alive += m.alive;
    int maxMobs = 9 + (int)(night * 12);
    if (spawnT <= 0 && alive < maxMobs && !dead) {
        spawnT = rng.range(0.8f, 2.0f);
        float a = rng.range(0, 2 * PI), dist = rng.range(45, 95);
        float x = P.pos.x + std::cos(a) * dist, z = P.pos.z + std::sin(a) * dist;
        float h = terrainHeight(x, z);
        if (h > 1.5f && std::sqrt(x * x + z * z) > 40) {
            Biome b = biomeAt(x, z, h);
            float roll = rng.f();
            int type = MOB_BLOB;
            float golemChance = 0.06f + (b == BIOME_MOUNTAIN || b == BIOME_SNOW ? 0.2f : 0) + night * 0.1f;
            if (roll < golemChance) type = MOB_GOLEM;
            else if (roll < golemChance + 0.25f + night * 0.15f + (b == BIOME_DESERT ? 0.2f : 0)) type = MOB_SPIKER;
            Mob m{};
            m.type = type;
            m.pos = {x, h, z};
            m.hp = MOB_DEFS[type].hp;
            m.alive = true;
            m.hop = rng.f();
            m.center = m.pos;
            mobs.push_back(m);
        }
    }
    int aggroNear = 0;
    for (auto& m : mobs) {
        if (!m.alive) continue;
        const MobDef& def = MOB_DEFS[m.type];
        m.hurtT -= dt;
        m.atkCd -= dt;
        m.anim += dt;
        v3 to = P.pos - m.pos;
        to.y = 0;
        float d = len(to);
        if (d > 190) { m.alive = false; continue; }
        if (d < 32 && !dead) m.aggro = true;
        if (d > 70 || dead) m.aggro = false;
        if (m.aggro && d < 45) aggroNear++;
        v3 dir{0, 0, 0};
        if (m.aggro && d > 0.01f) dir = to * (1.0f / d);
        else {
            m.wanderT -= dt;
            if (m.wanderT <= 0) {
                m.wanderT = rng.range(2, 5);
                float a = rng.range(0, 2 * PI);
                m.wanderDir = rng.f() < 0.4f ? v3{0, 0, 0} : v3{std::cos(a), 0, std::sin(a)};
            }
            dir = m.wanderDir;
        }
        float spd = def.speed * (m.aggro ? 1.0f : 0.35f);
        if (m.type == MOB_BLOB) {
            float prev = m.hop;
            m.hop += dt * (m.aggro ? 2.4f : 1.4f);
            float ph = m.hop - std::floor(m.hop);
            if (std::floor(prev) != std::floor(m.hop) && d < 40) playAt(SFX_HOP, m.pos, 0.5f, rng.range(0.9f, 1.3f));
            if (ph > 0.6f) spd = 0;
            else spd *= 1.5f;
        }
        v3 np = m.pos + dir * (spd * dt) + m.knock * dt;
        m.knock *= std::exp(-dt * 5.0f);
        if (terrainHeight(np.x, np.z) > 0.4f) { m.pos.x = np.x; m.pos.z = np.z; }
        else m.wanderT = 0;
        m.pos.y = terrainHeight(m.pos.x, m.pos.z);
        if (len(dir) > 0.01f) {
            float ty = std::atan2(dir.x, -dir.z), dy = ty - m.yaw;
            while (dy > PI) dy -= 2 * PI;
            while (dy < -PI) dy += 2 * PI;
            m.yaw += dy * std::min(1.0f, dt * 8.0f);
        }
        // body centre for hits/rendering
        if (m.type == MOB_BLOB) {
            float ph = m.hop - std::floor(m.hop);
            float h = ph < 0.6f ? std::sin(ph / 0.6f * PI) * 1.1f : 0;
            m.center = m.pos + v3{0, def.radius * 0.85f + h, 0};
        } else if (m.type == MOB_SPIKER) {
            m.center = m.pos + v3{0, 1.3f + std::sin(m.anim * 3) * 0.2f, 0};
        } else {
            m.center = m.pos + v3{0, 1.9f, 0};
        }
        float dyP = std::fabs(P.pos.y + 0.9f - m.center.y);
        if (d < def.radius + 0.9f && dyP < 2.5f && m.atkCd <= 0 && !dead) {
            hurtPlayer(def.dmg, d > 0.01f ? to * (1.0f / d) : v3{0, 0, 1});
            m.atkCd = 1.2f;
        }
    }
    // separation
    for (size_t i = 0; i < mobs.size(); i++)
        for (size_t j = i + 1; j < mobs.size(); j++) {
            Mob &a = mobs[i], &b = mobs[j];
            if (!a.alive || !b.alive) continue;
            v3 d = a.pos - b.pos;
            d.y = 0;
            float l = len(d), rr = MOB_DEFS[a.type].radius + MOB_DEFS[b.type].radius;
            if (l < rr && l > 1e-4f) {
                v3 push = d * ((rr - l) / l * 0.5f);
                a.pos += push;
                b.pos -= push;
            }
        }
    mobs.erase(std::remove_if(mobs.begin(), mobs.end(), [](const Mob& m) { return !m.alive; }), mobs.end());
    danger += (clampf(aggroNear / 3.0f, 0, 1) - danger) * std::min(1.0f, dt * 0.8f);
}

static void updateEffects(float dt) {
    for (auto& p : parts) {
        p.life -= dt;
        if (p.grav) p.v.y -= 14.0f * dt;
        p.p += p.v * dt;
        float g = terrainHeight(p.p.x, p.p.z);
        if (p.p.y < g) { p.p.y = g; p.v = p.v * 0.3f; p.v.y = std::fabs(p.v.y); }
    }
    parts.erase(std::remove_if(parts.begin(), parts.end(), [](const Particle& p) { return p.life <= 0; }), parts.end());
    if (parts.size() > 3000) parts.erase(parts.begin(), parts.begin() + (parts.size() - 3000));
    for (auto& t : tracers) t.life -= dt;
    tracers.erase(std::remove_if(tracers.begin(), tracers.end(), [](const Tracer& t) { return t.life <= 0; }), tracers.end());
    for (auto& m : msgs) m.t -= dt;
    msgs.erase(std::remove_if(msgs.begin(), msgs.end(), [](const Msg& m) { return m.t <= 0; }), msgs.end());
    dmgFlash = std::max(0.0f, dmgFlash - dt);
}

// ============================================================ rendering of game objects
static void drawResource(const Resource& r) {
    float s = r.scale;
    v3 p = r.pos;
    if (r.shake > 0) p.x += std::sin((float)gtime * 70) * 0.06f * r.shake / 0.2f;
    switch (r.type) {
    case RES_PINE: {
        addO(MESH_CYL, segment(p, p + v3{0, 2.2f * s, 0}, 0.26f * s), {0.42f, 0.27f, 0.15f}, 0.1f);
        v3 g{0.12f, 0.34f, 0.16f};
        addO(MESH_CONE, translate(p + v3{0, 1.4f * s, 0}) * rotY(r.yaw) * scale(v3{1.6f, 2.3f, 1.6f} * s), g, 0.25f);
        addO(MESH_CONE, translate(p + v3{0, 2.6f * s, 0}) * rotY(r.yaw + 1) * scale(v3{1.2f, 2.0f, 1.2f} * s), g * 1.1f, 0.25f);
        addO(MESH_CONE, translate(p + v3{0, 3.7f * s, 0}) * rotY(r.yaw + 2) * scale(v3{0.8f, 1.7f, 0.8f} * s), g * 1.2f, 0.25f);
        break;
    }
    case RES_OAK: {
        addO(MESH_CYL, segment(p, p + v3{0, 2.8f * s, 0}, 0.33f * s), {0.45f, 0.3f, 0.17f}, 0.1f);
        v3 g{0.26f, 0.5f, 0.14f};
        addO(MESH_SPHERE, translate(p + v3{0, 3.6f * s, 0}) * scale(v3{1.9f, 1.55f, 1.9f} * s), g, 0.45f, 0.05f);
        v3 o1{std::cos(r.yaw) * 1.2f * s, 2.9f * s, std::sin(r.yaw) * 1.2f * s};
        addO(MESH_SPHERE, translate(p + o1) * scale(v3{1.1f, 1.0f, 1.1f} * s), g * 0.9f, 0.45f, 0.05f);
        break;
    }
    case RES_ROCK:
        addO(MESH_ROCK, translate(p + v3{0, 0.5f * s, 0}) * rotY(r.yaw) * scale(v3{1.15f, 0.8f, 1.0f} * s), {0.55f, 0.53f, 0.5f}, 0.15f);
        break;
    case RES_COPPER:
    case RES_IRON:
    case RES_GOLD: {
        addO(MESH_ROCK, translate(p + v3{0, 0.45f * s, 0}) * rotY(r.yaw) * scale(v3{1.1f, 0.75f, 1.0f} * s), {0.36f, 0.34f, 0.33f}, 0.15f);
        v3 c = ITEM_COLORS[RES_DEFS[r.type].item];
        for (int k = 0; k < 4; k++) {
            float a = r.yaw + k * 1.7f;
            v3 q = p + v3{std::cos(a) * 0.55f * s, (0.5f + 0.25f * (k & 1)) * s, std::sin(a) * 0.55f * s};
            addO(MESH_OCTA, translate(q) * rotY(a) * rotZ(0.5f) * scale(v3{0.22f, 0.36f, 0.22f} * s), c, 0.95f, 0.65f, 0.05f);
        }
        break;
    }
    case RES_CRYSTAL:
    case RES_RUBY: {
        v3 c = ITEM_COLORS[RES_DEFS[r.type].item];
        for (int k = 0; k < 5; k++) {
            float a = r.yaw + k * 1.26f, tilt = k == 0 ? 0.0f : 0.45f;
            float h = (k == 0 ? 1.5f : 0.9f) * s;
            m4 M = translate(p + v3{std::cos(a) * 0.15f * s, 0.2f * s, std::sin(a) * 0.15f * s}) * rotY(-a) * rotZ(tilt) * translate({0, h * 0.5f, 0}) * scale(v3{0.28f * s, h * 0.6f, 0.28f * s});
            addO(MESH_OCTA, M, c, 1.0f, 0.45f, 0.35f);
        }
        break;
    }
    }
}

static void drawMob(const Mob& m) {
    const MobDef& def = MOB_DEFS[m.type];
    v3 col = m.hurtT > 0 ? v3{1, 1, 1} : def.color;
    float em = m.hurtT > 0 ? 0.8f : 0.0f;
    float r = def.radius;
    m4 face = translate(m.center) * rotY(m.yaw);
    auto eyes = [&](float fwd, float up, float sep, float size) {
        for (int s = -1; s <= 1; s += 2) {
            addO(MESH_SPHERE, face * translate({s * sep, up, -fwd}) * scale(v3{size, size, size}), {1, 1, 1}, 0.9f, 0.2f);
            addO(MESH_SPHERE, face * translate({s * sep, up, -fwd - size * 0.6f}) * scale(v3{size * 0.5f, size * 0.5f, size * 0.5f}), {0.02f, 0.02f, 0.03f}, 1.0f, 0.3f);
        }
    };
    if (m.type == MOB_BLOB) {
        float ph = m.hop - std::floor(m.hop);
        float sq = ph < 0.6f ? 0.15f * std::sin(ph / 0.6f * PI) : -0.18f * std::sin((ph - 0.6f) / 0.4f * PI);
        addO(MESH_SPHERE, face * scale(v3{r * (1 - sq * 0.6f), r * (1 + sq), r * (1 - sq * 0.6f)}), col, 0.95f, 0.3f, em);
        eyes(r * 0.78f, r * 0.25f, r * 0.33f, r * 0.2f);
    } else if (m.type == MOB_SPIKER) {
        addO(MESH_SPHERE, face * scale(v3{r, r, r}), col, 0.9f, 0.35f, em);
        float spin = m.anim * (m.aggro ? 4.0f : 1.0f);
        for (int k = 0; k < 8; k++) {
            float a = spin + k * (2 * PI / 8), e = (k & 1) ? 0.5f : -0.4f;
            v3 dir{std::cos(a) * std::cos(e), std::sin(e), std::sin(a) * std::cos(e)};
            addO(MESH_CONE, segment(m.center + dir * (r * 0.8f), m.center + dir * (r * 1.7f), r * 0.22f), {0.95f, 0.9f, 0.75f}, 0.8f, 0.4f);
        }
        eyes(r * 0.85f, r * 0.2f, r * 0.3f, r * 0.2f);
    } else {
        v3 stone = m.hurtT > 0 ? v3{1, 1, 1} : def.color;
        float step = std::sin(m.anim * 4.0f) * (m.aggro ? 0.3f : 0.1f);
        m4 base = translate(m.pos) * rotY(m.yaw);
        addO(MESH_CUBE, base * translate({-0.55f, 0.55f, step}) * scale({0.35f, 0.55f, 0.4f}), stone * 0.85f, 0.2f);
        addO(MESH_CUBE, base * translate({0.55f, 0.55f, -step}) * scale({0.35f, 0.55f, 0.4f}), stone * 0.85f, 0.2f);
        addO(MESH_CUBE, base * translate({0, 1.75f, 0}) * scale({1.0f, 0.75f, 0.6f}), stone, 0.3f, 0.05f, em);
        addO(MESH_CUBE, base * translate({0, 2.85f, 0}) * scale({0.5f, 0.38f, 0.45f}), stone * 1.05f, 0.3f, 0.05f, em);
        addO(MESH_CUBE, base * translate({0, 2.9f, -0.46f}) * scale({0.32f, 0.07f, 0.03f}), {1.0f, 0.55f, 0.1f}, 0.5f, 0, 1.5f);
        addO(MESH_CUBE, base * translate({-1.25f, 1.6f, step * 0.5f}) * scale({0.25f, 0.7f, 0.28f}), stone * 0.9f, 0.2f);
        addO(MESH_CUBE, base * translate({1.25f, 1.6f, -step * 0.5f}) * scale({0.25f, 0.7f, 0.28f}), stone * 0.9f, 0.2f);
        addO(MESH_TORUS, base * translate({0, 1.75f, 0}) * scale({1.15f, 1.6f, 0.8f}), {1.0f, 0.78f, 0.25f}, 0.95f, 0.7f);
    }
}

static void drawViewmodel() {
    m4 C = viewBasis() * translate(gunOffset()) * rotX(recoil * 0.12f);
    if (tool == 0) {
        v3 chrome{0.85f, 0.87f, 0.92f};
        addV(MESH_CUBE, C * translate({0, 0, 0.05f}) * scale({0.06f, 0.075f, 0.17f}), chrome, 0.95f, 0.75f);
        addV(MESH_CYL, C * translate({0, 0.02f, -0.1f}) * rotX(-PI / 2) * scale({0.028f, 0.38f, 0.028f}), chrome, 0.95f, 0.85f);
        addV(MESH_TORUS, C * translate({0, 0.02f, -0.2f}) * rotX(-PI / 2) * scale({0.055f, 0.1f, 0.055f}), {0.3f, 0.9f, 1.0f}, 0.9f, 0.3f, 1.2f);
        addV(MESH_TORUS, C * translate({0, 0.02f, -0.36f}) * rotX(-PI / 2) * scale({0.045f, 0.1f, 0.045f}), {0.3f, 0.9f, 1.0f}, 0.9f, 0.3f, 1.2f);
        addV(MESH_CUBE, C * translate({0, -0.1f, 0.13f}) * rotX(0.25f) * scale({0.032f, 0.085f, 0.04f}), {0.15f, 0.15f, 0.18f}, 0.4f, 0.1f);
        addV(MESH_SPHERE, C * translate({0, 0.1f, 0.06f}) * scale({0.025f, 0.025f, 0.025f}), {0.3f, 0.9f, 1.0f}, 1.0f, 0.2f, 1.5f);
        if (recoil > 0.6f) addV(MESH_SPHERE, C * translate({0, 0.02f, -0.52f}) * scale(v3{0.06f, 0.06f, 0.1f} * recoil), {0.6f, 0.95f, 1.0f}, 0, 0, 3.0f);
    } else {
        v3 gold{1.0f, 0.72f, 0.28f};
        float spin = (float)gtime * (mouseL ? 18.0f : 3.0f);
        addV(MESH_CUBE, C * translate({0, 0, 0.05f}) * scale({0.07f, 0.07f, 0.15f}), gold, 0.95f, 0.7f);
        addV(MESH_CONE, C * translate({0, 0.02f, -0.1f}) * rotX(-PI / 2) * scale({0.05f, 0.32f, 0.05f}), {0.85f, 0.87f, 0.92f}, 0.95f, 0.85f);
        addV(MESH_TORUS, C * translate({0, 0.02f, -0.18f}) * rotX(-PI / 2) * rotY(spin) * scale({0.07f, 0.12f, 0.07f}), {1.0f, 0.5f, 0.15f}, 0.9f, 0.3f, mouseL ? 1.5f : 0.4f);
        addV(MESH_CUBE, C * translate({0, -0.1f, 0.12f}) * rotX(0.25f) * scale({0.032f, 0.085f, 0.04f}), {0.15f, 0.15f, 0.18f}, 0.4f, 0.1f);
    }
}

// ============================================================ HUD
static void drawHud(float night) {
    HW = (float)R.width;
    HH = (float)R.height;
    float ui = std::max(0.75f, HH / 1080.0f);
    float cx = HW * 0.5f, cy = HH * 0.5f;
    if (P.inWater && eye.y < SEA_LEVEL) hRect(0, 0, HW, HH, {0.05f, 0.25f, 0.4f, 0.35f});
    if (dmgFlash > 0) hRect(0, 0, HW, HH, {0.8f, 0.05f, 0.02f, dmgFlash * 0.45f});
    // crosshair
    v4 ch = {1, 1, 1, 0.85f};
    float g = 5 * ui, l = 9 * ui, t = 2 * ui;
    hRect(cx - g - l, cy - t / 2, l, t, ch);
    hRect(cx + g, cy - t / 2, l, t, ch);
    hRect(cx - t / 2, cy - g - l, t, l, ch);
    hRect(cx - t / 2, cy + g, t, l, ch);
    // harvest target
    if (hudRes) {
        const char* nm = RES_DEFS[hudRes->type].name;
        float s = 24 * ui;
        hText(cx - textW(nm, s) / 2, cy + 30 * ui, s, nm, {1, 1, 1, 0.95f});
        float bw = 200 * ui, bh = 10 * ui;
        hRect(cx - bw / 2, cy + 60 * ui, bw, bh, {0, 0, 0, 0.5f});
        hRect(cx - bw / 2, cy + 60 * ui, bw * hudResFrac, bh, {1.0f, 0.65f, 0.2f, 0.95f});
    }
    // mob health bars
    for (auto& m : mobs) {
        if (m.hp >= MOB_DEFS[m.type].hp) continue;
        float sx, sy;
        if (!project(m.center + v3{0, MOB_DEFS[m.type].radius + 0.6f, 0}, sx, sy)) continue;
        float dist = len(m.center - eye);
        if (dist > 60) continue;
        float bw = 70 * ui * clampf(20.0f / dist, 0.5f, 1.5f), bh = 7 * ui;
        hRect(sx - bw / 2, sy, bw, bh, {0, 0, 0, 0.6f});
        hRect(sx - bw / 2, sy, bw * std::max(0.0f, m.hp / MOB_DEFS[m.type].hp), bh, {0.95f, 0.25f, 0.2f, 0.95f});
    }
    // HP bar
    {
        float x = 30 * ui, y = HH - 60 * ui, w = 320 * ui, h = 22 * ui;
        hRect(x - 3, y - 3, w + 6, h + 6, {0, 0, 0, 0.55f});
        float f = P.hp / P.maxHp;
        hRect(x, y, w * f, h, {lerpf(0.9f, 0.3f, f), lerpf(0.2f, 0.85f, f), 0.25f, 0.95f});
        char b[32];
        snprintf(b, sizeof b, "HP %d", (int)std::ceil(P.hp));
        hText(x + 8 * ui, y - 1 * ui, h, b, {1, 1, 1, 1});
    }
    // tool bar
    {
        const char* names[2] = {"1  Blaster", "2  Harvester"};
        float w = 190 * ui, h = 40 * ui, x0 = cx - w - 6 * ui, y = HH - 70 * ui;
        for (int i = 0; i < 2; i++) {
            float x = x0 + i * (w + 12 * ui);
            hRect(x, y, w, h, i == tool ? v4{0.95f, 0.75f, 0.3f, 0.75f} : v4{0, 0, 0, 0.45f});
            hText(x + 14 * ui, y + 7 * ui, 26 * ui, names[i], {1, 1, 1, i == tool ? 1.0f : 0.7f});
        }
    }
    // inventory
    {
        float x = 24 * ui, y = 24 * ui, s = 24 * ui;
        hRect(x - 10 * ui, y - 10 * ui, 250 * ui, (IT_COUNT * 30 + 16) * ui, {0, 0, 0, 0.35f});
        for (int i = 0; i < IT_COUNT; i++) {
            v3 c = ITEM_COLORS[i];
            hRect(x, y + 4 * ui, 16 * ui, 16 * ui, {c.x, c.y, c.z, 1});
            char b[48];
            snprintf(b, sizeof b, "%-8s %5d", ITEM_NAMES[i], inv[i]);
            hText(x + 26 * ui, y, s, b, {1, 1, 1, inv[i] ? 1.0f : 0.45f});
            y += 30 * ui;
        }
    }
    // top-right status
    {
        char b[96];
        Biome bm = biomeAt(P.pos.x, P.pos.z, P.pos.y);
        int mins = (int)(tod * 24 * 60);
        snprintf(b, sizeof b, "%s   %02d:%02d %s", BIOME_NAMES[bm], mins / 60, mins % 60, night > 0.5f ? "(night)" : "");
        float s = 26 * ui;
        hText(HW - textW(b, s) - 24 * ui, 22 * ui, s, b, {1, 1, 1, 0.95f});
        snprintf(b, sizeof b, "%d fps", (int)(g_fps + 0.5f));
        hText(HW - textW(b, 20 * ui) - 24 * ui, 54 * ui, 20 * ui, b, {1, 1, 1, 0.5f});
        float y = 90 * ui;
        for (auto& m : msgs) {
            float a = clampf(m.t, 0, 1);
            hText(HW - textW(m.s.c_str(), s) - 24 * ui, y, s, m.s.c_str(), {m.c.x, m.c.y, m.c.z, a});
            y += 30 * ui;
        }
    }
    if (helpT > 0 && g_captured) {
        float a = clampf(helpT, 0, 1);
        const char* h1 = "WASD move  SHIFT sprint  SPACE jump  1/2 or wheel: switch tool  LMB use";
        const char* h2 = "Blast mobs for drops, hold the harvester on trees, rocks and veins.  F1 help  ESC pause";
        float s = 24 * ui;
        hText(cx - textW(h1, s) / 2, HH * 0.22f, s, h1, {1, 1, 1, a});
        hText(cx - textW(h2, s) / 2, HH * 0.22f + 32 * ui, s, h2, {1, 1, 1, a});
    }
    if (dead) {
        hRect(0, 0, HW, HH, {0.1f, 0, 0, 0.5f});
        const char* t1 = "Knocked out";
        hText(cx - textW(t1, 60 * ui) / 2, cy - 80 * ui, 60 * ui, t1, {1, 0.5f, 0.4f, 1});
    }
    if (!g_captured && !g_smoke) {
        hRect(0, 0, HW, HH, {0, 0, 0, 0.55f});
        const char* lines[] = {"BRYCE  (prototype build 1)", "", "Click to play", "",
                               "WASD  move        SHIFT  sprint       SPACE  jump / swim up",
                               "LMB   use tool    1 / 2 / wheel  switch tool",
                               "F11   fullscreen  M  toggle music     ESC  pause", "",
                               "Explore the procedural world, blast mobs, and harvest wood, stone,",
                               "copper, iron, gold, crystal and ruby. Nights bring more monsters."};
        float y = HH * 0.25f;
        for (int i = 0; i < 10; i++) {
            float s = (i == 0 ? 48 : 26) * ui;
            hText(cx - textW(lines[i], s) / 2, y, s, lines[i], {1, 1, 1, 1});
            y += s * 1.3f;
        }
    } else if (showHelp) {
        hRect(cx - 420 * ui, cy - 160 * ui, 840 * ui, 320 * ui, {0, 0, 0, 0.6f});
        const char* lines[] = {"Controls", "WASD move, SHIFT sprint, SPACE jump/swim", "LMB fire blaster / hold harvester", "1/2 or mouse wheel switch tools",
                               "F11 fullscreen, M music on/off, ESC pause", "Harder materials take longer to harvest."};
        float y = cy - 140 * ui;
        for (int i = 0; i < 6; i++) {
            float s = (i == 0 ? 34 : 26) * ui;
            hText(cx - textW(lines[i], s) / 2, y, s, lines[i], {1, 1, 1, 1});
            y += s * 1.5f;
        }
    }
}

// ============================================================ frame
static void buildScene(float night, float day, v3 lightDir, FrameUBO& U) {
    // camera
    camF = {std::sin(P.yaw) * std::cos(P.pitch), std::sin(P.pitch), -std::cos(P.yaw) * std::cos(P.pitch)};
    camR = norm(cross(camF, {0, 1, 0}));
    camU = cross(camR, camF);
    float bobY = P.onGround ? std::sin(P.bob * 2) * 0.04f : 0;
    eye = P.pos + v3{0, dead ? 0.4f : 1.7f + bobY, 0};
    float aspect = R.height ? (float)R.width / R.height : 1.0f;
    const float hfov = 120.0f * PI / 180.0f;  // horizontal FOV
    float vfov = 2.0f * std::atan(std::tan(hfov * 0.5f) / aspect);
    m4 proj = perspective(vfov, aspect, 0.1f, 2500.0f);
    m4 view = lookDir(eye, camF, {0, 1, 0});
    VP = proj * view;
    FR.fromVP(VP);
    U.vp = VP;
    U.ivp = inverse(VP);
    float viewDist = VIEW_CHUNKS * CHUNK_SIZE - 20;
    U.cam = V4(eye, viewDist);

    // terrain chunks
    static std::vector<int> slots;
    slots.clear();
    for (auto& kv : W.chunks) {
        const Chunk& c = kv.second;
        if (c.slot < 0) continue;
        v3 ctr{(c.cx + 0.5f) * CHUNK_SIZE, (c.minH + c.maxH) * 0.5f, (c.cz + 0.5f) * CHUNK_SIZE};
        float hr = (c.maxH - c.minH) * 0.5f;
        float rad = std::sqrt(CHUNK_SIZE * CHUNK_SIZE * 0.5f + hr * hr);
        if (!FR.sphere(ctr, rad)) continue;
        slots.push_back(c.slot);
        float dx = ctr.x - eye.x, dz = ctr.z - eye.z;
        if (dx * dx + dz * dz > 480.0f * 480.0f) continue;
        for (auto& r : c.res) {
            if (!r.alive) continue;
            if (!FR.sphere(r.hitCenter(), r.hitRadius() * 2.5f + 2)) continue;
            drawResource(r);
        }
    }
    for (auto& kv : W.chunks)
        for (auto& r : kv.second.res) r.shake = std::max(0.0f, r.shake - 0.016f);
    for (auto& m : mobs)
        if (FR.sphere(m.center, 3)) drawMob(m);
    // particles
    for (auto& p : parts) {
        float a = clampf(p.life / p.max * 2, 0, 1);
        float s = p.size * (0.5f + 0.5f * a);
        addB(MESH_SPHERE, translate(p.p) * scale({s, s, s}), p.c, a, 0.5f, 0, p.emis);
    }
    for (auto& t : tracers) {
        float a = clampf(t.life / t.max, 0, 1);
        addB(MESH_CYL, segment(t.a, t.b, t.w), t.c, a, 0, 0, 2.5f);
        addB(MESH_CYL, segment(t.a, t.b, t.w * 3), t.c, a * 0.25f, 0, 0, 2.0f);
    }
    // water
    addB(MESH_QUAD, translate({eye.x, SEA_LEVEL, eye.z}) * scale({3000, 1, 3000}), {0.04f, 0.16f, 0.22f}, 0.85f, 0.95f, 0, 0, 1);
    if (!dead) drawViewmodel();

    // lighting
    float sunY = lightDir.y;
    (void)sunY;
    U.sun = V4(lightDir, 0);
    float elev = std::max(0.0f, (float)std::sin((tod - 0.25f) * 2 * PI));
    float sunset = clampf(1.0f - elev / 0.35f, 0, 1) * day;
    v3 sunC = lerp3(v3{1.25f, 1.12f, 0.95f}, v3{1.3f, 0.62f, 0.32f}, sunset) * day + v3{0.16f, 0.2f, 0.32f} * night;
    U.sunCol = V4(sunC, 1);
    v3 skyDay{0.09f, 0.24f, 0.6f}, skyNight{0.008f, 0.012f, 0.035f};
    v3 fogDay{0.66f, 0.72f, 0.8f}, fogSet{0.85f, 0.55f, 0.38f}, fogNight{0.035f, 0.045f, 0.075f};
    v3 sky = lerp3(lerp3(skyDay, v3{0.2f, 0.22f, 0.45f}, sunset * 0.6f), skyNight, night);
    v3 fog = lerp3(lerp3(fogDay, fogSet, sunset), fogNight, night);
    if (eye.y < SEA_LEVEL) { fog = {0.05f, 0.18f, 0.25f}; }
    U.skyTop = V4(sky, 1);
    U.fogCol = V4(fog, 1);
    U.params = {(float)gtime, eye.y < SEA_LEVEL ? 0.05f : 0.0012f, (float)R.width, (float)R.height};
    DL.hud.clear();
    drawHud(night);
    R.render(U, slots, DL);
}

int WINAPI WinMain(HINSTANCE hi, HINSTANCE, LPSTR cmdLine, int) {
    bool validate = strstr(cmdLine, "-validate") != nullptr;
    int smokeFrames = 0;
    if (const char* s = strstr(cmdLine, "-smoke")) { g_smoke = true; smokeFrames = atoi(s + 6); if (smokeFrames <= 0) smokeFrames = 300; }
    SetProcessDPIAware();
    WNDCLASSA wc{};
    wc.style = CS_OWNDC;
    wc.lpfnWndProc = wndProc;
    wc.hInstance = hi;
    wc.hCursor = LoadCursor(nullptr, IDC_ARROW);
    wc.hIcon = LoadIcon(nullptr, IDI_APPLICATION);
    wc.lpszClassName = "BryceGame";
    RegisterClassA(&wc);
    RECT r{0, 0, 1600, 900};
    AdjustWindowRect(&r, WS_OVERLAPPEDWINDOW, FALSE);
    int sw = GetSystemMetrics(SM_CXSCREEN), sh = GetSystemMetrics(SM_CYSCREEN);
    int ww = r.right - r.left, wh = r.bottom - r.top;
    g_hwnd = CreateWindowExA(0, "BryceGame", "Bryce", WS_OVERLAPPEDWINDOW | WS_VISIBLE, (sw - ww) / 2, (sh - wh) / 2, ww, wh, nullptr, nullptr, hi, nullptr);
    RAWINPUTDEVICE rid{0x01, 0x02, 0, g_hwnd};
    RegisterRawInputDevices(&rid, 1, sizeof(rid));

    R.init(g_hwnd, hi, validate);
    W.init();
    spawnPoint = {0, terrainHeight(0, 0), 0};
    P.pos = spawnPoint;
    W.update(R, P.pos, 0, 4000);
    bool audioOk = audio::init();
    logf("audio: %s\n", audioOk ? "ok" : "unavailable");
    bool musicOn = true;
    msg("Welcome to Bryce. Harvest, fight, survive.", {1, 0.9f, 0.6f});

    LARGE_INTEGER freq, last, now;
    QueryPerformanceFrequency(&freq);
    QueryPerformanceCounter(&last);
    int frame = 0;
    double fpsAcc = 0;
    int fpsN = 0;
    while (g_running) {
        MSG m;
        while (PeekMessageA(&m, nullptr, 0, 0, PM_REMOVE)) {
            TranslateMessage(&m);
            DispatchMessageA(&m);
        }
        QueryPerformanceCounter(&now);
        float dt = (float)((now.QuadPart - last.QuadPart) / (double)freq.QuadPart);
        last = now;
        fpsAcc += dt;
        fpsN++;
        if (fpsAcc > 0.5) { g_fps = (float)(fpsN / fpsAcc); fpsAcc = 0; fpsN = 0; }
        if (dt > 0.05f) dt = 0.05f;

        if (pressed(VK_ESCAPE)) setCapture(false);
        if (pressed(VK_F11)) toggleFullscreen();
        if (pressed(VK_F1)) showHelp = !showHelp;
        if (pressed('M')) { musicOn = !musicOn; audio::setVolumes(0.8f, musicOn ? 0.55f : 0.0f, 0.9f); msg(musicOn ? "Music on" : "Music off"); }

        bool active = g_captured || g_smoke;
        float sunPhase = (tod - 0.25f) * 2 * PI;
        v3 sunDir = norm({std::cos(sunPhase) * 0.8f, std::sin(sunPhase), -0.4f});
        float day = smoothstepf(-0.1f, 0.12f, sunDir.y), night = 1.0f - day;
        v3 lightDir = sunDir.y > -0.02f ? sunDir : norm(v3{-sunDir.x, -sunDir.y, -sunDir.z * 0.5f});
        if (active) {
            gtime += dt;
            tod += dt / DAY_LEN;
            if (tod >= 1) tod -= 1;
            helpT -= dt;
            updatePlayer(dt);
            updateMobs(dt, night);
            updateEffects(dt);
        }
        mdx = mdy = 0;
        wheel = 0;
        W.update(R, P.pos, gtime, 6);

        MusicState ms;
        ms.biome = biomeAt(P.pos.x, P.pos.z, P.pos.y);
        ms.hp = P.hp / P.maxHp;
        ms.danger = danger;
        ms.night = night;
        ms.underwater = eye.y < SEA_LEVEL ? 1.0f : 0.0f;
        ms.paused = active ? 0.0f : 1.0f;
        ms.altitude = clampf(P.pos.y / 160.0f, 0, 1);
        audio::setMusic(ms);

        DL.clear();
        FrameUBO U{};
        buildScene(night, day, lightDir, U);
        memcpy(keysPrev, keys, sizeof keys);
        frame++;
        if (g_smoke && frame >= smokeFrames) {
            logf("smoke test ok: %d frames, %.1f fps, %zu chunks, %zu mobs\n", frame, g_fps, W.chunks.size(), mobs.size());
            g_running = false;
        }
    }
    setCapture(false);
    audio::shutdown();
    R.shutdown();
    return 0;
}

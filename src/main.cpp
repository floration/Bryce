// Bryce: procedural FPS / base-builder. Raw Win32 + Vulkan.
#include "game.h"
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>
#include <algorithm>

void computeSky(FrameUBO& U, v3 sunDir, v3 moonDir, float night, float camY, double time);
extern int g_weatherForce;
extern float g_rain, g_storm, g_overcast;
int weatherCount();
static float g_flash = 0, g_thunderT = -1, g_nextBolt = 6;
extern const char* g_weatherName;

// ============================================================ globals
Renderer R;
World W;
DrawLists DL;
Player P;
Gear G;
int inv[IT_COUNT];
int slot = 0;
double gtime = 0;
float tod = 0.34f;
v3 spawnPoint, eye, camF{0, 0, -1}, camR{1, 0, 0}, camU{0, 1, 0};
m4 VP;
Frustum FR;
std::vector<Mob> mobs;
std::vector<Proj> projs;
std::vector<Particle> parts;
std::vector<Tracer> tracers;
std::vector<Msg> msgs;
Boss boss;
unsigned bossesBeaten = 0;
bool victory = false;
float victoryT = 100;
Rng rng(4242);
float dmgFlash = 0, danger = 0;
bool dead = false;
float recoil = 0, toolSwap = 0, swingT = 0;
float g_fps = 60, helpT = 16;
bool showHelp = false;

static const float DAY_LEN = 1440.0f;  // a full day is 24 minutes: 16 of daylight, 8 of night
// Sun angle for a time of day: daylight runs from tod 1/6 to 5/6 (4:00 to 20:00 on the clock), night the other third.
float sunPhaseOf(float t) {
    const float dayFrac = 2.0f / 3.0f, rise = 0.5f - dayFrac * 0.5f;
    float u = t - rise;
    u -= std::floor(u);
    return u < dayFrac ? u / dayFrac * PI : PI + (u - dayFrac) / (1.0f - dayFrac) * PI;
}
static float deathT = 0, fireCd = 0, harvestTick = 0, digCd = 0, g_stepSmooth = 0;
static bool g_openInventory = false, g_musicOn = true;
Settings S;
int pauseAction = 0;
bool pauseClick = false, menuMouseDown = false;
void skySetSteps(float s);

static std::string settingsPath() { return exeDir() + "settings.ini"; }
void saveSettings() {
    FILE* f = fopen(settingsPath().c_str(), "w");
    if (!f) return;
    fprintf(f, "fov=%g\nsens=%g\nmaster=%g\nmusic=%g\nsfx=%g\nviewDist=%d\ncloudQuality=%d\ninvertY=%d\nshadows=%d\nvsync=%d\nfullscreen=%d\nheadBob=%d\nshowFps=%d\n",
            S.fov, S.sens, S.master, S.music, S.sfx, S.viewDist, S.cloudQuality, S.invertY, S.shadows, S.vsync, S.fullscreen, S.headBob, S.showFps);
    fclose(f);
}
static void loadSettings() {
    FILE* f = fopen(settingsPath().c_str(), "r");
    if (!f) return;
    char line[128];
    while (fgets(line, sizeof line, f)) {
        char k[64];
        float v;
        if (sscanf(line, "%63[^=]=%f", k, &v) != 2) continue;
        std::string key = k;
        if (key == "fov") S.fov = v;
        else if (key == "sens") S.sens = v;
        else if (key == "master") S.master = v;
        else if (key == "music") S.music = v;
        else if (key == "sfx") S.sfx = v;
        else if (key == "viewDist") S.viewDist = (int)v;
        else if (key == "cloudQuality") S.cloudQuality = (int)v;
        else if (key == "invertY") S.invertY = v != 0;
        else if (key == "shadows") S.shadows = v != 0;
        else if (key == "vsync") S.vsync = v != 0;
        else if (key == "fullscreen") S.fullscreen = v != 0;
        else if (key == "headBob") S.headBob = v != 0;
        else if (key == "showFps") S.showFps = v != 0;
    }
    fclose(f);
}

int64_t openChestKey = -1;
bool menuRClick = false;

// ============================================================ platform
static HWND g_hwnd;
bool g_running = true, g_captured = false, g_smoke = false;
float g_cloudCover = 0.45f;  // sky cloud cover 0.12..0.85 (drives solar output too)
float g_crouch = 0;  // 0 standing .. 1 crouched (smoothed)
bool g_pickReq = false;  // middle click this frame
Bobber g_bobber;
static int g_bitesSeen = 0;  // for the -fish test
// The bobber flies, lands, floats on water and waits for a bite (5-15 s, sooner in rain). A bite dips it for
// about a second: reel in then to land the catch. It snaps back if you switch away from the rod or walk off.
static void updateBobber(float dt) {
    Bobber& b = g_bobber;
    if (!b.active) return;
    extern float g_rain;
    if (curTool() != T_ROD || len(b.p - P.pos) > 40.0f || dead) { b.active = false; return; }
    int x = vfloor(b.p.x), y = vfloor(b.p.y), z = vfloor(b.p.z);
    int L = liquidAt(x, y, z);
    if (!b.inWater) {
        b.v.y -= GRAVITY * 0.6f * dt;
        b.p += b.v * dt;
        if (L > 0) {  // splash down
            b.inWater = true;
            b.v = {0, 0, 0};
            b.biteT = rng.range(5.0f, 15.0f) * (1.0f - 0.4f * g_rain);
            playAt(SFX_SPLASH, b.p, 0.35f, 1.6f);
        } else if (solidAt(x, y, z)) { b.v = {0, 0, 0}; b.p.y = (y + 1) * VOX; }  // resting on the ground: nothing will bite
        return;
    }
    float surf = y * VOX + VOX * 0.875f * (L == 8 ? 1.0f : L / 8.0f);
    if (L <= 0) surf = b.p.y;
    float bob = std::sin((float)gtime * 3.0f) * 0.04f;
    if (b.bitingT > 0) {
        b.bitingT -= dt;
        b.p.y = surf - 0.25f;  // pulled under
        if (b.bitingT <= 0) b.biteT = rng.range(5.0f, 15.0f);  // got away
    } else {
        b.p.y = surf + bob;
        b.biteT -= dt;
        if (b.biteT <= 0) {
            b.bitingT = 1.0f;
            g_bitesSeen++;
            playAt(SFX_SPLASH, b.p, 0.6f, 2.0f);
            burst(b.p, {0.8f, 0.9f, 1.0f}, 10, 2, 0.05f, 0.5f, true, 0.2f);
        }
    }
}
int g_menuWheel = 0;     // mouse wheel turned while a menu is open (draw.cpp consumes it)
// Frame spike profiler: section times (ms) of the current frame, logged when a frame runs long.
static double g_prof[8];
static LARGE_INTEGER g_profT, g_profF;
static void profMark(int i) { LARGE_INTEGER t; QueryPerformanceCounter(&t); g_prof[i] += (t.QuadPart - g_profT.QuadPart) * 1000.0 / g_profF.QuadPart; g_profT = t; }
static bool g_shotMode = false;
static float g_shotPitch = 0, g_shotYaw = 0;
static bool keys[256], keysPrev[256];
bool mouseL = false;
static bool mouseR = false, mouseLPrev = false, mouseRPrev = false;
static int g_prevHeld = -1;
static bool g_testWater = false;
static float g_camSky = 1.0f;
static Piece g_testMiner{0, -9999, 0, 0, 0, 0}, g_testQuarry{0, -9999, 0, 0, 0, 0};
static Piece g_farm[4] = {{0, -9999, 0, 0, 0, 0}};
float g_sleepFade = 0;  // black fade after sleeping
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

void applySettings() {
    S.fov = clampf(S.fov, 60, 140);
    S.viewDist = std::max(6, std::min(16, S.viewDist));
    S.cloudQuality = std::max(0, std::min(3, S.cloudQuality));
    audio::setVolumes(S.master, g_musicOn ? 0.174f * S.music : 0.0f, 0.9f * S.sfx);
    VIEW_CHUNKS = S.viewDist;
    static const float steps[4] = {14, 22, 32, 48};
    skySetSteps(steps[S.cloudQuality]);
    if (R.vsync != S.vsync) { R.vsync = S.vsync; R.requestResize(); }
    if (g_hwnd && S.fullscreen != g_fullscreen) toggleFullscreen();
}

static LRESULT CALLBACK wndProc(HWND hw, UINT msgId, WPARAM wp, LPARAM lp) {
    switch (msgId) {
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
        if (msgId == WM_SYSKEYDOWN && wp == VK_F4) break;
        return 0;
    case WM_KEYUP:
    case WM_SYSKEYUP:
        if (wp < 256) keys[wp] = false;
        return 0;
    case WM_MOUSEMOVE:
        mouseX = (float)(short)LOWORD(lp);
        mouseY = (float)(short)HIWORD(lp);
        return 0;
    case WM_LBUTTONDOWN:
        if (menuOpen) { menuClick = true; menuMouseDown = true; }
        else if (!g_captured) pauseClick = true;  // the pause screen decides (button or resume)
        else mouseL = true;
        return 0;
    case WM_LBUTTONUP: mouseL = false; menuMouseDown = false; return 0;
    case WM_RBUTTONDOWN:
        if (menuOpen) menuRClick = true;
        else if (g_captured) mouseR = true;
        return 0;
    case WM_RBUTTONUP: mouseR = false; return 0;
    case WM_MBUTTONDOWN:
        if (g_captured && !menuOpen) g_pickReq = true;
        return 0;
    case WM_MOUSEWHEEL:
        if (menuOpen) g_menuWheel += GET_WHEEL_DELTA_WPARAM(wp) / WHEEL_DELTA;  // menus scroll; the hotbar stays put
        else wheel += GET_WHEEL_DELTA_WPARAM(wp) / WHEEL_DELTA;
        return 0;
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
    return DefWindowProcA(hw, msgId, wp, lp);
}

// ============================================================ helpers
void msg(const std::string& s, v3 c) {
    msgs.push_back({s, c, 4.5f});
    if (msgs.size() > 8) msgs.erase(msgs.begin());
}

void playAt(Sfx s, v3 p, float vol, float pitch) {
    v3 d = p - eye;
    float dist = len(d);
    if (dist > 120) return;
    float att = 1.0f / (1.0f + dist * 0.06f);
    float pan = dist > 0.01f ? clampf(dot(d * (1.0f / dist), camR) * 0.85f, -1, 1) : 0;
    audio::play(s, vol * att, pitch, pan);
}

void addItem(Item it, int n, bool quiet) {
    if (n <= 0) return;
    int left = packAdd(it, n);
    if (left > 0) {  // backpack full: the rest falls on the ground
        dropItem(P.pos, it, left);
        static double lastFull = -10;
        if (gtime - lastFull > 3) { msg("Backpack full! Items dropped.", {1, 0.5f, 0.4f}); lastFull = gtime; }
    }
    n -= left;
    if (n <= 0) return;
    char b[64];
    snprintf(b, sizeof b, "+%d %s", n, ITEM_NAMES[it]);
    msg(b, ITEM_COLORS[it]);
    if (!quiet) audio::play(SFX_PICKUP, 0.7f, it >= IT_CRYSTAL && it <= IT_RUBY ? 1.25f : 1.0f);
}

void burst(v3 p, v3 c, int n, float speed, float size, float life, bool grav, float emis) {
    for (int i = 0; i < n; i++) {
        v3 d = norm({rng.range(-1, 1), rng.range(-0.2f, 1), rng.range(-1, 1)});
        parts.push_back({p, d * speed * rng.range(0.4f, 1.0f), c, life * rng.range(0.6f, 1.0f), life, size * rng.range(0.6f, 1.2f), grav, emis});
    }
}

float raySphere(v3 o, v3 d, v3 c, float r) {
    v3 oc = o - c;
    float b = dot(oc, d), cc = dot(oc, oc) - r * r, h = b * b - cc;
    if (h < 0) return -1;
    h = std::sqrt(h);
    float t = -b - h;
    if (t < 0) t = -b + h;
    return t < 0 ? -1 : t;
}

void hurtPlayer(float dmg, v3 dir) {
    if (dead) return;
    P.hp -= dmg;
    P.vel += dir * 8.0f + v3{0, 4.0f, 0};
    P.onGround = false;
    dmgFlash = 0.55f;
    shakeAmt = std::max(shakeAmt, clampf(dmg / 40.0f, 0.15f, 0.7f));
    P.lastHurt = gtime;
    audio::play(SFX_HURT, 0.9f, rng.range(0.9f, 1.1f));
    if (P.hp <= 0) {
        P.hp = 0;
        dead = true;
        deathT = 4.0f;
        msg("You were knocked out!", {1, 0.4f, 0.3f});
        potteryDeathPile();  // everything carried and worn stays together in a pile where you fell
    }
}

static m4 viewBasis() { return basis(camR, camU, -camF, eye); }
static v3 muzzleWorld() {
    float bobX = std::sin(P.bob) * 0.012f, bobY = std::fabs(std::cos(P.bob)) * 0.014f;
    v3 o = v3{0.30f + bobX, -0.27f + bobY, -0.55f} + v3{0, 0.02f, -0.48f};
    v4 w = mulv(viewBasis(), V4(o, 1));
    return {w.x, w.y, w.z};
}

// ============================================================ combat & tools
static const float BOSS_HIT_R[ARENA_COUNT] = {3.2f, 4.0f, 3.8f};

// Is the mob under the crosshair? Its centre must lie within (radius + a little) of the view ray.
static bool aimedAt(v3 centre, float r) {
    v3 d = centre - eye;
    float along = dot(d, camF);
    if (along < -r) return false;
    v3 perp = d - camF * along;
    return len(perp) < r + 0.7f || len(d) < r + 0.5f;
}
static bool mobInReach(const ToolDef& w) {
    (void)w;
    for (auto& m : mobs) {
        if (!m.alive) continue;
        v3 d = m.center - eye;
        float dist = len(d), r = MOB_DEFS[m.type].radius;
        if (dist - r < REACH && aimedAt(m.center, r)) return true;
    }
    if (boss.active) {
        v3 flat{boss.pos.x - eye.x, 0, boss.pos.z - eye.z};
        if (len(flat) - BOSS_HIT_R[boss.kind] < REACH + 1.0f || len(boss.center - eye) - BOSS_HIT_R[boss.kind] < REACH) return true;
    }
    return false;
}

static void meleeAttack() {
    const ToolDef& w = TOOLS[curTool()];
    swingT = 1.0f;
    fireCd = w.cd;
    audio::play(SFX_JUMP, 0.5f, 1.6f);
    bool hitAny = false;
    int hits = 0;
    for (auto& m : mobs) {
        if (!m.alive || hits >= 3) continue;
        v3 d = m.center - eye;
        float dist = len(d), r = MOB_DEFS[m.type].radius;
        if (dist - r > REACH) continue;
        if (losBlocked(eye, m.center)) continue;  // no hitting through walls
        if (!aimedAt(m.center, r)) continue;
        damageMob(m, w.dmg, camF);
        burst(m.center - norm(d) * r, MOB_DEFS[m.type].color, 8, 5, 0.1f, 0.4f);
        hitAny = true;
        hits++;
    }
    if (boss.active) {
        v3 d = boss.center - eye;
        float dist = len(d);
        v3 flat{boss.pos.x - eye.x, 0, boss.pos.z - eye.z};
        float fd = len(flat);
        if ((fd - BOSS_HIT_R[boss.kind] < REACH && dot(norm(flat), v3{camF.x, 0, camF.z}) > 0.4f && boss.kind != ARENA_TYRANT) || dist - BOSS_HIT_R[boss.kind] < REACH) {
            damageBoss(w.dmg, camF);
            burst(eye + camF * w.range, {1, 0.9f, 0.7f}, 8, 5, 0.1f, 0.4f);
            hitAny = true;
        }
    }
    if (hitAny) audio::play(SFX_MOB_HIT, 0.4f, 0.7f);
}

static void breakResource(Resource& target, int toolId) {
    const ResDef& def = RES_DEFS[target.type];
    target.alive = false;
    W.depleted[target.id] = gtime + (def.item == IT_BERRY ? 120.0 : 360.0);
    burst(target.hitCenter(), ITEM_COLORS[def.item], 30, 7, 0.16f, 1.1f, true, 0.3f);
    playAt(SFX_BREAK, target.hitCenter(), 1.0f, def.item == IT_WOOD ? 0.8f : 1.1f);
    int n = rng.irange(def.minYield, def.maxYield);
    if (TOOLS[toolId].kind == TK_STICK && def.item != IT_BERRY) n = std::max(1, n / 2);  // the stick is a poor tool
    addItem(def.item, n);
    if (target.type >= RES_COPPER && target.type <= RES_GOLD) addItem(IT_STONE, 1, true);
}

// Harvest speed of a tool against a resource (0 when its tier is too low).
static float harvestRate(int toolId, const ResDef& def) {
    const ToolDef& t = TOOLS[toolId];
    if (t.tier < def.tier) return 0;
    if (def.tier > 0 && !def.tree && t.kind != TK_PICK && t.kind != TK_DRILL) return 0;  // ore veins need a pick or drill
    float p = t.power;
    if (t.kind == TK_AXE && def.tree) p *= 1.6f;
    if ((t.kind == TK_PICK || t.kind == TK_DRILL) && def.tree) p *= 0.7f;
    return 22.0f * p / def.hardness;
}

static void fireRanged() {
    int tid = curTool();
    const ToolDef& w = TOOLS[tid];
    v3 o = eye, d = camF;
    float maxT = 220;
    float tt = raycastTerrain(o, d, maxT);
    if (tt > 0) maxT = tt;
    float tb;
    v3 nb;
    if (rayBoxes(o, d, maxT, tb, nb, nullptr)) maxT = tb;
    Resource* resHit = nullptr;
    W.forNearbyRes(o, 80, [&](Resource& r) {
        float t = raySphere(o, d, r.hitCenter(), r.hitRadius() * 0.7f);
        if (t > 0 && t < maxT && t < REACH) { maxT = t; resHit = &r; }  // ranged tools only harvest within normal reach
    });
    struct Hit { float t; Mob* m; };
    std::vector<Hit> hits;
    for (auto& m : mobs) {
        if (!m.alive) continue;
        float t = raySphere(o, d, m.center, MOB_DEFS[m.type].radius * 1.1f);
        if (t > 0 && t < maxT) hits.push_back({t, &m});
    }
    float bossT = -1;
    if (boss.active) {
        bossT = raySphere(o, d, boss.center, BOSS_HIT_R[boss.kind] * 1.3f);
        if (bossT < 0 && boss.kind != ARENA_TYRANT) bossT = raySphere(o, d, boss.pos + v3{0, 2, 0}, BOSS_HIT_R[boss.kind]);
        if (bossT > maxT) bossT = -1;
    }
    std::sort(hits.begin(), hits.end(), [](const Hit& a, const Hit& b) { return a.t < b.t; });
    float end = maxT;
    bool hitTarget = false;
    if (!w.pierce) {
        if (!hits.empty() && (bossT < 0 || hits[0].t < bossT)) {
            end = hits[0].t;
            damageMob(*hits[0].m, w.dmg, d);
            burst(o + d * end, MOB_DEFS[hits[0].m->type].color, 8, 5, 0.1f, 0.4f);
            hitTarget = true;
        } else if (bossT > 0) {
            end = bossT;
            damageBoss(w.dmg, d);
            burst(o + d * end, {1, 0.9f, 0.7f}, 10, 6, 0.12f, 0.4f, true, 1.5f);
            hitTarget = true;
        } else burst(o + d * end, w.color, 6, 4, 0.07f, 0.35f, true, 1.5f);
    } else {
        for (auto& h : hits) { damageMob(*h.m, w.dmg, d); burst(o + d * h.t, MOB_DEFS[h.m->type].color, 6, 5, 0.1f, 0.4f); }
        if (bossT > 0) damageBoss(w.dmg, d);
        burst(o + d * end, w.color, 8, 5, 0.08f, 0.4f, true, 1.5f);
    }
    // Shots chip away at resources too (slowly).
    if (resHit && !hitTarget) {
        float rate = harvestRate(tid, RES_DEFS[resHit->type]);
        resHit->hp -= rate * w.cd * 0.8f;
        resHit->shake = 0.2f;
        if (resHit->hp <= 0) breakResource(*resHit, tid);
    }
    tracers.push_back({muzzleWorld(), o + d * end, w.color, 0.09f, 0.09f, w.pierce ? 0.045f : 0.025f});
    audio::play(SFX_SHOOT, 0.55f, w.pierce ? 0.7f : rng.range(0.95f, 1.05f));
    recoil = 1.0f;
    fireCd = w.cd;
}

// Returns true when a resource is targeted (so the swing harvests instead of attacking).
static bool harvest(float dt) {
    v3 o = eye, d = camF;
    Resource* target = nullptr;
    float best = REACH;
    W.forNearbyRes(o, 10, [&](Resource& r) {
        float t = raySphere(o, d, r.hitCenter(), r.hitRadius());
        if (t > 0 && t < best) { best = t; target = &r; }
    });
    float tt = raycastTerrain(o, d, best);
    if (tt > 0 && tt < best) target = nullptr;
    if (!target) return false;
    int tid = curTool();
    const ToolDef& tool = TOOLS[tid];
    const ResDef& def = RES_DEFS[target->type];
    hudRes = target;
    hudResFrac = 1.0f - std::max(0.0f, target->hp) / def.hp;
    if (swingT <= 0.05f) swingT = 1.0f;
    float rate = harvestRate(tid, def);
    if (rate <= 0) {
        static const char* need[5] = {"", "Needs a stone pickaxe", "Needs a copper pickaxe", "Needs an iron drill", "Needs a crystal drill"};
        hudHint = need[def.tier];
        harvestTick -= dt;
        if (harvestTick <= 0) { harvestTick = 0.5f; audio::play(SFX_HARVEST_STONE, 0.4f, 1.6f); }
        return true;
    }
    v3 end = o + d * best;
    if (tool.kind == TK_DRILL) {
        float pulse = 0.5f + 0.5f * std::sin((float)gtime * 40);
        tracers.push_back({muzzleWorld(), end, tid == T_CRYSTAL_DRILL ? v3{0.5f, 0.9f, 1.0f} : v3{1.0f, 0.6f + 0.2f * pulse, 0.2f}, dt * 1.5f, dt * 1.5f, 0.02f + 0.015f * pulse});
    }
    target->hp -= dt * rate;
    target->shake = 0.2f;
    if (rng.f() < dt * 30) parts.push_back({end, v3{rng.range(-2, 2), rng.range(1, 4), rng.range(-2, 2)}, ITEM_COLORS[def.item], 0.5f, 0.5f, 0.06f, true, 0.4f});
    harvestTick -= dt;
    if (harvestTick <= 0) {
        harvestTick = tool.kind == TK_DRILL ? 0.18f : 0.35f;
        Sfx s = def.item == IT_WOOD || def.item == IT_BERRY ? SFX_HARVEST_WOOD : def.item == IT_STONE ? SFX_HARVEST_STONE : def.item >= IT_CRYSTAL && def.item <= IT_RUBY ? SFX_HARVEST_GEM : SFX_HARVEST_ORE;
        audio::play(s, 0.6f, rng.range(0.92f, 1.08f));
    }
    if (target->hp <= 0) {
        breakResource(*target, tid);
        hudRes = nullptr;
    }
    return true;
}

static bool openChest() {
    bool opened = false;
    W.forNearbyRuins(P.pos, 20, [&](Ruin& r) {
        if (opened || W.openedChests.count(r.id)) return;
        v3 c = ruinChest(r);
        if (len(c - P.pos) > 5.0f) return;
        opened = true;
        W.openedChests.insert(r.id);
        burst(c + v3{0, 0.8f, 0}, {1, 0.85f, 0.4f}, 40, 8, 0.15f, 1.2f, true, 1.5f);
        audio::play(SFX_PICKUP, 1.0f, 0.75f);
        Rng lr(r.id);
        if (r.tier == 0) {
            addItem(IT_COPPER, lr.irange(4, 8));
            addItem(IT_GEL, lr.irange(2, 5));
            addItem(IT_BERRY, lr.irange(2, 4));
        } else if (r.tier == 1) {
            addItem(IT_IRON, lr.irange(4, 8));
            addItem(IT_GOLD, lr.irange(2, 4));
            addItem(IT_GEL, lr.irange(3, 6));
        } else {
            addItem(IT_CRYSTAL, lr.irange(3, 6));
            addItem(IT_RUBY, lr.irange(1, 3));
            addItem(IT_GOLD, lr.irange(3, 5));
        }
        if (lr.f() < 0.35f + 0.15f * r.tier) {
            G.vitality++;
            P.hp = std::min(P.maxHp(), P.hp + 10);
            msg("Vitality Shard! +10 max HP", {1, 0.4f, 0.6f});
        }
    });
    return opened;
}

// ============================================================ player
static void collideBoxes(v3& np, float& vy, bool& onGround) {
    std::vector<Box> boxes;
    gatherBoxes(np, 3, boxes);
    const float rad = PLAYER_R, hgt = PLAYER_H;
    for (int iter = 0; iter < 2; iter++)
        for (auto& b : boxes) {
            if (np.x + rad <= b.mn.x || np.x - rad >= b.mx.x || np.z + rad <= b.mn.z || np.z - rad >= b.mx.z) continue;
            if (np.y + hgt <= b.mn.y || np.y >= b.mx.y) {
                if (std::fabs(np.y - b.mx.y) < 0.06f && vy <= 0.01f) onGround = true;
                continue;
            }
            float up = b.mx.y - np.y;
            if (up <= STEP_H + 0.01f && vy <= 0.5f) {  // step up (slabs, stairs)
                np.y = b.mx.y;
                if (vy < 0) vy = 0;
                onGround = true;
                continue;
            }
            if (vy > 0 && np.y + hgt - b.mn.y < 0.35f) {  // bonk head
                np.y = b.mn.y - hgt;
                vy = 0;
                continue;
            }
            float px1 = b.mx.x - (np.x - rad), px2 = (np.x + rad) - b.mn.x;
            float pz1 = b.mx.z - (np.z - rad), pz2 = (np.z + rad) - b.mn.z;
            float m = std::min(std::min(px1, px2), std::min(pz1, pz2));
            if (m == px1) np.x += px1;
            else if (m == px2) np.x -= px2;
            else if (m == pz1) np.z += pz1;
            else np.z -= pz2;
        }
}

static void updatePlayer(float dt) {
    if (g_captured && !menuOpen) {
        const float sens = 0.0011f * S.sens;
        P.yaw += mdx * sens;
        P.pitch -= mdy * sens * (S.invertY ? -1.0f : 1.0f);
        P.pitch = clampf(P.pitch, -1.55f, 1.55f);
    }
    if (g_smoke) P.pitch = 0.08f;
    if (g_shotMode) { P.pitch = g_shotPitch; P.yaw = g_shotYaw; P.vel = {0, 0, 0}; return; }
    if (dead) {
        deathT -= dt;
        P.vel = {0, 0, 0};
        if (deathT <= 0) {
            dead = false;
            P.hp = P.maxHp();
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
    static bool wasInWater = false;
    wasInWater = P.inWater;
    P.inWater = liquidAt(vfloor(P.pos.x), vfloor(P.pos.y + PLAYER_MID), vfloor(P.pos.z)) > 0;  // any water, the sea is no different
    // Getting out: anything wet (feet in water, or just left it) counts as swimming for climbing a bank.
    static float sinceWet = 99.0f;
    bool feetWet = liquidAt(vfloor(P.pos.x), vfloor(P.pos.y + 0.3f), vfloor(P.pos.z)) > 0;
    sinceWet = (P.inWater || feetWet) ? 0.0f : sinceWet + dt;
    bool swimming = sinceWet < 0.4f;
    // C crouches (slow, won't walk off ledges, always places instead of using things); Shift sprints.
    bool crouch = keys['C'] != 0 && !P.inWater;
    g_crouch += ((crouch ? 1.0f : 0.0f) - g_crouch) * (1.0f - std::exp(-dt * 14.0f));
    bool sprint = keys[VK_SHIFT] != 0 && !crouch;
    bool inLava = lavaAt(vfloor(P.pos.x), vfloor(P.pos.y + 0.3f), vfloor(P.pos.z)) > 0;  // thick and slow
    float speed = (crouch ? 3.6f : sprint ? 15.0f : 9.0f) * (P.inWater ? 0.55f : 1.0f) * (inLava ? 0.35f : 1.0f) * (G.sprintBoots && !crouch ? 1.25f : 1.0f);
    // Slopes: walking uphill gets slower with steepness; above 60 degrees you can't climb.
    v3 n = terrainNormal(P.pos.x, P.pos.z);
    v3 downhill = norm(v3{n.x, 0, n.z});
    float slopeDeg = std::acos(clampf(n.y, -1, 1)) * 180.0f / PI;
    bool onTerrain = false;  // block terrain: ledges are handled by stepping, not slopes
    if (P.onGround && onTerrain && len(wish) > 0 && slopeDeg > 3) {
        float uphill = -dot(wish, downhill);  // >0 when walking uphill
        if (uphill > 0) {
            if (slopeDeg >= 60) {
                v3 side = wish + downhill * uphill;  // keep only the sideways part
                wish = len(side) > 0.01f ? norm(side) * len(side) : v3{0, 0, 0};
            } else speed *= lerpf(1.0f, 0.3f, clampf(slopeDeg / 60.0f, 0, 1) * uphill);
        }
    }
    float accel = P.onGround ? 60.0f : (P.inWater ? 20.0f : 42.0f);  // strong air control, Minecraft-style
    v3 hv{P.vel.x, 0, P.vel.z};
    v3 diff = wish * speed - hv;
    float dl = len(diff), maxd = accel * dt;
    if (dl > maxd) diff = diff * (maxd / dl);
    if (!P.onGround && len(wish) == 0) diff = diff * 0.1f;
    P.vel.x += diff.x;
    P.vel.z += diff.z;
    if (inLava && !P.inWater) {  // wading through lava: sinks slowly, Space struggles upward
        P.vel.y -= 5.0f * dt;
        P.vel.y *= std::exp(-dt * 4.0f);
        if (keys[VK_SPACE]) P.vel.y += 12.0f * dt;
    } else if (P.inWater) {
        P.vel.y -= 6.0f * dt;
        P.vel.y *= std::exp(-dt * 2.5f);
        if (keys[VK_SPACE]) P.vel.y += 16.0f * dt;
        if (keys['C']) P.vel.y -= 16.0f * dt;  // dive
        else if (liquidAt(vfloor(P.pos.x), vfloor(P.pos.y + PLAYER_H * 0.85f), vfloor(P.pos.z)) > 0) P.vel.y += 9.0f * dt;  // otherwise you drift back up
    } else {
        P.vel.y -= GRAVITY * dt;
    }
    // Ladders: touching one lets you climb (W or Space), hold Shift to stay put, otherwise slide down slowly.
    bool onLadder = false;
    for (auto& pc : pieces) {
        if (PIECES[pc.def].shape != SH_LADDER) continue;
        std::vector<Box> lb;
        pieceBoxes(pc, lb);
        for (auto& b : lb)
            if (P.pos.x + PLAYER_R + 0.25f > b.mn.x && P.pos.x - PLAYER_R - 0.25f < b.mx.x && P.pos.z + PLAYER_R + 0.25f > b.mn.z &&
                P.pos.z - PLAYER_R - 0.25f < b.mx.z && P.pos.y < b.mx.y && P.pos.y + PLAYER_H > b.mn.y)
                onLadder = true;
    }
    if (onLadder) {
        if (keys['W'] || keys[VK_SPACE]) P.vel.y = 5.0f;
        else if (keys['C']) P.vel.y = 0;  // crouch holds you on a ladder
        else P.vel.y = std::max(P.vel.y, -3.0f);
    }
    if (P.onGround && onTerrain && slopeDeg > 60) P.vel += downhill * (20.0f * dt);  // too steep to stand: slide
    if (P.onGround) P.jumpsLeft = G.jumpBoots ? 1 : 0;
    if ((keys[VK_SPACE] || pressed(VK_SPACE)) && !P.inWater) {  // holding Space keeps jumping as you land
        if (P.onGround && !(onTerrain && slopeDeg > 60)) {
            P.vel.y = JUMP_V;
            P.onGround = false;
            audio::play(SFX_JUMP, 0.5f);
        } else if (P.jumpsLeft > 0 && pressed(VK_SPACE)) {  // the air jump needs a fresh press
            P.jumpsLeft--;
            P.vel.y = JUMP_V * 1.03f;
            burst(P.pos, {0.8f, 0.9f, 1.0f}, 10, 3, 0.08f, 0.4f, false, 1.0f);
            audio::play(SFX_JUMP, 0.6f, 1.4f);
        }
    }
    P.dashCd -= dt;
    if (G.dashBoots && pressed('Q') && P.dashCd <= 0) {
        v3 dd = len(wish) > 0 ? wish : fwd;
        P.vel.x = dd.x * 26;
        P.vel.z = dd.z * 26;
        P.vel.y = std::max(P.vel.y, 2.0f);
        P.dashCd = 1.2f;
        burst(P.pos + v3{0, 1, 0}, {0.6f, 0.9f, 1.0f}, 14, 4, 0.08f, 0.4f, false, 1.5f);
        audio::play(SFX_SHOOT, 0.4f, 0.5f);
    }
    // ---- block collision: move one axis at a time, step up a single block when walking into a ledge ----
    auto bodyHits = [&](v3 p) {
        int x0 = vfloor(p.x - PLAYER_R), x1 = vfloor(p.x + PLAYER_R), z0 = vfloor(p.z - PLAYER_R), z1 = vfloor(p.z + PLAYER_R);
        int y0 = vfloor(p.y + 0.02f), y1 = vfloor(p.y + PLAYER_H - 0.02f);
        for (int y = y0; y <= y1; y++)
            for (int z = z0; z <= z1; z++)
                for (int x = x0; x <= x1; x++)
                    if (solidAt(x, y, z)) return true;
        return false;
    };
    // Something solid just below the feet anywhere under the body's footprint (the ledge check for crouching).
    auto standsOn = [&](v3 p) {
        int x0 = vfloor(p.x - PLAYER_R + 0.05f), x1 = vfloor(p.x + PLAYER_R - 0.05f), z0 = vfloor(p.z - PLAYER_R + 0.05f), z1 = vfloor(p.z + PLAYER_R - 0.05f);
        int y = vfloor(p.y - 0.3f);
        for (int z = z0; z <= z1; z++)
            for (int x = x0; x <= x1; x++)
                if (solidAt(x, y, z)) return true;
        return false;
    };
    v3 np = P.pos;
    bool wasGround = P.onGround;
    float fallSpeed = P.vel.y;
    for (int axis = 0; axis < 2; axis++) {
        v3 tryP = np;
        if (axis == 0) tryP.x += P.vel.x * dt; else tryP.z += P.vel.z * dt;
        if (!bodyHits(tryP)) {
            // crouching on the ground: refuse a step that would leave nothing under your feet
            if (crouch && wasGround && !onLadder && standsOn(np) && !standsOn(tryP)) { if (axis == 0) P.vel.x = 0; else P.vel.z = 0; continue; }
            np = tryP;
            continue;
        }
        v3 up = tryP;
        up.y = (vfloor(np.y + 0.02f) + 1) * VOX;
        if ((wasGround || swimming) && up.y - np.y <= STEP_H + 0.05f && !bodyHits(up)) {
            g_stepSmooth += up.y - np.y;
            np = up;
            continue;
        }
        if (axis == 0) P.vel.x = 0; else P.vel.z = 0;
        // Swimming against a bank: climb up and out (like jumping out of water in Minecraft).
        if (swimming && (keys[VK_SPACE] || keys['W'])) P.vel.y = std::max(P.vel.y, 10.0f);  // enough (with the step-up) to clear a bank at the stronger gravity
    }
    W.forNearbyRes(np, 6, [&](Resource& r) {
        if (r.type == RES_BERRY) return;
        float rad = RES_DEFS[r.type].tree ? (r.type == RES_REDWOOD ? VOX * 1.0f : VOX * 0.45f) + PLAYER_R : 0.95f * r.scale + PLAYER_R;
        float dx = np.x - r.pos.x, dz = np.z - r.pos.z, d2 = dx * dx + dz * dz;
        if (d2 < rad * rad && np.y < r.pos.y + (RES_DEFS[r.type].tree ? 6.0f : 1.4f) * r.scale) {
            float d = std::sqrt(d2) + 1e-4f;
            v3 pushed{r.pos.x + dx / d * rad, np.y, r.pos.z + dz / d * rad};
            if (!bodyHits(pushed)) np = pushed;
        }
    });
    {
        v3 vy = np;
        vy.y += P.vel.y * dt;
        P.onGround = false;
        if (bodyHits(vy)) {
            if (P.vel.y <= 0) { vy.y = (vfloor(vy.y + 0.02f) + 1) * VOX; P.onGround = true; }
            else vy.y = vfloor(vy.y + PLAYER_H) * VOX - PLAYER_H - 0.01f;
            if (bodyHits(vy)) vy = np;  // fallback: stay put
            P.vel.y = 0;
        } else {
            v3 probe = vy;
            probe.y -= 0.06f;
            if (P.vel.y <= 0 && bodyHits(probe)) {
                // Resting on a block: pin to its top so gravity can't sink us a hair each frame and snap back (the idle jitter).
                P.onGround = true;
                float ground = (vfloor(probe.y + 0.02f) + 1) * VOX;
                if (vy.y <= ground + 0.001f && !bodyHits(v3{vy.x, ground, vy.z})) vy.y = ground;
                P.vel.y = 0;
            }
        }
        np = vy;
    }
    collideBoxes(np, P.vel.y, P.onGround);
    if (onLadder) fallSpeed = 0;  // no fall damage while climbing
    // Landing speeds scale with sqrt(gravity / 24) so fall damage starts at the same height as before (about 7.5 blocks).
    const float gk = std::sqrt(GRAVITY / 24.0f);
    if (P.onGround && !wasGround && fallSpeed < -9.0f * gk) {
        audio::play(SFX_LAND, clampf(-fallSpeed / (20.0f * gk), 0.3f, 1.0f));
        if (fallSpeed < -27 * gk) hurtPlayer((-fallSpeed / gk - 27) * 2.0f, {0, 0, 0});
    }
    if (P.inWater) P.onGround = false;
    if (P.inWater && !wasInWater && fallSpeed < -2.0f) audio::play(SFX_SPLASH, 0.8f);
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
    {
        bool regen = hasTrinket(TR_REGEN);
        if (gtime - P.lastHurt > (regen ? 2.5 : 6.0) && P.hp < P.maxHp()) P.hp = std::min(P.maxHp(), P.hp + (regen ? 9.0f : 3.0f) * dt);
    }
    auto eatFood = [&](int fromSlot) {
        if (P.hp >= P.maxHp()) return false;
        Slot& sl = pack[fromSlot];
        int hp = sl.item >= 0 ? foodValue(sl.item) : 0;
        if (hp <= 0) return false;
        int item = sl.item;
        if (--sl.count <= 0) sl = Slot{};
        syncInv();
        P.hp = std::min(P.maxHp(), P.hp + hp);
        audio::play(SFX_PICKUP, 0.6f, 0.7f);
        char b[64];
        snprintf(b, sizeof b, "Ate %s (+%d HP)", itemName(item), hp);
        msg(b, itemColor(item));
        return true;
    };
    if (pressed('H'))  // quick-eat the best food in the hotbar
        for (int pass = 0; pass < 2; pass++) {
            int best = -1;
            for (int i = 0; i < HOTBAR; i++) if (pack[i].item >= 0 && foodValue(pack[i].item) > 0 && (best < 0 || foodValue(pack[i].item) > foodValue(pack[best].item))) best = i;
            if (best >= 0) eatFood(best);
            break;
        }

    // Hotbar: keys 1-9 and 0, mouse wheel. Only what is in the hotbar can be used.
    int prev = slot;
    for (int k = 0; k < HOTBAR; k++)
        if (pressed(k == 9 ? '0' : '1' + k)) slot = k;
    if (wheel != 0) slot = ((slot + (wheel > 0 ? -1 : 1)) % HOTBAR + HOTBAR) % HOTBAR;
    if (g_smoke) slot = ((int)(gtime / 1.5)) % HOTBAR;
    int tid = curTool();
    const ToolDef& T = TOOLS[tid];
    if (slot != prev || heldItem() != g_prevHeld) { toolSwap = 1.0f; if (slot != prev) audio::play(SFX_UI, 0.5f); }
    g_prevHeld = heldItem();
    toolSwap = std::max(0.0f, toolSwap - dt * 4.0f);
    fireCd -= dt;
    digCd -= dt;
    recoil = std::max(0.0f, recoil - dt * 8.0f);
    swingT = std::max(0.0f, swingT - dt / std::max(0.2f, T.cd));
    bool trig = mouseL || (g_smoke && ((int)(gtime * 4)) % 3 == 0);
    bool trigR = mouseR || (g_smoke && ((int)(gtime * 3)) % 5 == 0);
    hudRes = nullptr;
    hudHint.clear();
    potteryHint();
    if (g_pickReq) { g_pickReq = false; pickAimed(); }  // middle click: pick block
    // LMB: attack mobs in reach, otherwise harvest trees/rocks, otherwise mine the block or piece you aim at.
    if (toolSwap < 0.3f) {
        if (T.ranged) {
            if (trig && fireCd <= 0) fireRanged();
        } else if (trig) {
            // Old-school melee: every click is a hit, no cooldown, so damage scales with how fast you click.
            bool click = !mouseLPrev;
            if (mobInReach(T)) { if (click) meleeAttack(); }
            else if (!harvest(dt) && !mineAimed(dt) && click) meleeAttack();
        }
    }
    // F: doors (with a little aim assist). RMB: use what you aim at (door, chest), else eat / place the held item.
    if (pressed('F')) {
        if (!toggleDoorAimed()) {
            int ci = aimedChest();
            if (ci >= 0) { openChestKey = chestKey(pieces[ci]); g_openInventory = true; }
            else openChest();
        }
    }
    static bool rUsed = false;
    bool rPress = trigR && !mouseRPrev;
    // Holding RMB and sweeping the crosshair onto another object uses it too (doors, chests, beds...).
    {
        static int64_t lastRKey = -2;
        int64_t curKey = -1;
        float tt;
        v3 nn;
        int pi = -1;
        if (rayBoxes(eye, camF, REACH, tt, nn, &pi) && pi >= 0) curKey = chestKey(pieces[pi]);
        bool swipe = trigR && mouseRPrev && curKey >= 0 && curKey != lastRKey;
        if (rPress || swipe) lastRKey = curKey;
        if (!trigR) lastRKey = -2;
        if (swipe) { rPress = true; rUsed = false; }
    }
    if (!trigR) rUsed = false;
    if (rPress && !g_smoke) {
        int ci, pu = 0;
        bool sneak = g_crouch > 0.5f;  // crouching: never use things, always place
        if (!sneak && toggleDoorAimed(false)) rUsed = true;
        else if (!sneak && (ci = aimedChest()) >= 0) {
            openChestTitle = "Chest";
            openChestKey = chestKey(pieces[ci]);
            if (!chests.count(openChestKey)) chests[openChestKey] = std::vector<Slot>(CHEST_SLOTS);
            g_openInventory = true;
            rUsed = true;
        } else if (!sneak && ((ci = aimedShape(SH_HOPPER)) >= 0 || (ci = aimedShape(SH_MINER)) >= 0 || (ci = aimedShape(SH_PLACER)) >= 0 || (ci = aimedShape(SH_GENERATOR)) >= 0 ||
                   (ci = aimedShape(SH_SORTER)) >= 0 || (ci = aimedShape(SH_CRAFTER)) >= 0 || (ci = aimedShape(SH_CRATE)) >= 0 || (ci = aimedShape(SH_EXPORTER)) >= 0 || (ci = aimedShape(SH_HARVESTER)) >= 0 || (ci = aimedShape(SH_FISHER)) >= 0 ||
                   (ci = aimedShape(SH_BUILDER)) >= 0 || (ci = aimedShape(SH_CONSTRUCTOR)) >= 0 || (ci = aimedShape(SH_COLLECTOR)) >= 0 || (ci = aimedShape(SH_CLEARER)) >= 0)) {
            int sh = PIECES[pieces[ci].def].shape;
            openChestTitle = sh == SH_HOPPER ? "Hopper" : sh == SH_MINER ? "Miner (output)" : sh == SH_PLACER ? "Placer (blocks and saplings to place)" :
                             sh == SH_SORTER ? "Sorter filter (items that may pass)" : sh == SH_CRAFTER ? "Auto crafter (lay out 1 of each as a template)" :
                             sh == SH_CRATE ? "Storage crate" : sh == SH_HARVESTER ? "Harvester (seeds to plant; harvest lands here if nothing is behind it)" : sh == SH_FISHER ? "Fishing machine (catches land here if nothing is behind it)" : sh == SH_BUILDER ? "Blueprint builder (put a blueprint in)" :
                             sh == SH_CONSTRUCTOR ? "Constructor (overflow)" : sh == SH_COLLECTOR ? "Collector (overflow)" : sh == SH_CLEARER ? "Clearing machine (overflow)" : sh == SH_EXPORTER ? "Exporter filter (sends this item out of its front)" : "Generator (fuel)";
            openChestKey = chestKey(pieces[ci]);
            auto& c = chests[openChestKey];
            if (c.empty()) c.resize(machineSlots(sh));
            g_openInventory = true;
            rUsed = true;
        } else if (!sneak && (ci = aimedShape(SH_BPCORNER)) >= 0) {  // blueprint corner: record the box to the other corner
            captureBlueprint(ci);
            rUsed = true;
        } else if (!sneak && (ci = aimedShape(SH_TERMINAL)) >= 0) {  // storage terminal: the network's contents plus a 3x3 grid
            g_terminalKey = chestKey(pieces[ci]);
            craftN = 3;
            openChestKey = -1;
            g_openInventory = true;
            rUsed = true;
        } else if (!sneak && ((ci = aimedShape(SH_STUDY)) >= 0 || (ci = aimedShape(SH_POTBENCH)) >= 0 || (ci = aimedShape(SH_RACK)) >= 0 ||
                              (ci = aimedShape(SH_KILN)) >= 0 || (ci = aimedShape(SH_PILE)) >= 0) && (pu = potteryUse(ci)) > 0) {  // pottery stations, dropped belongings
            if (pu == 1) g_openInventory = true;
            rUsed = true;
        } else if (!sneak && (ci = aimedShape(SH_FRAME)) >= 0) {  // item frames: put the held item in, or take what's shown out
            auto& c = chests[chestKey(pieces[ci])];
            if (c.empty()) c.resize(1);
            if (isDocItem(c[0].item)) {  // a pinned page or a book: read it (take it down from the reader)
                g_readDoc = c[0].item;
                g_readFrameKey = chestKey(pieces[ci]);
                g_openInventory = true;
            } else if (c[0].item >= 0) { dropItem(pieceCenter(pieces[ci]), c[0].item, c[0].count); c[0] = Slot{}; }
            else if (heldItem() >= 0) { c[0].item = (int16_t)heldItem(); c[0].count = 1; takeHeld(1); }
            audio::play(SFX_UI, 0.5f, 1.1f);
            rUsed = true;
        } else if (!sneak && (ci = aimedShape(SH_FURNACE)) >= 0) {
            openFurnaceKey = chestKey(pieces[ci]);
            if (!furnaces.count(openFurnaceKey)) furnaces[openFurnaceKey] = FurnaceState{};
            openChestKey = -1;
            g_openInventory = true;
            rUsed = true;
        } else if (!sneak && (ci = aimedShape(SH_BED)) >= 0) {
            // Sleep: only at night, and not with monsters close by. Wakes you at sunrise and sets your spawn.
            bool isNight = tod > 0.82f || tod < 0.18f;
            bool threat = false;
            for (auto& m : mobs) if (m.alive && m.aggro && len(m.pos - P.pos) < 18) threat = true;
            spawnPoint = pieceOrigin(pieces[ci]) + v3{1.0f, 0.6f, 1.0f};
            hasBedSpawn = true;
            if (!isNight) msg("You can only sleep at night. Respawn point set.", {0.7f, 0.9f, 1});
            else if (threat) msg("You can't sleep, there are monsters nearby.", {1, 0.5f, 0.4f});
            else {
                tod = 0.18f;  // wake at sunrise
                g_sleepFade = 1.0f;
                P.hp = P.maxHp();
                msg("You slept through the night.", {1, 0.9f, 0.6f});
            }
            rUsed = true;
        } else if (!sneak && ((ci = aimedShape(SH_TABLE)) >= 0 || (ci = aimedShape(SH_WORKBENCH)) >= 0)) {
            craftN = 3;  // crafting table: 3x3 (old benches are turned into tables on load)
            openChestKey = -1;
            g_openInventory = true;
            rUsed = true;
        } else if (!sneak && openChest()) rUsed = true;
        else if (isDocItem(heldItem()) && heldItem() != ID_NEW_NOTEBOOK) {  // read the notebook, page or book in your hand
            g_readDoc = heldItem();
            g_readFrameKey = -1;
            g_openInventory = true;
            rUsed = true;
        } else if (heldItem() == IT_POT && potteryFill()) rUsed = true;  // the water test
        else if (heldItem() == IT_POT_WATER && !potteryFill()) { potteryPour(); rUsed = true; }
        else if (heldItem() == IT_POT_WATER) rUsed = true;
        else if (curTool() == T_ROD) {  // fishing: cast, or reel in (a catch if it's biting)
            Bobber& b = g_bobber;
            if (!b.active) {
                b = Bobber{};
                b.active = true;
                b.p = eye + camF * 0.8f;
                b.v = camF * 16.0f + v3{0, 4.0f, 0};
                audio::play(SFX_JUMP, 0.4f, 1.8f);
            } else {
                if (b.inWater && b.bitingT > 0) {
                    float r = rng.f();
                    int item = r < 0.82f ? IT_RAW_FISH : r < 0.9f ? IT_BONE : r < 0.96f ? IT_LEATHER : IT_STICK;
                    addItem((Item)item, 1);
                    msg(std::string("Caught: ") + itemName(item), {0.7f, 0.85f, 0.9f});
                    audio::play(SFX_PICKUP, 0.8f);
                    burst(b.p, {0.8f, 0.9f, 1.0f}, 12, 3, 0.06f, 0.6f, true, 0.2f);
                } else audio::play(SFX_UI, 0.3f, 0.8f);
                b.active = false;
            }
            rUsed = true;
        }
        else if (heldItem() >= 0 && foodValue(heldItem()) > 0) { eatFood(slot); rUsed = true; }
        else if (heldItem() == IT_BONEMEAL) {  // grow a sapling now, or sprout grass and flowers around a grass block
            int si = aimedShape(SH_SAPLING);
            int hb[3], hn[3];
            float tb = raycastBlocks(eye, camF, REACH, hb, hn);
            int ci2 = aimedShape(SH_CROP);
            if (ci2 >= 0 && (pieces[ci2].rot & 3) < 3) {  // bonemeal on wheat: one stage at once
                pieces[ci2].rot = (uint8_t)((pieces[ci2].rot & 3) + 1);
                saplingAge[chestKey(pieces[ci2])] = 0;
                burst(pieceCenter(pieces[ci2]), {0.5f, 1.0f, 0.4f}, 12, 3, 0.08f, 0.6f, false, 0.6f);
                takeHeld(1);
                rUsed = true;
            } else if (si >= 0) {
                saplingAge[chestKey(pieces[si])] = 1e6f;
                burst(pieceCenter(pieces[si]), {0.5f, 1.0f, 0.4f}, 16, 3, 0.08f, 0.6f, false, 0.6f);
                takeHeld(1);
                rUsed = true;
            } else if (tb >= 0 && hn[1] == 1 && blockAt(hb[0], hb[1], hb[2]) == B_GRASS) {
                static const v3 FL[6] = {{1.0f, 0.95f, 0.3f}, {0.95f, 0.3f, 0.35f}, {0.7f, 0.45f, 1.0f}, {1.0f, 1.0f, 1.0f}, {1.0f, 0.55f, 0.15f}, {0.4f, 0.6f, 1.0f}};
                int grown = 0;
                for (int k = 0; k < 14 && grown < 6; k++) {
                    int x = hb[0] + rng.irange(-2, 2), z = hb[2] + rng.irange(-2, 2), y = surfaceTop(x, z);
                    if (blockAt(x, y - 1, z) != B_GRASS || solidAt(x, y, z) || pieceAtCell(x, y, z) >= 0) continue;
                    Chunk* ch = W.chunkAt((x + 0.5f) * VOX, (z + 0.5f) * VOX);
                    if (!ch) continue;
                    bool taken = false;
                    for (auto& d : ch->decor) if (vfloor(d.pos.x) == x && vfloor(d.pos.z) == z) taken = true;
                    if (taken) continue;
                    Decor d{};
                    d.pos = {(x + 0.5f) * VOX, y * VOX, (z + 0.5f) * VOX};
                    d.scale = 1;
                    bool flower = rng.f() < 0.4f;
                    d.type = flower ? DEC_FLOWER : DEC_GRASS;
                    d.col = flower ? FL[rng.irange(0, 5)] : v3{0.35f, 0.5f, 0.15f};
                    ch->decor.push_back(d);
                    W.removedDecor.erase(gridKey(x, z));
                    W.placedDecor[gridKey(x, z)] = d;
                    burst(d.pos + v3{0, 0.5f, 0}, {0.5f, 1.0f, 0.4f}, 4, 2, 0.06f, 0.5f, false, 0.6f);
                    grown++;
                }
                takeHeld(1);
                rUsed = true;
            }
        }
        else if (heldItem() == IT_BUCKET) {
            // Scoop the first water source along the view (before any solid block). The sea and pools that
            // refill (two sources beside it) never run dry; a lone source is taken.
            float tb = raycastBlocks(eye, camF, REACH);
            float lim = tb >= 0 ? tb : REACH;
            for (float t = 0.3f; t < lim; t += 0.25f) {
                v3 q = eye + camF * t;
                int x = vfloor(q.x), y = vfloor(q.y), z = vfloor(q.z);
                int LL = lavaAt(x, y, z);
                if (LL > 0) {  // lava: only a full source fits in the bucket, and it never comes back
                    if (LL == 8) {
                        setLava(x, y, z, 0);
                        pack[slot].item = IT_LAVA_BUCKET;
                        syncInv();
                        burst(q, {1.0f, 0.5f, 0.15f}, 12, 3, 0.08f, 0.6f, true, 2.0f);
                        audio::play(SFX_GLOOP, 0.6f, 0.7f);
                    }
                    rUsed = true;
                    break;
                }
                int L = liquidAt(x, y, z);
                if (L <= 0) continue;
                if (L == 8) {
                    setLiquid(x, y, z, 0);  // any water, the sea's too: pools with sources on two sides refill by themselves
                    pack[slot].item = IT_WATER_BUCKET;
                    syncInv();
                    burst(q, {0.4f, 0.6f, 0.95f}, 12, 3, 0.08f, 0.6f, true, 0.2f);
                    audio::play(SFX_SPLASH, 0.6f, 1.2f);
                }
                rUsed = true;
                break;
            }
        } else if (heldItem() == IT_LAVA_BUCKET) {  // pour the lava out in front of the face you aim at
            int hb[3], hn[3];
            float tb = raycastBlocks(eye, camF, REACH, hb, hn);
            if (tb >= 0) {
                int x = hb[0] + hn[0], y = hb[1] + hn[1], z = hb[2] + hn[2];
                if (!solidAt(x, y, z) && pieceAtCell(x, y, z) < 0) {
                    setLava(x, y, z, 8);
                    lavaTouches(x, y, z);
                    pack[slot].item = IT_BUCKET;
                    syncInv();
                    audio::play(SFX_GLOOP, 0.7f, 0.6f);
                }
            }
            rUsed = true;
        } else if (curTool() == T_FLINT || (isPieceItem(heldItem()) && PIECES[heldItem() - ID_PIECE].shape == SH_TORCH)) {
            // flint and steel: light the block face you aim at (or TNT); a torch only lights TNT (else it's placed)
            int hb[3], hn[3];
            float tb = raycastBlocks(eye, camF, REACH, hb, hn);
            bool flint = curTool() == T_FLINT;
            if (tb >= 0 && blockAt(hb[0], hb[1], hb[2]) == B_TNT) { primeTnt(hb[0], hb[1], hb[2], 3.0f); rUsed = true; }
            else if (flint && tb >= 0) {
                if (ignite(hb[0] + hn[0], hb[1] + hn[1], hb[2] + hn[2])) audio::play(SFX_HITMARK, 0.6f, 0.6f);
                rUsed = true;
            }
        } else if (heldItem() == IT_WATER_BUCKET) {  // place a water source in front of the face you aim at
            int hb[3], hn[3];
            float tb = raycastBlocks(eye, camF, REACH, hb, hn);
            if (tb >= 0) {
                int x = hb[0] + hn[0], y = hb[1] + hn[1], z = hb[2] + hn[2];
                if (!solidAt(x, y, z) && pieceAtCell(x, y, z) < 0) {
                    setLiquid(x, y, z, 8);
                    pack[slot].item = IT_BUCKET;
                    syncInv();
                    burst(v3{(x + 0.5f) * VOX, (y + 0.8f) * VOX, (z + 0.5f) * VOX}, {0.4f, 0.6f, 0.95f}, 20, 3, 0.1f, 0.7f, true, 0.2f);
                    audio::play(SFX_SPLASH, 0.7f, 0.9f);
                }
            }
            rUsed = true;
        }
    }
    updateBuild(dt, trigR && !rUsed && !dead);
    mouseRPrev = trigR;
    mouseLPrev = trig;
}

// ============================================================ frame
static void buildScene(float night, float day, v3 lightDir, FrameUBO& U) {
    camF = {std::sin(P.yaw) * std::cos(P.pitch), std::sin(P.pitch), -std::cos(P.yaw) * std::cos(P.pitch)};
    camR = norm(cross(camF, {0, 1, 0}));
    camU = cross(camR, camF);
    float bobY = P.onGround && S.headBob ? std::sin(P.bob * 2) * 0.04f : 0;
    g_stepSmooth = std::max(0.0f, g_stepSmooth - g_stepSmooth * std::min(1.0f, 12.0f * (1.0f / std::max(g_fps, 30.0f))) - 0.002f);
    eye = P.pos + v3{0, dead ? 0.6f : EYE_H + bobY - g_stepSmooth - 0.45f * g_crouch, 0};
    if (shakeAmt > 0) {
        float k = shakeAmt * shakeAmt * 0.25f, t = (float)gtime * 60.0f;
        eye += camR * (std::sin(t * 1.3f) * k) + camU * (std::sin(t * 1.7f + 1.0f) * k);
    }
    float aspect = R.height ? (float)R.width / R.height : 1.0f;
    const float hfov = S.fov * PI / 180.0f;  // horizontal FOV
    float vfov = 2.0f * std::atan(std::tan(hfov * 0.5f) / aspect);
    m4 proj = perspective(vfov, aspect, 0.1f, 2500.0f);
    m4 view = lookDir(eye, camF, {0, 1, 0});
    VP = proj * view;
    FR.fromVP(VP);
    U.vp = VP;
    U.ivp = inverse(VP);
    U.cam = V4(eye, VIEW_CHUNKS * CHUNK_SIZE - 20);

    static std::vector<int> slots;
    slots.clear();
    for (auto& kv : W.chunks) {
        const Chunk& c = kv.second;
        if (c.mesh < 0) continue;
        v3 ctr{(c.cx + 0.5f) * CHUNK_SIZE, (c.minH + c.maxH) * 0.5f, (c.cz + 0.5f) * CHUNK_SIZE};
        float hr = (c.maxH - c.minH) * 0.5f;
        if (FR.sphere(ctr, std::sqrt(CHUNK_SIZE * CHUNK_SIZE * 0.5f + hr * hr))) slots.push_back(c.mesh);
    }
    drawWorld();

    U.sun = V4(lightDir, 0);
    {
        float sunPhase = sunPhaseOf(tod);
        v3 sunDir = norm({std::cos(sunPhase) * 0.8f, std::sin(sunPhase), -0.4f});
        v3 moonDir = norm(v3{-sunDir.x, -sunDir.y, -sunDir.z * 0.5f + 0.25f});
        computeSky(U, sunDir, moonDir, night, eye.y, gtime);
        // Weather: cloud cover drifts slowly between clear and overcast.
        float t = (float)gtime;
        float cover = 0.45f + 0.22f * std::sin(t * 0.0031f + 1.0f) + 0.12f * std::sin(t * 0.0113f);
        U.atmo = {tod, night, clampf(cover, 0.12f, 0.85f), t};
        g_cloudCover = clampf(cover, 0.12f, 0.85f);
        // Lightning: the whole sky and the clouds flash, thunder follows a moment later.
        if (g_flash > 0.01f) {
            v3 f = v3{0.55f, 0.6f, 0.8f} * (g_flash * 2.0f);
            U.skyTop = {U.skyTop.x + f.x, U.skyTop.y + f.y, U.skyTop.z + f.z, 1};
            for (auto& h : U.horizon) h = {h.x + f.x * 0.5f, h.y + f.y * 0.5f, h.z + f.z * 0.5f, 1};
            U.cloudSun = {U.cloudSun.x + f.x, U.cloudSun.y + f.y, U.cloudSun.z + f.z, 1};
        }
        if (eyeUnderwater()) {
            for (auto& h : U.horizon) h = {0.04f, 0.15f, 0.21f, 1};
            U.fogCol = {0.04f, 0.15f, 0.21f, 1};
        }
    }
    (void)day;
    // Shadow map: orthographic box around the player, aligned to the main light, snapped to texels.
    static std::vector<int> shadowSlots;
    shadowSlots.clear();
    {
        v3 L = norm(lightDir);
        const float half = 120.0f, depth = 1400.0f;
        v3 up = std::fabs(L.y) > 0.95f ? v3{0, 0, 1} : v3{0, 1, 0};
        v3 centre = P.pos;
        m4 view = lookDir(centre + L * (depth * 0.5f), -L, up);
        float texel = 2 * half / SHADOW_RES;
        v4 c = mulv(view, V4(centre, 1));
        float sx = std::floor(c.x / texel) * texel - c.x, sy = std::floor(c.y / texel) * texel - c.y;
        m4 ortho{};
        ortho.m[0] = 1.0f / half;
        ortho.m[5] = 1.0f / half;
        ortho.m[10] = -1.0f / depth;
        ortho.m[12] = -(c.x + sx) / half;
        ortho.m[13] = -(c.y + sy) / half;
        ortho.m[14] = 0.0f;
        ortho.m[15] = 1.0f;
        U.lightVP = ortho * view;
        bool on = false;  // classic lighting: no shadow map (light levels per block instead)
        (void)S.shadows;
        U.shadow = {on ? 1.0f : 0.0f, half, texel, 0};
        if (on)
            for (auto& kv : W.chunks) {
                const Chunk& ch = kv.second;
                if (ch.mesh < 0) continue;
                float dx = (ch.cx + 0.5f) * CHUNK_SIZE - P.pos.x, dz = (ch.cz + 0.5f) * CHUNK_SIZE - P.pos.z;
                if (dx * dx + dz * dz < 230.0f * 230.0f) shadowSlots.push_back(ch.mesh);
            }
    }
    // Point lights from placed light sources, nearest first.
    {
        struct PL { v3 p; v3 c; float r, d2; };
        static std::vector<PL> pls;
        pls.clear();
        float t = (float)gtime;
        for (auto& pc : pieces) {
            PieceShape sh = PIECES[pc.def].shape;
            v3 o = pieceOrigin(pc);
            PL l{};
            if (sh == SH_CAMPFIRE) {
                float fl = 0.82f + 0.12f * std::sin(t * 11.0f + o.x) + 0.08f * std::sin(t * 23.0f + o.z) + 0.05f * std::sin(t * 37.0f);
                l = {o + v3{1, 0.9f, 1}, v3{1.0f, 0.55f, 0.22f} * (1.7f * fl), 30.0f * (0.95f + 0.05f * fl), 0};
            } else if (sh == SH_LAMP) l = {o + v3{1, 2.15f, 1}, v3{1.0f, 0.82f, 0.55f} * 2.4f, 30.0f, 0};
            else if (sh == SH_FORGE) l = {o + v3{1, 1.6f, 1}, v3{1.0f, 0.45f, 0.12f} * (1.0f + 0.1f * std::sin(t * 7.0f + o.x)), 17.0f, 0};
            else if (sh == SH_ANVIL) l = {o + v3{1, 1.7f, 1}, v3{0.7f, 0.4f, 1.0f} * 0.8f, 13.0f, 0};
            else if (sh == SH_TORCH) {
                // Blocky light sources reach farther but are gentler than before.
                float fl = 0.9f + 0.1f * std::sin(t * 13.0f + o.x + o.z);
                v3 tp = pc.rot >= 4 ? o + v3{1, 1.2f, 1} : o + v3{1, 1.55f, 1} - wallNormal(pc.rot) * 0.55f;
                l = {tp, v3{1.0f, 0.68f, 0.32f} * (2.6f * fl), 30.0f, 0};  // bright enough to light up a cave
            } else if (sh == SH_ELAMP) {  // crystal lamp: torch brightness, three times the reach, only while powered
                auto it = powerLevel.find(chestKey(pc));
                float pw = it != powerLevel.end() ? it->second : 0.0f;
                if (pw <= 0.01f) continue;
                l = {o + v3{1, 1.3f, 1}, v3{0.85f, 0.95f, 1.0f} * (2.6f * std::min(1.0f, pw)), 90.0f, 0};
            } else if (sh == SH_FURNACE) {
                auto it = furnaces.find(chestKey(pc));
                if (it == furnaces.end() || it->second.burn <= 0) continue;
                l = {o + v3{1, 0.8f, 1}, v3{1.0f, 0.5f, 0.18f} * 0.9f, 14.0f, 0};
            } else continue;
            v3 dd = l.p - eye;
            l.d2 = dot(dd, dd);
            if (l.d2 < 400.0f * 400.0f) pls.push_back(l);
        }
        extern std::vector<v3> g_hotLights;
        for (auto& hp : g_hotLights) {  // lava and flames
            v3 dd = hp - eye;
            pls.push_back({hp + v3{0, 2.0f, 0}, v3{1.0f, 0.5f, 0.15f} * 2.0f, 40.0f, dot(dd, dd)});
        }
        if (hasTrinket(TR_TORCH) && !dead) {  // torch belt: a warm light that follows you
            float fl = 0.92f + 0.08f * std::sin(t * 11.0f);
            pls.push_back({P.pos + v3{0.3f, 2.4f, 0.3f}, v3{1.0f, 0.7f, 0.35f} * (1.8f * fl), 24.0f, 0});
        }
        std::sort(pls.begin(), pls.end(), [](const PL& a, const PL& b) { return a.d2 < b.d2; });
        int n = std::min((int)pls.size(), 32);
        for (int i = 0; i < n; i++) {
            U.lightPos[i] = V4(pls[i].p, pls[i].r);
            U.lightCol[i] = V4(pls[i].c, 1);
        }
        // z: how much direct sun gets through the clouds (one number for the whole scene, instead of per-pixel cloud shadows)
        float sunThrough = clampf(1.0f - 0.55f * g_overcast - 0.25f * g_rain, 0.35f, 1.0f);
        // daylight: scales the sky light level (1 at day, 0.2 = moonlight); lightDir is the moon at night, so use 'night'
        float daylight = (0.2f + 0.8f * (1.0f - night)) * (0.75f + 0.25f * sunThrough);
        U.lightInfo = {(float)n, g_camSky, daylight, 0};  // y: how much open sky the camera sees (0 deep underground)
    }
    float groundAbove = terrainHeight(eye.x, eye.z) - eye.y;  // > 0 when the camera is underground
    bool underwater = eyeUnderwater();
    U.params = {(float)gtime, underwater ? 0.05f : 0.0008f * (1.0f + 2.5f * g_rain + g_overcast), (float)R.width, (float)R.height};
    g_camSky = clampf(1.0f - (groundAbove - 2.0f) / 8.0f, 0.0f, 1.0f);
    DL.hud.clear();
    drawHud(night);
    profMark(5);
    LARGE_INTEGER a, b, f; QueryPerformanceFrequency(&f); QueryPerformanceCounter(&a);
    R.render(U, slots, shadowSlots, DL);
    QueryPerformanceCounter(&b);
    profMark(6);
    static double rms = 0; static int rn = 0; rms += (b.QuadPart - a.QuadPart) * 1000.0 / f.QuadPart; if (++rn == 300) { if (g_smoke) logf("render() avg %.2f ms\n", rms / 300); rms = 0; rn = 0; }
}

int WINAPI WinMain(HINSTANCE hi, HINSTANCE, LPSTR cmdLine, int) {
    bool validate = strstr(cmdLine, "-validate") != nullptr;
    int smokeFrames = 0;
    if (const char* s = strstr(cmdLine, "-smoke")) { g_smoke = true; smokeFrames = atoi(s + 6); if (smokeFrames <= 0) smokeFrames = 300; }
    // -shot file.bmp [-tod t] [-pitch p] [-yaw y]: render off-screen, save one frame, exit.
    std::string shotPath;
    float shotTod = -1, shotPitch = 0.12f, shotYaw = 0;
    if (const char* s = strstr(cmdLine, "-shot ")) {
        char buf[260] = {};
        sscanf(s + 6, "%259s", buf);
        shotPath = buf;
        g_smoke = true;
        smokeFrames = 90;
        if (const char* t = strstr(cmdLine, "-tod ")) shotTod = (float)atof(t + 5);
        if (const char* t = strstr(cmdLine, "-pitch ")) shotPitch = (float)atof(t + 7);
        if (const char* t = strstr(cmdLine, "-yaw ")) shotYaw = (float)atof(t + 5);
        if (const char* t = strstr(cmdLine, "-frames ")) smokeFrames = std::max(10, atoi(t + 8));
        if (const char* t = strstr(cmdLine, "-weather ")) g_weatherForce = atoi(t + 9);
    }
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
    int wx = (sw - ww) / 2, wy = (sh - wh) / 2;
    if (!shotPath.empty()) { wx = -ww - 4000; wy = 0; }  // off-screen so it never covers the desktop
    g_hwnd = CreateWindowExA(0, "BryceGame", "Bryce", WS_OVERLAPPEDWINDOW | WS_VISIBLE, wx, wy, ww, wh, nullptr, nullptr, hi, nullptr);
    RAWINPUTDEVICE rid{0x01, 0x02, 0, g_hwnd};
    RegisterRawInputDevices(&rid, 1, sizeof(rid));

    g_shotMode = !shotPath.empty();
    g_shotPitch = shotPitch;
    g_shotYaw = shotYaw;
    R.init(g_hwnd, hi, validate);
    if (const char* ap = strstr(cmdLine, "-atlas ")) {
        // Export every 16x16 block texture, tinted as drawn in-game, as a 1-row BMP strip, then quit.
        char path[260] = {};
        sscanf(ap + 7, "%259s", path);
        // Representative in-game colour for each tile (what the vertex colour usually is).
        auto tint = [](int t) -> v3 { return tileTint(t); };
        const int T = 16, Wd = TL_COUNT * T;
        std::vector<uint8_t> rows((size_t)Wd * T * 3);
        for (int t = 0; t < TL_COUNT; t++) {
            v3 c = tint(t);
            for (int y = 0; y < T; y++)
                for (int x = 0; x < T; x++) {
                    const uint8_t* q = &R.blockPx[(((t / 16) * T + y) * 256 + (t % 16) * T + x) * 4];
                    uint8_t* o = &rows[((size_t)(T - 1 - y) * Wd + t * T + x) * 3];
                    if (q[3] == 0) { o[0] = 30; o[1] = 22; o[2] = 24; continue; }  // cut-out texels show the sheet background
                    o[2] = (uint8_t)std::min(255.0f, c.x * q[0] * 2.0f);
                    o[1] = (uint8_t)std::min(255.0f, c.y * q[1] * 2.0f);
                    o[0] = (uint8_t)std::min(255.0f, c.z * q[2] * 2.0f);
                }
        }
        FILE* f = fopen(path, "wb");
        if (f) {
            uint32_t sz = 54 + (uint32_t)rows.size();
            uint8_t hd[54] = {'B', 'M'};
            memcpy(hd + 2, &sz, 4);
            uint32_t off = 54, hs = 40, w32 = Wd, h32 = T, img = (uint32_t)rows.size();
            uint16_t planes = 1, bpp = 24;
            memcpy(hd + 10, &off, 4); memcpy(hd + 14, &hs, 4); memcpy(hd + 18, &w32, 4); memcpy(hd + 22, &h32, 4);
            memcpy(hd + 26, &planes, 2); memcpy(hd + 28, &bpp, 2); memcpy(hd + 34, &img, 4);
            fwrite(hd, 1, 54, f);
            fwrite(rows.data(), 1, rows.size(), f);  // TL_COUNT*16*3 bytes per row; padded rows are not needed while that's a multiple of 4
            fclose(f);
        }
        R.shutdown();
        return 0;
    }
    W.init();
    findArenas();
    spawnPoint = {0, terrainHeight(0, 0), 0};
    P.pos = spawnPoint;
    P.hp = P.maxHp();
    slot = 0;
    if (!shotPath.empty()) {
        if (shotTod >= 0) tod = shotTod;
        P.yaw = shotYaw;
        if (strstr(cmdLine, "-settings")) { menuOpen = true; menuMode = 3; }
        if (strstr(cmdLine, "-book")) { menuOpen = true; menuMode = 0; }
        if (const char* hs = strstr(cmdLine, "-hold ")) {  // test: hold an item id in hotbar slot 1
            pack[0].item = atoi(hs + 6); pack[0].count = 1; slot = 0;
        }
        if (strstr(cmdLine, "-inv")) {  // test: open the inventory with some items and a chest
            packAdd(IT_PLANKS, 64); packAdd(IT_BRICKS, 40); packAdd(ID_PIECE + 1, 12); packAdd(ID_PIECE + 0, 20); packAdd(ID_PIECE + 8, 2);
            packAdd(IT_WOOD, 150); packAdd(IT_STONE, 70); packAdd(IT_COPPER, 12); packAdd(IT_GEL, 9); packAdd(IT_RUBY, 3); packAdd(IT_DIRT, 40);
            giveTool(T_COPPER_PICK);
            openChestKey = 12345;
            chests[openChestKey] = std::vector<Slot>(CHEST_SLOTS);
            containerAdd(chests[openChestKey], IT_IRON, 33);
            menuOpen = true;
            menuMode = 2;
            if (strstr(cmdLine, "-gear")) {  // some worn armor and trinkets, plus spare pieces in the pack
                equip[0].item = ARMOR_ITEM(3, 0); equip[0].count = 1;
                equip[1].item = ARMOR_ITEM(3, 1); equip[1].count = 1;
                equip[3].item = ARMOR_ITEM(2, 3); equip[3].count = 1;
                equip[4].item = ID_TRINKET + TR_TORCH; equip[4].count = 1;
                equip[5].item = ID_TRINKET + TR_SPRINT; equip[5].count = 1;
                packAdd(IT_GOLD_BLOCK, 2); packAdd(IT_CRYSTAL_BLOCK, 1); packAdd(ID_PIECE + 28, 6); packAdd(ID_PIECE + 29, 6);
                packAdd(IT_BONE, 12); packAdd(IT_BONEMEAL, 9); packAdd(IT_RAW_MEAT, 5); packAdd(IT_COOKED_MEAT, 3); packAdd(IT_LEATHER, 7); packAdd(IT_BONE_BLOCK, 4);
                packAdd(ARMOR_ITEM(5, 1), 1);
                packAdd(ARMOR_ITEM(1, 2), 1); packAdd(ARMOR_ITEM(4, 1), 1); packAdd(ID_TRINKET + TR_MAGNET, 1); packAdd(ID_TRINKET + TR_REGEN, 1);
                syncInv();
                openChestKey = -1;
            }
            if (strstr(cmdLine, "-furnace")) {  // a burning furnace smelting raw iron, plus some plants
                openChestKey = -1;
                openFurnaceKey = 777;
                FurnaceState fs;
                fs.in.item = IT_RAW_IRON; fs.in.count = 6;
                fs.fuel.item = IT_PLANKS; fs.fuel.count = 5;
                fs.out.item = IT_IRON; fs.out.count = 2;
                fs.burn = 3; fs.burnMax = 4.5f; fs.prog = 1.5f;
                furnaces[777] = fs;
                for (int k = 0; k < PLANT_KINDS; k++) packAdd(ID_PLANT + k, 3);
                giveTool(T_SHEARS);
            }
            if (strstr(cmdLine, "-craft")) {  // a 3x3 bench grid holding a stone pick shape
                openChestKey = -1;
                craftN = 3;
                int ids[9] = {IT_COBBLE, IT_COBBLE, IT_COBBLE, -1, IT_STICK, -1, -1, IT_STICK, -1};
                for (int k = 0; k < 9; k++) if (ids[k] >= 0) { craftGrid[k].item = (int16_t)ids[k]; craftGrid[k].count = 2; }
            }
        }
        if (strstr(cmdLine, "-blocks")) {  // test scene: block, slab, stairs and a chest in front of the camera
            v3 f{std::sin(shotYaw), 0, -std::cos(shotYaw)}, r{std::cos(shotYaw), 0, std::sin(shotYaw)};
            auto cellAt = [&](v3 at, int* c) { c[0] = vfloor(at.x); c[2] = vfloor(at.z); c[1] = surfaceTop(c[0], c[2]); };
            int c[3];
            uint8_t bl[6] = {B_COBBLE, B_GLASS, B_RED_BRICKS, B_SMOOTH_STONE, B_CLAY, B_GRAVEL};
            int face = 0;
            float bestDot = -2;
            for (int k = 0; k < 4; k++) { float dd = -dot(wallNormal(k), f); if (dd > bestDot) { bestDot = dd; face = k; } }
            for (int i = 0; i < 6; i++) {
                cellAt(P.pos + f * 11.0f + r * (float)(i * 2 - 10), c);
                W.setBlock(R, c[0], c[1], c[2], bl[i]);
                W.setBlock(R, c[0], c[1] + 1, c[2], bl[i]);
                if (i == 2 || i == 4) {  // a painting and an item frame holding a cooked meat
                    v3 n = wallNormal(face);
                    Piece fp{};
                    fp.def = (uint8_t)(i == 2 ? 27 : 26);  // P_CANVAS / P_FRAME
                    fp.x = c[0] + (int)n.x; fp.y = c[1] + 1; fp.z = c[2] + (int)n.z;
                    fp.rot = (uint8_t)face;
                    pieces.push_back(fp);
                    if (i == 4) chests[chestKey(fp)] = std::vector<Slot>{Slot{(int16_t)IT_RED_BRICKS, 1}};
                }
                if (i == 0 || i == 3) {  // a ladder and a wall torch on the faces toward the camera
                    v3 n = wallNormal(face);
                    Piece lp{};
                    lp.def = (uint8_t)(i == 0 ? 18 : 17);  // P_LADDER / P_TORCH
                    lp.x = c[0] + (int)n.x; lp.y = c[1] + (i == 3 ? 1 : 0); lp.z = c[2] + (int)n.z;
                    lp.rot = (uint8_t)face;
                    pieces.push_back(lp);
                    if (i == 0) { lp.y++; pieces.push_back(lp); }
                }
            }
            int defs[4] = {0, 1, 3, 8};
            for (int i = 0; i < 4; i++) {
                cellAt(P.pos + f * 9.0f + r * (float)(i * 2 + 2), c);
                Piece pc{};
                pc.def = (uint8_t)defs[i];
                pc.x = c[0]; pc.y = c[1]; pc.z = c[2];
                pc.rot = (uint8_t)(i == 3 ? 2 : 0);
                pieces.push_back(pc);
            }
            {  // fences, walls and a row of metal/gem blocks closer to the camera
                for (int i = 0; i < 4; i++) {
                    cellAt(P.pos + f * 7.0f + r * (float)(i * 2 - 8), c);
                    Piece fp{};
                    fp.def = 28;  // P_FENCE
                    fp.x = c[0]; fp.y = c[1]; fp.z = c[2];
                    pieces.push_back(fp);
                    cellAt(P.pos + f * 7.0f + r * (float)(i * 2 + 2), c);
                    fp.def = 29;  // P_STONEWALL
                    fp.x = c[0]; fp.y = c[1]; fp.z = c[2];
                    pieces.push_back(fp);
                }
                uint8_t mb[5] = {B_COPPER_BLOCK, B_IRON_BLOCK, B_GOLD_BLOCK, B_CRYSTAL_BLOCK, B_RUBY_BLOCK};
                for (int i = 0; i < 5; i++) { cellAt(P.pos + f * 14.0f + r * (float)(i * 2 - 4), c); W.setBlock(R, c[0], c[1], c[2], mb[i]); }
            }
            {  // a bed lying across the view
                cellAt(P.pos + f * 6.0f + r * 2.0f, c);
                Piece bd{};
                bd.def = 10;  // P_BED
                bd.x = c[0]; bd.y = c[1]; bd.z = c[2];
                bd.rot = 1;
                pieces.push_back(bd);
            }
            packAdd(IT_PLANKS, 30);
            slot = 1;
        }
        if (strstr(cmdLine, "-machines")) {  // test: generator -> wires -> miner facing a stone pillar, a solar panel, placer, hopper, sapling
            v3 f{std::sin(shotYaw), 0, -std::cos(shotYaw)}, r{std::cos(shotYaw), 0, std::sin(shotYaw)};
            int face = 0;
            float bd = -2;
            for (int k = 0; k < 4; k++) { float dd = dot(wallNormal(k), r); if (dd > bd) { bd = dd; face = k; } }  // along the row, toward +r
            v3 base = P.pos + f * 9.0f - r * 6.0f;
            int bx = vfloor(base.x), bz = vfloor(base.z);
            v3 rv = wallNormal(face);
            auto put = [&](int def, int i, uint8_t rot) {
                Piece pc{};
                pc.def = (uint8_t)def;
                pc.x = bx + (int)rv.x * i; pc.z = bz + (int)rv.z * i; pc.y = surfaceTop(pc.x, pc.z);
                pc.rot = rot;
                pieces.push_back(pc);
                if (machineSlots(PIECES[def].shape)) chests[chestKey(pc)] = std::vector<Slot>(machineSlots(PIECES[def].shape));
                return pc;
            };
            Piece g = put(21, 0, (uint8_t)((face + 2) & 3));          // generator
            chests[chestKey(g)][0] = Slot{IT_WOOD, 10};
            put(20, 1, 0); put(20, 2, 0);                              // wires
            Piece m = put(23, 3, (uint8_t)face);                       // miner facing along the row
            int mx = m.x + (int)rv.x, mz = m.z + (int)rv.z;
            W.growTree(R, mx, m.y, mz, RES_OAK, 1234);                 // a grown tree to cut down
            g_testMiner = m;
            put(22, 5, (uint8_t)((face + 2) & 3));                     // solar panel
            Piece pl = put(24, 6, (uint8_t)face);                      // placer (unpowered here)
            chests[chestKey(pl)][0] = Slot{IT_COBBLE, 5};
            put(25, 8, (uint8_t)face);                                 // hopper
            Piece qy = put(30, -1, 0);                                 // quarry beside the generator, a chest on top
            Piece qc = qy;
            qc.def = 8; qc.y = qy.y + 1;
            pieces.push_back(qc);
            chests[chestKey(qc)] = std::vector<Slot>(CHEST_SLOTS);
            g_testQuarry = qy;
            Piece sp = put(19, 10, 1);                                 // birch sapling
            saplingAge[chestKey(sp)] = 0;
        }
        if (const char* bs = strstr(cmdLine, "-biome ")) {  // test: jump to the nearest spot of a biome (index)
            int want = atoi(bs + 7);
            bool found = false;
            for (int rr = 1; rr < 120 && !found; rr++)
                for (int k = 0; k < 6 * rr && !found; k++) {
                    float ang = k * 2 * PI / (6 * rr), x = std::cos(ang) * rr * 40.0f, z = std::sin(ang) * rr * 40.0f;
                    float h = terrainSmooth(x, z);
                    if (h < 2.0f || biomeAt(x, z, h) != want || biomeAt(x + 30, z + 30, terrainSmooth(x + 30, z + 30)) != want) continue;
                    // stand in a clearing: step until no tree block is around the head
                    for (int tries = 0; tries < 20; tries++) {
                        float y = terrainHeight(x, z);
                        if (!solidWorld(x, y + 3.0f, z) && !solidWorld(x, y + 5.0f, z)) break;
                        x += 4.0f;
                    }
                    P.pos = {x, terrainHeight(x, z) + (strstr(cmdLine, "-aerial") ? 45.0f : 0.0f), z};
                    found = true;
                }
            logf("biome test %d: found=%d at %.0f %.0f%c", want, found, P.pos.x, P.pos.z, 10);
        }
        if (strstr(cmdLine, "-water")) {  // test: a water source on a raised platform spills over the edge
            v3 f{std::sin(shotYaw), 0, -std::cos(shotYaw)};
            v3 at = P.pos + f * 10.0f;
            int x = vfloor(at.x), z = vfloor(at.z), y = surfaceTop(x, z);
            for (int dz = -1; dz <= 1; dz++)
                for (int dx = -1; dx <= 1; dx++) W.setBlock(R, x + dx, y, z + dz, B_STONE);  // a little 3x3 platform
            setLiquid(x, y + 1, z, 8);
            g_testWater = true;
        }
        if (strstr(cmdLine, "-cave")) {  // test: stand in the nearest cavern, with a torch beside you
            bool found = false;
            for (int rr = 0; rr < 60 && !found; rr++)
                for (int k = 0; k < 8 * (rr + 1) && !found; k++) {
                    float ang = k * 2 * PI / (8 * (rr + 1));
                    int bx = vfloor(P.pos.x) + (int)(std::cos(ang) * rr * 3), bz = vfloor(P.pos.z) + (int)(std::sin(ang) * rr * 3);
                    int top = surfaceTop(bx, bz);
                    for (int y = top - 14; y > top - 60 && !found; y--)
                        if (blockAt(bx, y, bz) == B_AIR && blockAt(bx, y + 1, bz) == B_AIR && blockAt(bx, y + 2, bz) == B_AIR && solidAt(bx, y - 1, bz) &&
                            solidAt(bx, y + 4, bz) && solidAt(bx, y + 5, bz) && solidAt(bx, y + 6, bz) && solidAt(bx, y + 7, bz)) {  // a closed roof
                            P.pos = {(bx + 0.5f) * VOX, y * VOX, (bz + 0.5f) * VOX};
                            found = true;
                            if (strstr(cmdLine, "-torch")) {
                                Piece tp{};
                                tp.def = 17;  // P_TORCH
                                tp.x = bx; tp.y = y; tp.z = bz; tp.rot = 4;
                                if (!solidAt(tp.x, tp.y, tp.z)) pieces.push_back(tp);
                            }
                        }
                }
            logf("cave test: found=%d at %.0f %.0f %.0f%c", found, P.pos.x, P.pos.y, P.pos.z, 10);
        }
        if (strstr(cmdLine, "-farm")) {  // test: a self-replanting tree farm with pipes, a sorter and an auto crafter
            v3 f{std::sin(shotYaw), 0, -std::cos(shotYaw)};
            int face = 0;
            float bd = -2;
            for (int k = 0; k < 4; k++) { float dd = dot(wallNormal(k), f); if (dd > bd) { bd = dd; face = k; } }
            v3 RD = wallNormal(face), Pp = wallNormal((face + 1) & 3);
            v3 S0 = P.pos + f * 10.0f;
            int sx = vfloor(S0.x), sz = vfloor(S0.z), sy = surfaceTop(sx, sz);
            auto cell = [&](int a, int b, int& x, int& z) { x = sx + (int)RD.x * a + (int)Pp.x * b; z = sz + (int)RD.z * a + (int)Pp.z * b; };
            auto put = [&](int def, int a, int b, int rot) {
                Piece pc{};
                pc.def = (uint8_t)def;
                cell(a, b, pc.x, pc.z);
                pc.y = sy;
                for (int yy = sy; yy < sy + 3; yy++) W.setBlock(R, pc.x, yy, pc.z, B_AIR);
                W.setBlock(R, pc.x, sy - 1, pc.z, B_GRASS);
                pc.rot = (uint8_t)rot;
                pieces.push_back(pc);
                if (machineSlots(PIECES[def].shape)) chests[chestKey(pc)] = std::vector<Slot>(machineSlots(PIECES[def].shape));
                if (def == 8) chests[chestKey(pc)] = std::vector<Slot>(CHEST_SLOTS);
                return pc;
            };
            auto opp = [](int k) { return (k + 2) & 3; };
            int faceP = (face + 1) & 3;
            Piece sap = put(19, 0, 0, 0);                    // the sapling spot (about to grow)
            saplingAge[chestKey(sap)] = 1e6f;
            g_farm[0] = put(23, 1, 0, opp(face));            // miner facing the sapling
            put(31, 2, 0, 0);                                // pipe behind the miner
            g_farm[1] = put(8, 3, 0, 0);                     // chest for logs
            put(31, 2, 1, 0);                                // pipe
            Piece so = put(32, 1, 1, 0);                     // sorter: saplings only
            chests[chestKey(so)][0] = Slot{(int16_t)(ID_SAPLING + 0), 1};
            g_farm[2] = put(24, 0, 1, opp(faceP));           // placer facing the sapling spot
            Piece gen = put(21, 1, -1, 0);                   // generator powering the miner and (via wires) the placer
            chests[chestKey(gen)][0] = Slot{IT_WOOD, 20};
            put(20, 0, -1, 0); put(20, -1, -1, 0); put(20, -1, 0, 0); put(20, -1, 1, 0);
            Piece cr = put(33, 3, 1, face);                  // auto crafter on the pipe line: template = 1 log -> planks
            chests[chestKey(cr)][0] = Slot{IT_WOOD, 3};
            g_farm[3] = put(8, 4, 1, 0);                     // chest for planks
            put(22, 3, 2, 0);                                // solar panel for the crafter
        }
        if (strstr(cmdLine, "-lights")) {  // test scene: a campfire, lamps and a forge in front of the camera
            v3 f{std::sin(shotYaw), 0, -std::cos(shotYaw)}, r{std::cos(shotYaw), 0, std::sin(shotYaw)};
            auto put = [&](PieceShape sh, v3 at) {
                for (int i = 0; i < PIECE_COUNT; i++)
                    if (PIECES[i].shape == sh) {
                        Piece pc{};
                        pc.def = (uint8_t)i;
                        pc.x = (int)std::floor(at.x / CELL); pc.z = (int)std::floor(at.z / CELL);
                        pc.y = (int)std::floor(terrainHeight(at.x, at.z) / CELL);
                        pieces.push_back(pc);
                        return;
                    }
            };
            put(SH_CAMPFIRE, P.pos + f * 7.0f);
            put(SH_LAMP, P.pos + f * 11.0f + r * 6.0f);
            put(SH_LAMP, P.pos + f * 13.0f - r * 7.0f);
            put(SH_FORGE, P.pos + f * 9.0f - r * 4.0f);
        }
    } else if (g_smoke) {
        for (int t = 0; t < TOOL_COUNT; t++) giveTool(t);  // exercise every code path
        P.pos = g_arenas[0].pos + v3{0, 0, -g_arenas[0].radius + 6};  // walk into the first arena
    } else if (loadGame()) {
        msg("Welcome back.", {1, 0.9f, 0.6f});
    } else {
        potteryNewWorld(spawnPoint);
        msg("Welcome to Bryce. Find clay on the riverbank: study it, shape a pot, dry it, fire it.", {1, 0.9f, 0.6f});
    }
    if (strstr(cmdLine, "-pottery")) potteryFixture();
    W.update(R, P.pos, gtime, 4000);
    if (!strstr(cmdLine, "-cave")) P.pos.y = std::max(P.pos.y, terrainHeight(P.pos.x, P.pos.z));
    bool audioOk = audio::init();
    logf("audio: %s\n", audioOk ? "ok" : "unavailable");
    loadSettings();
    applySettings();
    if (pot::loadTuning((exeDir() + "pottery.cfg").c_str())) logf("pottery.cfg: dry %.0fs, steady %.0fs, hard %.0fs\n", pot::T.dry, pot::T.steady, pot::T.hard);

    LARGE_INTEGER freq, last, now;
    QueryPerformanceFrequency(&freq);
    QueryPerformanceCounter(&last);
    int frame = 0;
    double fpsAcc = 0, saveT = 0;
    int fpsN = 0;
    while (g_running) {
        MSG m;
        while (PeekMessageA(&m, nullptr, 0, 0, PM_REMOVE)) {
            TranslateMessage(&m);
            DispatchMessageA(&m);
        }
        QueryPerformanceCounter(&now);
        float dt = (float)((now.QuadPart - last.QuadPart) / (double)freq.QuadPart);
        {
            static int spikes = 0;
            if (dt > 0.03f && frame > 60 && spikes < 400) {
                spikes++;
                logf("spike %.1f ms: player %.1f mobs %.1f life+save %.1f liquids+machines %.1f chunks %.1f scene %.1f render %.1f (gpu wait %.1f, acquire %.1f) other %.1f%c", dt * 1000.0,
                     g_prof[0], g_prof[1], g_prof[2], g_prof[3], g_prof[4], g_prof[5], g_prof[6], R.lastFenceMs, R.lastAcquireMs, g_prof[7], 10);
            }
            static double avg[8]; static int an = 0;
            for (int i = 0; i < 8; i++) avg[i] += g_prof[i];
            if (++an == 600) {
                if (g_smoke) logf("frame avg ms: player %.2f mobs %.2f life+save %.2f liquids+machines %.2f chunks %.2f scene %.2f render %.2f%c", avg[0] / an, avg[1] / an, avg[2] / an, avg[3] / an, avg[4] / an, avg[5] / an, avg[6] / an, 10);
                for (double& v : avg) v = 0;
                an = 0;
            }
            for (double& v : g_prof) v = 0;
            g_profF = freq;
            g_profT = now;
        }
        last = now;
        fpsAcc += dt;
        fpsN++;
        if (fpsAcc > 0.5) { g_fps = (float)(fpsN / fpsAcc); fpsAcc = 0; fpsN = 0; }
        if (dt > 0.05f) dt = 0.05f;

        if (pressed(VK_ESCAPE)) {
            if (menuOpen && menuMode == 3) { menuOpen = false; saveSettings(); }  // back to the pause screen
            else if (menuOpen) { menuOpen = false; openChestKey = -1; setCapture(true); }
            else setCapture(false);
        }
        if (g_openInventory || ((pressed('E') || pressed('I')) && !(menuOpen && menuMode != 2))) {
            if (g_openInventory) { menuOpen = true; }
            else menuOpen = !menuOpen;
            g_openInventory = false;
            menuMode = 2;
            if (!menuOpen) openChestKey = -1;
            setCapture(!menuOpen);
            audio::play(SFX_UI, 0.5f);
        } else if (pressed(VK_TAB) && !(menuOpen && menuMode == 1)) {  // recipe book (C is crouch)
            menuMode = 0;
            menuOpen = !menuOpen;
            setCapture(!menuOpen);
            audio::play(SFX_UI, 0.5f);
        }
        if (menuClose) {
            menuClose = false;
            bool wasSettings = menuMode == 3;
            menuOpen = false;
            openChestKey = -1;
            if (wasSettings) saveSettings(); else setCapture(true);
        }
        if (!(menuOpen && menuMode == 2)) { returnCursor(); returnCraftGrid(); craftN = 2; openFurnaceKey = -1; g_terminalKey = -1; potteryClose(); }
        if (pressed(VK_F11)) { toggleFullscreen(); S.fullscreen = g_fullscreen; saveSettings(); }
        if (pressed(VK_F1)) showHelp = !showHelp;
        if (pressed(VK_F7)) {  // cycle weather for testing: natural -> each state -> natural
            g_weatherForce = g_weatherForce + 1 >= weatherCount() ? -1 : g_weatherForce + 1;
            msg(g_weatherForce < 0 ? "Weather: natural" : "Weather forced", {0.7f, 0.85f, 1});
        }
        if (pressed('M')) { g_musicOn = !g_musicOn; applySettings(); msg(g_musicOn ? "Music on" : "Music off"); }
        if (pauseAction) {
            int a = pauseAction;
            pauseAction = 0;
            if (a == 1) setCapture(true);
            else if (a == 2) { menuOpen = true; menuMode = 3; }
            else if (a == 3) newGame();
            else if (a == 4) g_running = false;
            else if (a == 5 && !dead) { setCapture(true); hurtPlayer(P.hp + 1.0f, v3{0, 0, 0}); }  // give up and respawn
        }
        if (pressed('N') && !g_captured && !menuOpen) newGame();

        bool active = g_captured || menuOpen || g_smoke;  // only the Esc pause screen stops time
        float sunPhase = sunPhaseOf(tod);
        v3 sunDir = norm({std::cos(sunPhase) * 0.8f, std::sin(sunPhase), -0.4f});
        float day = smoothstepf(-0.1f, 0.12f, sunDir.y), night = 1.0f - day;
        v3 lightDir = sunDir.y > -0.02f ? sunDir : norm(v3{-sunDir.x, -sunDir.y, -sunDir.z * 0.5f});
        if (active) {
            gtime += dt;
            tod += dt / DAY_LEN;
            if (tod >= 1) tod -= 1;
            helpT -= dt;
            victoryT += dt;
            if (menuOpen) {  // the world keeps running, but your hands and feet are busy with the menu
                bool sk[256], skp[256];
                memcpy(sk, keys, sizeof sk); memcpy(skp, keysPrev, sizeof skp);
                memset(keys, 0, sizeof keys); memset(keysPrev, 0, sizeof keysPrev);
                bool ml = mouseL, mr = mouseR;
                mouseL = mouseR = false;
                updatePlayer(dt);
                memcpy(keys, sk, sizeof sk); memcpy(keysPrev, skp, sizeof skp);
                mouseL = ml; mouseR = mr;
            } else updatePlayer(dt);
            profMark(0);
            updateMobs(dt, night);
            updateBoss(dt);
            updateProjectiles(dt);
            updateRuins(dt);
            updateDrops(dt);
            updateFallingTrees(dt);
            profMark(1);
            updateFurnaces(dt);
            updatePottery(dt);
            updateLiquids(dt);
            updateFire(dt);
            updateBobber(dt);
            updateAutomation(dt);
            profMark(3);
            g_sleepFade = std::max(0.0f, g_sleepFade - dt * 0.5f);
            updateLife(dt, night);
            // Thunderstorms: random lightning with delayed thunder.
            g_flash = std::max(0.0f, g_flash - dt * 6.0f);
            g_nextBolt -= dt;
            if (g_storm > 0.5f && g_nextBolt <= 0) {
                g_nextBolt = rng.range(5.0f, 16.0f);
                g_flash = rng.range(0.6f, 1.0f);
                g_thunderT = rng.range(0.6f, 3.0f);
            }
            if (g_thunderT > 0) {
                g_thunderT -= dt;
                if (g_thunderT <= 0) { audio::play(SFX_RUMBLE, 1.0f, 0.35f); audio::play(SFX_BREAK, 0.7f, 0.3f); }
            }
            for (auto& p : parts) {
                p.life -= dt;
                if (p.grav) p.v.y -= 14.0f * dt;
                p.p += p.v * dt;
            }
            parts.erase(std::remove_if(parts.begin(), parts.end(), [](const Particle& p) { return p.life <= 0; }), parts.end());
            if (parts.size() > 3000) parts.erase(parts.begin(), parts.begin() + (parts.size() - 3000));
            for (auto& t : tracers) t.life -= dt;
            tracers.erase(std::remove_if(tracers.begin(), tracers.end(), [](const Tracer& t) { return t.life <= 0; }), tracers.end());
            for (auto& mm : msgs) mm.t -= dt;
            msgs.erase(std::remove_if(msgs.begin(), msgs.end(), [](const Msg& mm) { return mm.t <= 0; }), msgs.end());
            dmgFlash = std::max(0.0f, dmgFlash - dt);
            saveT += dt;
            if (saveT > 60 && !g_smoke) { saveT = 0; saveGame(); }
        }
        mdx = mdy = 0;
        wheel = 0;
        profMark(2);
        W.update(R, P.pos, gtime, 6);
        profMark(4);

        MusicState ms;
        ms.biome = biomeAt(P.pos.x, P.pos.z, P.pos.y);
        ms.hp = P.hp / P.maxHp();
        ms.danger = danger;
        ms.night = night;
        ms.underwater = eyeUnderwater() ? 1.0f : 0.0f;
        ms.paused = active ? 0.0f : 1.0f;
        ms.altitude = clampf(P.pos.y / 160.0f, 0, 1);
        ms.rain = active ? g_rain : 0.0f;
        {
            Biome hb = (Biome)ms.biome;
            float wooded = (hb == BIOME_FOREST || hb == BIOME_JUNGLE) ? 1.0f : (hb == BIOME_PLAINS || hb == BIOME_SWAMP) ? 0.6f : hb == BIOME_MOUNTAIN || hb == BIOME_SAVANNA ? 0.35f : 0.1f;
            ms.wind = active ? clampf(g_wind * (0.5f + ms.altitude), 0, 1) : 0.0f;
            ms.birds = active ? wooded * clampf(1.0f - night * 1.5f, 0, 1) * (1.0f - danger) : 0.0f;
            ms.insects = active ? (hb == BIOME_SNOW ? 0.0f : wooded) * clampf(night * 1.5f - 0.3f, 0, 1) : 0.0f;
            float wd = 99;
            for (int k = 0; k < 8 && active; k++) {
                float a = k * PI / 4;
                for (float r = 6; r <= 30; r += 12)
                    if (terrainHeight(P.pos.x + std::cos(a) * r, P.pos.z + std::sin(a) * r) < SEA_LEVEL) wd = std::min(wd, r);
            }
            if (P.pos.y < SEA_LEVEL + 1.5f && terrainHeight(P.pos.x, P.pos.z) < SEA_LEVEL) wd = 0;
            ms.water = wd < 99 ? clampf(1.0f - wd / 36.0f, 0, 1) : 0.0f;
        }
        audio::setMusic(ms);

        DL.clear();
        FrameUBO U{};
        LARGE_INTEGER t0, t1; QueryPerformanceCounter(&t0);
        buildScene(night, day, lightDir, U);
        g_menuWheel = 0;  // unused scrolling doesn't pile up
        QueryPerformanceCounter(&t1);
        static double sceneMs = 0; sceneMs += (t1.QuadPart - t0.QuadPart) * 1000.0 / freq.QuadPart;
        if (g_smoke && frame % 300 == 299) { size_t ni = 0; for (auto& v : DL.opaque) ni += v.size(); for (auto& v : DL.blend) ni += v.size(); logf("scene+render avg %.2f ms, instances %zu\n", sceneMs / 300, ni); sceneMs = 0; }
        memcpy(keysPrev, keys, sizeof keys);
        frame++;
        if (g_shotMode && frame == smokeFrames - 1) R.capturePath = shotPath;
        if (g_shotMode) { tod = shotTod >= 0 ? shotTod : tod; }
        if (g_shotMode && g_farm[0].y > -9999 && frame == smokeFrames - 2) {
            auto count = [&](const Piece& p, int item) { int c = 0; for (auto& sl : chests[chestKey(p)]) if (sl.item == item || (item < 0 && sl.item >= 0)) c += sl.count; return c; };
            int saplings = 0;
            for (auto& pc : pieces) if (PIECES[pc.def].shape == SH_SAPLING) saplings++;
            logf("farm test: logs chest %d, placer saplings %d, planted saplings %d, planks chest %d%c", count(g_farm[1], IT_WOOD),
                 count(g_farm[2], -1), saplings, count(g_farm[3], IT_PLANKS), 10);
        }
        if (g_shotMode && g_testWater && frame == smokeFrames - 2) {
            int src = 0, flow = 0;
            for (auto& kv : g_liquid) (kv.second == 8 ? src : flow)++;
            logf("water test: %d sources, %d flowing cells%c", src, flow, 10);
        }
        if (g_shotMode && g_testQuarry.y > -9999 && frame == smokeFrames - 2) {
            Piece qc = g_testQuarry;
            qc.y++;
            int got = 0;
            for (auto& sl : chests[chestKey(qc)]) if (sl.item >= 0) got += sl.count;
            logf("quarry test: chest above holds %d items%c", got, 10);
        }
        if (g_shotMode && g_testMiner.y > -9999 && frame == smokeFrames - 2) {
            v3 f = wallNormal(g_testMiner.rot);
            auto pl = powerLevel.find(chestKey(g_testMiner));
            int out = 0;
            for (auto& sl : chests[chestKey(g_testMiner)]) if (sl.item >= 0) out += sl.count;
            logf("machine test (t=%.1fs): miner power %.2f, block in front %d, miner holds %d\n", gtime, pl != powerLevel.end() ? pl->second : -1.0f,
                 blockAt(g_testMiner.x + (int)f.x, g_testMiner.y, g_testMiner.z + (int)f.z), out);
        }
        static int turretMobs0 = -1;
        if (frame == 10 && strstr(cmdLine, "-turret")) {  // test: a turret fed by a charged battery, with monsters around it
            v3 f = norm(v3{camF.x, 0, camF.z});
            int cx = vfloor(P.pos.x + f.x * 8), cz = vfloor(P.pos.z + f.z * 8);
            int cy = surfaceTop(cx, cz);
            int defT = -1, defB = -1;
            for (int i = 0; i < PIECE_COUNT; i++) { if (PIECES[i].shape == SH_TURRET) defT = i; if (PIECES[i].shape == SH_BATTERY) defB = i; }
            Piece b{}; b.def = (uint8_t)defB; b.x = cx; b.y = cy; b.z = cz;
            Piece t{}; t.def = (uint8_t)defT; t.x = cx + 1; t.y = surfaceTop(cx + 1, cz); t.z = cz;
            t.y = cy;
            pieces.push_back(b); pieces.push_back(t);
            g_battery[chestKey(b)] = BATTERY_CAP;
            for (int k = 0; k < 3; k++) {
                v3 p = pieceOrigin(t) + v3{std::cos(k * 2.1f) * 12.0f, 0, std::sin(k * 2.1f) * 12.0f};
                p.y = terrainHeight(p.x, p.z);
                spawnMob(MOB_BLOB, p, 1.0f);
            }
            turretMobs0 = (int)mobs.size();
        }
        if (strstr(cmdLine, "-turret") && frame == smokeFrames - 2) {
            int alive = 0; float charge = 0;
            for (auto& m : mobs) if (m.alive) alive++;
            for (auto& kv : g_battery) charge = kv.second;
            logf("turret test: %d of %d mobs alive, battery %.0f / %.0f%c", alive, turretMobs0, charge, BATTERY_CAP, 10);
        }
        if (frame == 10 && strstr(cmdLine, "-elamp")) {  // test: a crystal lamp on a charged battery, and a torch beside it to compare
            v3 f = norm(v3{camF.x, 0, camF.z}), rt = norm(v3{-f.z, 0, f.x});
            int cx = vfloor(P.pos.x + f.x * 14), cz = vfloor(P.pos.z + f.z * 14);
            int defL = -1, defB = -1, defT = -1;
            for (int i = 0; i < PIECE_COUNT; i++) { if (PIECES[i].shape == SH_ELAMP) defL = i; if (PIECES[i].shape == SH_BATTERY) defB = i; if (PIECES[i].shape == SH_TORCH) defT = i; }
            Piece b{}; b.def = (uint8_t)defB; b.x = cx; b.z = cz; b.y = surfaceTop(cx, cz);
            Piece l{}; l.def = (uint8_t)defL; l.x = cx; l.z = cz; l.y = b.y + 1;
            int tx = vfloor(P.pos.x + f.x * 6 - rt.x * 6), tz = vfloor(P.pos.z + f.z * 6 - rt.z * 6);
            Piece t{}; t.def = (uint8_t)defT; t.x = tx; t.z = tz; t.y = surfaceTop(tx, tz); t.rot = 4;
            pieces.push_back(b); pieces.push_back(l); pieces.push_back(t);
            g_battery[chestKey(b)] = BATTERY_CAP;
        }
        static int64_t testChestKey = -1;
        if (frame == 10 && strstr(cmdLine, "-storage")) {  // test: battery -> terminal, two crates, an exporter feeding a chest
            v3 f = norm(v3{camF.x, 0, camF.z});
            int cx = vfloor(P.pos.x + f.x * 10), cz = vfloor(P.pos.z + f.z * 10), cy = surfaceTop(cx, cz);
            auto def = [](PieceShape sh) { for (int i = 0; i < PIECE_COUNT; i++) if (PIECES[i].shape == sh) return i; return 0; };
            auto put = [&](PieceShape sh, int dx, int dy, int dz, int rot) { Piece p{}; p.def = (uint8_t)def(sh); p.x = cx + dx; p.y = cy + dy; p.z = cz + dz; p.rot = (uint8_t)rot; pieces.push_back(p); return p; };
            Piece bat = put(SH_BATTERY, -1, 0, 0, 0);
            Piece term = put(SH_TERMINAL, 0, 0, 0, 0);
            Piece c1 = put(SH_CRATE, 1, 0, 0, 0);
            Piece c2 = put(SH_CRATE, 2, 0, 0, 0);
            Piece ex = put(SH_EXPORTER, 1, 1, 0, 0);
            v3 ef = wallNormal(0);
            Piece ch = put(SH_CHEST, 1 + (int)ef.x, 1, (int)ef.z, 0);
            g_battery[chestKey(bat)] = BATTERY_CAP;
            chests[chestKey(ch)] = std::vector<Slot>(CHEST_SLOTS);
            testChestKey = chestKey(ch);
            chests[chestKey(c1)] = std::vector<Slot>(CRATE_SLOTS);
            chests[chestKey(c2)] = std::vector<Slot>(CRATE_SLOTS);
            for (int k = 0; k < 40; k++) chests[chestKey(c1)][k] = Slot{IT_DIRT, 64};
            for (int k = 0; k < 6; k++) chests[chestKey(c2)][k] = Slot{IT_RAW_COPPER, 64};
            chests[chestKey(c2)][6] = Slot{IT_PLANKS, 30}; chests[chestKey(c2)][7] = Slot{IT_RUBY, 5}; chests[chestKey(c2)][8] = Slot{IT_GLASS, 12};
            chests[chestKey(ex)] = std::vector<Slot>(1);
            chests[chestKey(ex)][0] = Slot{IT_RAW_COPPER, 1};
            g_terminalKey = chestKey(term);
            craftN = 3;
            menuOpen = true;
            menuMode = 2;
        }
        if (strstr(cmdLine, "-storage") && frame == smokeFrames - 2 && testChestKey >= 0) {
            int got = 0;
            for (auto& sl : chests[testChestKey]) if (sl.item == IT_RAW_COPPER) got += sl.count;
            logf("storage test: exporter moved %d raw copper into the chest, terminal %s%c", got, terminalPowered(g_terminalKey) ? "powered" : "unpowered", 10);
        }
        if (frame == 10 && strstr(cmdLine, "-wheat")) {  // test: wheat at each growth stage in a row, plus seeds, wheat and bread in hand
            v3 f = norm(v3{camF.x, 0, camF.z}), rt = norm(v3{-f.z, 0, f.x});
            int def = 0;
            for (int i = 0; i < PIECE_COUNT; i++) if (PIECES[i].shape == SH_CROP) def = i;
            for (int k = 0; k < 4; k++) {
                int x = vfloor(P.pos.x + f.x * 6 + rt.x * (k - 1.5f) * 2.2f), z = vfloor(P.pos.z + f.z * 6 + rt.z * (k - 1.5f) * 2.2f);
                Piece c{}; c.def = (uint8_t)def; c.x = x; c.z = z; c.y = surfaceTop(x, z); c.rot = (uint8_t)k;
                W.setBlock(R, x, c.y - 1, z, B_DIRT);
                pieces.push_back(c);
            }
            pack[0] = Slot{IT_WHEAT_SEEDS, 12}; pack[1] = Slot{IT_WHEAT, 9}; pack[2] = Slot{IT_BREAD, 3};
        }
        static int64_t harvChest = -1;
        if (frame == 10 && strstr(cmdLine, "-harvest")) {  // test: battery + harvester, ripe wheat in front, a chest behind
            v3 f = norm(v3{camF.x, 0, camF.z});
            int cx = vfloor(P.pos.x + f.x * 8), cz = vfloor(P.pos.z + f.z * 8), cy = surfaceTop(cx, cz);
            auto def = [](PieceShape sh) { for (int i = 0; i < PIECE_COUNT; i++) if (PIECES[i].shape == sh) return i; return 0; };
            Piece h{}; h.def = (uint8_t)def(SH_HARVESTER); h.x = cx; h.y = cy; h.z = cz; h.rot = 0;
            v3 hf = wallNormal(0);
            Piece b{}; b.def = (uint8_t)def(SH_BATTERY); b.x = cx + 1; b.y = cy; b.z = cz;
            Piece c{}; c.def = (uint8_t)def(SH_CHEST); c.x = cx - (int)hf.x; c.y = cy; c.z = cz - (int)hf.z;
            pieces.push_back(h); pieces.push_back(b); pieces.push_back(c);
            g_battery[chestKey(b)] = BATTERY_CAP;
            chests[chestKey(c)] = std::vector<Slot>(CHEST_SLOTS);
            harvChest = chestKey(c);
            for (int fwd = 1; fwd <= 5; fwd++)
                for (int lat = -2; lat <= 2; lat++) {
                    int x = cx + (int)hf.x * fwd - (int)hf.z * lat, z = cz + (int)hf.z * fwd + (int)hf.x * lat;
                    for (int yy = cy; yy < cy + 4; yy++) W.setBlock(R, x, yy, z, B_AIR);
                    W.setBlock(R, x, cy - 1, z, B_DIRT);
                    if ((fwd + lat) % 2 == 0) { Piece cr{}; cr.def = (uint8_t)def(SH_CROP); cr.x = x; cr.y = cy; cr.z = z; cr.rot = 3; pieces.push_back(cr); }
                }
        }
        if (strstr(cmdLine, "-harvest") && frame == smokeFrames - 2 && harvChest >= 0) {
            int wheat = 0, ripe = 0, young = 0;
            for (auto& sl : chests[harvChest]) if (sl.item == IT_WHEAT) wheat += sl.count;
            for (auto& pc : pieces) if (PIECES[pc.def].shape == SH_CROP) ((pc.rot & 3) == 3 ? ripe : young)++;
            logf("harvest test: %d wheat in the chest behind, %d ripe left, %d replanted%c", wheat, ripe, young, 10);
        }
        if (frame == 10 && strstr(cmdLine, "-fish")) {  // test: a little pond in front, rod in hand, bobber cast into it
            v3 f = norm(v3{camF.x, 0, camF.z});
            int cx = vfloor(P.pos.x + f.x * 7), cz = vfloor(P.pos.z + f.z * 7), cy = surfaceTop(cx, cz);
            for (int dz = -1; dz <= 1; dz++)
                for (int dx = -1; dx <= 1; dx++) { W.setBlock(R, cx + dx, cy - 1, cz + dz, B_AIR); setLiquid(cx + dx, cy - 1, cz + dz, 8); }
            for (int k = 0; k < HOTBAR; k++) pack[k] = Slot{(int16_t)(ID_TOOL + T_ROD), 1};  // the smoke test cycles slots
            slot = 0;
            g_bobber = Bobber{};
            g_bobber.active = true;
            g_bobber.p = v3{(cx + 0.5f) * VOX, cy * VOX + 1.0f, (cz + 0.5f) * VOX};
        }
        if (strstr(cmdLine, "-fish") && frame == smokeFrames - 2)
            logf("fish test: bobber %s, in water %d, bites %d, at %.1f %.1f %.1f liquid %d%c", g_bobber.active ? "out" : "gone", (int)g_bobber.inWater, g_bitesSeen, g_bobber.p.x, g_bobber.p.y, g_bobber.p.z, liquidAt(vfloor(g_bobber.p.x), vfloor(g_bobber.p.y), vfloor(g_bobber.p.z)), 10);
        static int64_t fisherChest = -1;
        if (frame == 10 && strstr(cmdLine, "-fisher")) {  // test: battery + fishing machine facing a 3x3 pond 2 deep, chest behind
            v3 f = norm(v3{camF.x, 0, camF.z});
            int cx = vfloor(P.pos.x + f.x * 8), cz = vfloor(P.pos.z + f.z * 8), cy = surfaceTop(cx, cz);
            auto def = [](PieceShape sh) { for (int i = 0; i < PIECE_COUNT; i++) if (PIECES[i].shape == sh) return i; return 0; };
            v3 hf = wallNormal(0);
            Piece m{}; m.def = (uint8_t)def(SH_FISHER); m.x = cx; m.y = cy; m.z = cz;
            Piece b{}; b.def = (uint8_t)def(SH_BATTERY); b.x = cx + (int)hf.z; b.y = cy; b.z = cz + (int)hf.x;
            Piece c{}; c.def = (uint8_t)def(SH_CHEST); c.x = cx - (int)hf.x; c.y = cy; c.z = cz - (int)hf.z;
            pieces.push_back(m); pieces.push_back(b); pieces.push_back(c);
            g_battery[chestKey(b)] = BATTERY_CAP;
            chests[chestKey(c)] = std::vector<Slot>(CHEST_SLOTS);
            fisherChest = chestKey(c);
            for (int fwd = 1; fwd <= 3; fwd++)
                for (int lat = -1; lat <= 1; lat++)
                    for (int dy = -1; dy <= 0; dy++) {
                        int x = cx + (int)hf.x * fwd - (int)hf.z * lat, z = cz + (int)hf.z * fwd + (int)hf.x * lat;
                        W.setBlock(R, x, cy + dy, z, B_AIR);
                        setLiquid(x, cy + dy, z, 8);
                    }
        }
        if (strstr(cmdLine, "-fisher") && frame == smokeFrames - 2 && fisherChest >= 0) {
            int n = 0;
            for (auto& sl : chests[fisherChest]) if (sl.item >= 0) n += sl.count;
            logf("fisher test: %d catches in the chest after %.0f s%c", n, gtime, 10);
        }
        static v3 swimStart{0, 0, 0};
        if (strstr(cmdLine, "-swimout")) {  // test: stand in a 5x5 pool, 2 deep, and hold W toward the bank
            if (frame == 10) {
                int cx = vfloor(P.pos.x), cz = vfloor(P.pos.z), cy = surfaceTop(cx, cz);
                for (int dz = -2; dz <= 2; dz++)
                    for (int dx = -2; dx <= 2; dx++)
                        for (int dy = -2; dy <= -1; dy++) { W.setBlock(R, cx + dx, cy + dy, cz + dz, B_AIR); setLiquid(cx + dx, cy + dy, cz + dz, 8); }
                P.pos = v3{(cx + 0.5f) * VOX, (cy - 2) * VOX + 0.05f, (cz + 0.5f) * VOX};
                P.vel = {0, 0, 0};
                P.yaw = PI * 0.5f;  // face +x
                swimStart = P.pos;
            }
            if (frame > 10) keys['W'] = 1;
            if (frame == smokeFrames - 2)
                logf("swimout test: moved %.1f sideways, %.1f up, in water %d, on ground %d%c", P.pos.x - swimStart.x, P.pos.y - swimStart.y, (int)P.inWater, (int)P.onGround, 10);
        }
        static int bpTestBuilder = -1;
        if (frame == 10 && strstr(cmdLine, "-bptest")) {  // test: record a small layout with a builder inside, then build it elsewhere
            auto def = [](PieceShape sh) { for (int i = 0; i < PIECE_COUNT; i++) if (PIECES[i].shape == sh) return i; return 0; };
            auto put = [&](PieceShape sh, int x, int y, int z, int rot) { Piece p{}; p.def = (uint8_t)def(sh); p.x = x; p.y = y; p.z = z; p.rot = (uint8_t)rot; pieces.push_back(p); if (machineSlots(sh)) chests[chestKey(p)] = std::vector<Slot>(machineSlots(sh)); return (int)pieces.size() - 1; };
            int x0 = vfloor(P.pos.x) + 6, z0 = vfloor(P.pos.z) - 2, y0 = surfaceTop(x0, z0) + 3;  // a floating test box (air around)
            for (int dz = 0; dz <= 4; dz++) for (int dx = 0; dx <= 4; dx++) for (int dy = 0; dy <= 3; dy++) W.setBlock(R, x0 + dx, y0 + dy, z0 + dz, B_AIR);
            for (int dz = 1; dz <= 3; dz++) for (int dx = 1; dx <= 3; dx++) W.setBlock(R, x0 + dx, y0, z0 + dz, B_PLANKS);
            put(SH_LAMP, x0 + 1, y0 + 1, z0 + 1, 0);
            put(SH_BUILDER, x0 + 3, y0 + 1, z0 + 3, 2);  // an empty builder inside = "this same blueprint"
            int ca = put(SH_BPCORNER, x0, y0, z0, 0);
            put(SH_BPCORNER, x0 + 4, y0 + 2, z0 + 4, 0);
            captureBlueprint(ca);
            int bp = ID_BLUEPRINT + (int)g_blueprints.size() - 1;
            // the builder elsewhere: facing +z (rot 2), chest of supplies behind, a battery beside
            int bx = x0 - 14, bz = z0, by = surfaceTop(bx, bz);
            for (int dz = 1; dz <= 6; dz++) for (int dx = -3; dx <= 3; dx++) for (int dy = 0; dy <= 4; dy++) W.setBlock(R, bx + dx, by + dy, bz + dz, B_AIR);
            bpTestBuilder = put(SH_BUILDER, bx, by, bz, 2);
            chests[chestKey(pieces[bpTestBuilder])][0] = Slot{(int16_t)bp, 1};
            put(SH_BATTERY, bx + 1, by, bz, 0);
            g_battery[chestKey(pieces.back())] = BATTERY_CAP;
            int ch = put(SH_CHEST, bx, by, bz - 1, 0);
            auto& c = chests[chestKey(pieces[ch])];
            c.assign(CHEST_SLOTS, Slot{});
            c[0] = Slot{IT_PLANKS, 64}; c[1] = Slot{(int16_t)(ID_PIECE + def(SH_LAMP)), 4}; c[2] = Slot{(int16_t)(ID_PIECE + def(SH_BUILDER)), 4};
        }
        if (strstr(cmdLine, "-bptest") && frame == smokeFrames - 2 && bpTestBuilder >= 0) {
            int lamps = 0, builders = 0, withBp = 0;
            for (auto& pc : pieces) {
                if (PIECES[pc.def].shape == SH_LAMP) lamps++;
                if (PIECES[pc.def].shape == SH_BUILDER) { builders++; auto c = chests.find(chestKey(pc)); if (c != chests.end() && !c->second.empty() && isBlueprintItem(c->second[0].item)) withBp++; }
            }
            int planks = 0;
            Piece b = pieces[bpTestBuilder];
            for (int dz = 1; dz <= 6; dz++) for (int dx = -3; dx <= 3; dx++) for (int dy = 0; dy <= 3; dy++) planks += blockAt(b.x + dx, b.y + dy, b.z + dz) == B_PLANKS;
            logf("blueprint test: %zu blueprints, built %d planks; lamps %d, builders %d (%d holding a blueprint)%c", g_blueprints.size(), planks, lamps, builders, withBp, 10);
        }
        static int64_t mtCol = -1, mtCon = -1, mtClr = -1;
        static int mtConX = 0, mtConY = 0, mtConZ = 0, mtClrX = 0, mtClrY = 0, mtClrZ = 0;
        if (frame == 10 && strstr(cmdLine, "-selfmach")) {  // test: collector, constructor and clearing machine, each on a battery with a chest behind
            auto def = [](PieceShape sh) { for (int i = 0; i < PIECE_COUNT; i++) if (PIECES[i].shape == sh) return i; return 0; };
            auto put = [&](PieceShape sh, int x, int y, int z, int rot) { Piece p{}; p.def = (uint8_t)def(sh); p.x = x; p.y = y; p.z = z; p.rot = (uint8_t)rot; pieces.push_back(p); if (machineSlots(sh)) chests[chestKey(p)] = std::vector<Slot>(machineSlots(sh)); if (sh == SH_CHEST) chests[chestKey(p)] = std::vector<Slot>(CHEST_SLOTS); return p; };
            int x = vfloor(P.pos.x) + 4, z = vfloor(P.pos.z) - 8;
            for (int k = 0; k < 3; k++, x += 8) {
                int y = surfaceTop(x, z);
                PieceShape sh = k == 0 ? SH_COLLECTOR : k == 1 ? SH_CONSTRUCTOR : SH_CLEARER;
                Piece m = put(sh, x, y, z, 2);  // facing +z
                Piece b = put(SH_BATTERY, x + 1, y, z, 0);
                g_battery[chestKey(b)] = BATTERY_CAP;
                Piece c = put(SH_CHEST, x, y, z - 1, 0);
                if (k == 0) { mtCol = chestKey(c); for (int d = 0; d < 6; d++) dropItem(v3{(x + 0.5f + d % 3) * VOX, (y + 1.0f) * VOX, (z + 3.0f + d / 3) * VOX}, IT_COBBLE, 3); }
                if (k == 1) { mtCon = chestKey(c); chests[chestKey(c)][0] = Slot{IT_COBBLE, 10}; mtConX = x; mtConY = y; mtConZ = z + 1; W.setBlock(R, x, y, z + 1, B_AIR); }
                if (k == 2) {
                    mtClr = chestKey(c); mtClrX = x; mtClrY = y; mtClrZ = z;
                    for (int fwd = 1; fwd <= 5; fwd++) for (int lat = -2; lat <= 2; lat++) for (int dy = 0; dy < 3; dy++) W.setBlock(R, x + lat, y + dy, z + fwd, dy == 2 ? B_LEAVES : B_LOG);
                }
            }
        }
        if (strstr(cmdLine, "-selfmach") && frame == smokeFrames - 2) {
            int col = 0, clr = 0, left = 0;
            for (auto& sl : chests[mtCol]) if (sl.item >= 0) col += sl.count;
            for (auto& sl : chests[mtClr]) if (sl.item >= 0) clr += sl.count;
            for (int fwd = 1; fwd <= 5; fwd++) for (int lat = -2; lat <= 2; lat++) for (int dy = 0; dy < 3; dy++) left += blockAt(mtClrX + lat, mtClrY + dy, mtClrZ + fwd) != B_AIR;
            logf("self-machines test: collector gathered %d, constructor placed %s, clearer took %d items with %d of 75 blocks left%c", col,
                 blockAt(mtConX, mtConY, mtConZ) == B_COBBLE ? "cobble" : "nothing", clr, left, 10);
        }
        static int sdX = 0, sdY = 0, sdZ = 0;
        if (frame == 10 && strstr(cmdLine, "-seadrain")) {  // test: wall off a patch of sea, pump it dry, and stand at its edge
            const int ys = (int)std::floor(SEA_LEVEL / VOX + 0.001f) - 1;
            int fx = 0, fz = 0, best = 1 << 30;
            int px = vfloor(P.pos.x), pz = vfloor(P.pos.z);
            for (int r = 0; r < 160 && best == (1 << 30); r += 2)
                for (int k = 0; k < 64; k++) {
                    float a = k * 2 * PI / 64;
                    int x = px + (int)(std::cos(a) * r), z = pz + (int)(std::sin(a) * r);
                    bool ok = true;
                    for (int dz = -3; dz <= 3 && ok; dz++) for (int dx = -3; dx <= 3 && ok; dx++) ok = isSeaWater(x + dx, ys, z + dz);
                    if (ok) { fx = x; fz = z; best = r; break; }
                }
            sdX = fx; sdY = ys; sdZ = fz;
            int floorY = ys;
            while (floorY > ys - 40 && isSeaWater(fx, floorY - 1, fz)) floorY--;
            for (int y = floorY; y <= ys + 1; y++)
                for (int dz = -2; dz <= 2; dz++)
                    for (int dx = -2; dx <= 2; dx++) {
                        bool ring = std::abs(dx) == 2 || std::abs(dz) == 2;
                        if (ring) { if (y <= ys) W.setBlock(R, fx + dx, y, fz + dz, B_COBBLE); }
                        else setLiquid(fx + dx, y, fz + dz, 0);
                    }
            P.pos = v3{(fx + 0.5f) * VOX, (ys + 1) * VOX + 0.01f, (fz - 2 + 0.5f) * VOX};
            logf("seadrain: patch at %d %d, %d deep%c", fx, fz, ys - floorY + 1, 10);
        }
        if (strstr(cmdLine, "-seadrain") && frame == smokeFrames - 2)
            logf("seadrain test: centre water %d, beside the wall outside %d%c", liquidAt(sdX, sdY, sdZ), liquidAt(sdX + 3, sdY, sdZ), 10);
        static int fireX = 0, fireY = 0, fireZ = 0, tntX = 0, tntY = 0, tntZ = 0;
        if (frame == 10 && strstr(cmdLine, "-firetest")) {  // test: a little plank-and-log hut set alight, and a TNT block lit in a stone bed
            int x0 = vfloor(P.pos.x) + 5, z0 = vfloor(P.pos.z) - 2, y0 = surfaceTop(x0, z0);
            fireX = x0; fireY = y0; fireZ = z0;
            for (int dz = 0; dz < 4; dz++)
                for (int dx = 0; dx < 4; dx++)
                    for (int dy = 0; dy < 3; dy++) {
                        bool wall = dx == 0 || dx == 3 || dz == 0 || dz == 3;
                        W.setBlock(R, x0 + dx, y0 + dy, z0 + dz, dy == 2 ? B_LEAVES : wall ? ((dx + dz) % 3 == 0 ? B_LOG : B_PLANKS) : B_AIR);
                    }
            ignite(x0 + 1, y0, z0 + 1);
            ignite(x0 + 2, y0 + 1, z0 + 2);
            tntX = x0 - 6; tntZ = z0; tntY = surfaceTop(tntX, tntZ);
            for (int dz = -3; dz <= 3; dz++) for (int dx = -3; dx <= 3; dx++) for (int dy = -3; dy <= 0; dy++) W.setBlock(R, tntX + dx, tntY + dy, tntZ + dz, B_STONE);
            W.setBlock(R, tntX, tntY, tntZ, B_TNT);
            primeTnt(tntX, tntY, tntZ, 2.0f);
        }
        if (strstr(cmdLine, "-firetest") && frame == smokeFrames - 2) {
            int wood = 0, smoked = 0, stoneGone = 0, ash = 0;
            for (int dz = 0; dz < 4; dz++) for (int dx = 0; dx < 4; dx++) for (int dy = 0; dy < 3; dy++) {
                uint8_t b = blockAt(fireX + dx, fireY + dy, fireZ + dz);
                wood += isFlammableBlock(b) && b != B_SMOKED_WOOD;
                smoked += b == B_SMOKED_WOOD;
            }
            for (int dz = -3; dz <= 3; dz++) for (int dx = -3; dx <= 3; dx++) for (int dy = -3; dy <= 0; dy++) stoneGone += blockAt(tntX + dx, tntY + dy, tntZ + dz) == B_AIR;
            for (auto& d : drops) if (d.item == IT_ASH) ash += d.count;
            logf("fire test: %d flammable left, %d smoked wood, %d ash dropped, %zu fires burning; TNT blew out %d blocks%c", wood, smoked, ash, g_fireCount(), stoneGone, 10);
        }
        if (frame == 10 && strstr(cmdLine, "-lavalake")) {  // test: stand in a cave above a lava lake
            bool found = false;
            int px = vfloor(P.pos.x), pz = vfloor(P.pos.z);
            for (int r = 0; r < 400 && !found; r += 3)
                for (int k = 0; k < 48 && !found; k++) {
                    float a = k * 2 * PI / 48;
                    int x = px + (int)(std::cos(a) * r), z = pz + (int)(std::sin(a) * r);
                    for (int y = -26; y > -70 && !found; y--)
                        if (lavaNatural(x, y, z) && !lavaNatural(x, y + 1, z) && !solidAt(x, y + 1, z) && !solidAt(x, y + 2, z) && !solidAt(x, y + 3, z)) {
                            P.pos = v3{(x + 0.5f) * VOX, (y + 1) * VOX + 2.0f, (z + 0.5f) * VOX};
                            logf("lava lake found at %d %d %d (r %d)%c", x, y, z, r, 10);
                            found = true;
                        }
                }
            if (!found) logf("no lava lake found%c", 10);
            else { Chunk* ch = W.chunkAt(P.pos.x, P.pos.z); logf("chunk lod %d, lava runs %zu, lavaAt %d%c", ch ? ch->lod : -9, ch ? ch->lavaRuns.size() / 4 : 0, lavaAt(vfloor(P.pos.x), vfloor(P.pos.y) - 2, vfloor(P.pos.z)), 10); }
        }
        if (frame == 10 && strstr(cmdLine, "-critters")) testCritters();
        if (frame == 10 && strstr(cmdLine, "-mobs")) {  // test: one of every creature in a row in front of the camera
            v3 f = norm(v3{camF.x, 0, camF.z}), rt = norm(v3{-f.z, 0, f.x});
            for (int k = 0; k < MOB_COUNT; k++) {
                v3 p = P.pos + f * 9.0f + rt * ((k - 3.5f) * 3.2f);
                p.y = terrainHeight(p.x, p.z);
                Mob& mb = spawnMob(k, p, 1.0f);
                mb.yaw = std::atan2(-f.x, f.z) + PI;
            }
        }
        if (frame == 20 && strstr(cmdLine, "-fell")) {  // test: topple the nearest tree in front of the camera
            float best = 1e9f;
            int cell[3] = {0, 0, 0};
            for (auto& kv : W.chunks)
                for (auto& t : kv.second.trees) {
                    v3 d = t.pos - P.pos;
                    if (dot(norm(v3{d.x, 0, d.z}), v3{camF.x, 0, camF.z}) < 0.8f) continue;
                    float L = len(d);
                    if (L < best) { best = L; cell[0] = vfloor(t.pos.x); cell[1] = (int)std::lround(t.pos.y / VOX); cell[2] = vfloor(t.pos.z); }
                }
            if (best < 1e8f) logf("fell test: %d\n", fellTreeAt(cell[0], cell[1], cell[2]));
        }
        if (frame > 120 && strstr(cmdLine, "-run")) {  // test: race across the land to load chunks fast
            P.pos.x += 30.0f * dt;
            P.pos.y = std::max(P.pos.y, terrainHeight(P.pos.x, P.pos.z) + 0.1f);
        }
        if (frame == 100 && strstr(cmdLine, "-perf")) {  // test: time the usual stutter suspects
            LARGE_INTEGER a, b;
            auto ms = [&]() { return (b.QuadPart - a.QuadPart) * 1000.0 / freq.QuadPart; };
            int bx = vfloor(P.pos.x), bz = vfloor(P.pos.z), by = (int)std::floor(P.pos.y / VOX) - 1;
            QueryPerformanceCounter(&a); W.setBlock(R, bx + 3, by, bz + 3, B_AIR); QueryPerformanceCounter(&b);
            logf("perf: one block edit %.2f ms%c", ms(), 10);
            QueryPerformanceCounter(&a); saveGame(); QueryPerformanceCounter(&b);
            logf("perf: saveGame %.2f ms%c", ms(), 10);
            auto& c0 = W.chunks.begin()->second;
            QueryPerformanceCounter(&a); W.remesh(R, c0, 0); QueryPerformanceCounter(&b);
            logf("perf: remesh lod0 %.2f ms%c", ms(), 10);
            QueryPerformanceCounter(&a); W.remesh(R, c0, 3); QueryPerformanceCounter(&b);
            logf("perf: remesh lod3 %.2f ms%c", ms(), 10);
            QueryPerformanceCounter(&a); W.remesh(R, c0, 1); QueryPerformanceCounter(&b);
            logf("perf: remesh lod1 %.2f ms%c", ms(), 10);
        }
        if (g_smoke && !g_shotMode && frame == 30) {
            // Self-test: place a door right in front of the camera and toggle it.
            v3 f = eye + camF * 1.5f;
            Piece d{};
            for (int i = 0; i < PIECE_COUNT; i++) if (PIECES[i].shape == SH_DOOR) { d.def = (uint8_t)i; break; }
            d.x = (int)std::floor(f.x / CELL); d.y = (int)std::floor((f.y - 1.0f) / CELL); d.z = (int)std::floor(f.z / CELL);
            d.rot = 0;
            pieces.push_back(d);
            bool a1 = toggleDoorAimed(), o1 = pieces.back().open;
            bool a2 = toggleDoorAimed(), o2 = pieces.back().open;
            logf("door self-test: toggle1=%d open=%d toggle2=%d open=%d\n", a1, o1, a2, o2);
            pieces.pop_back();
        }
        if (g_smoke && !g_shotMode && frame == 40) {
            // Self-test: the pottery stations in front of the camera (they stay, so they get drawn), and one
            // pot through study, rack, kiln and the water test using the game's own backpack.
            v3 f{std::sin(P.yaw), 0, -std::cos(P.yaw)}, rt{std::cos(P.yaw), 0, std::sin(P.yaw)};
            int placed = 0;
            for (int i = 0, k = 0; i < PIECE_COUNT; i++) {
                if (!potteryStationShape(PIECES[i].shape) && PIECES[i].shape != SH_PILE) continue;
                v3 at = P.pos + f * 9.0f + rt * (float)((k++ - 2) * 3);
                Piece pc{};
                pc.def = (uint8_t)i;
                pc.x = (int)std::floor(at.x / CELL); pc.z = (int)std::floor(at.z / CELL);
                pc.y = surfaceTop(pc.x, pc.z);
                pc.rot = 2;
                if (pieceAtCell(pc.x, pc.y, pc.z) >= 0) continue;
                pieces.push_back(pc);
                placed++;
                if (PIECES[i].shape == SH_PILE) chests[chestKey(pc)] = std::vector<Slot>{Slot{(int16_t)IT_CLAY, 2}};
                if (PIECES[i].shape == SH_RACK) { auto& r = g_pot.racks[chestKey(pc)]; pot::rackPut(r, IT_POT_WET); pot::rackPut(r, IT_POT_LEATHER); pot::rackPut(r, IT_POT_DRY); }
                if (PIECES[i].shape == SH_KILN) { auto& kl = g_pot.kilns[chestKey(pc)]; pot::kilnLoad(kl, IT_POT_DRY); kl.fuel = Slot{(int16_t)IT_WOOD, 2}; pot::kilnStart(kl); }
            }
            int clay0 = inv[IT_CLAY];
            packAdd(IT_CLAY, 3);
            std::vector<Slot> table(pot::TABLE_SLOTS);
            int nb = newNotebookItem();
            table[0] = Slot{(int16_t)nb, 1};
            table[1] = Slot{(int16_t)IT_CLAY, 1};
            pot::Result st = pot::study(table, g_pot, potInv());
            pot::Result sh = pot::shapePots(potInv(), 1, false);
            pot::Kiln k;
            pot::kilnLoad(k, IT_POT_DRY);
            k.fuel = Slot{(int16_t)IT_WOOD, 1};
            pot::kilnStart(k);
            pot::kilnTick(k, pot::T.steady, g_pot.trials);
            int got = pot::kilnTakeAll(k, potInv());
            pot::Result wt = pot::waterTest(g_pot, docOfItem(nb));
            (void)wt;
            logf("pottery self-test: %d stations placed, study=%d shape=%d fired=%d intact=%d method=%d clay %d->%d\n", placed, st.ok, sh.ok, got,
                 inv[IT_POT], docOfItem(nb) && pot::docHasMethod(*docOfItem(nb)), clay0, inv[IT_CLAY]);
        }
        if (g_smoke && frame >= smokeFrames) {
            logf("smoke test ok: %d frames, %.1f fps, %zu chunks, %zu mobs, %zu pieces, boss %d\n", frame, g_fps, W.chunks.size(), mobs.size(), pieces.size(), boss.active ? boss.kind : -1);
            g_running = false;
        }
    }
    if (!g_smoke) saveGame();
    setCapture(false);
    audio::shutdown();
    R.shutdown();
    return 0;
}

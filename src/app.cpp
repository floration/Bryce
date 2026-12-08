// Bryce (rebuilt): window, input, the main loop and the frame. Raw Win32 + Vulkan.
#include "bryce.h"
#include "content.h"
#include <algorithm>
#include <exception>
#include <cstdio>
#include <cstring>

void computeSky(FrameUBO& U, v3 sunDir, v3 moonDir, float night, float camY, double time);

Renderer R;
DrawLists DL;
VoxelWorld W;
double g_time = 0;
float g_tod = 0.3f;
dv3 g_eye;
v3 g_fwd{0, 0, -1};
int g_orgX = 0, g_orgZ = 0;
m4 g_VP;
bool g_smoke = false;
bool g_dev = false;
float g_bright = 1.0f, g_uiMul = 1.0f;
bool g_invertY = false;
float g_textMul = 1.0f;
int g_cbFilter = 0;           // (Access) colour filter: 0 off, 1 red-weak, 2 green-weak, 3 blue-weak
float g_cbStrength = 1.0f;
bool g_safeColours = false;   // (Access) the interface's good/bad colours as blue/orange with marks, not green/red
bool g_subtitles = false;
int g_bind[BIND_N] = {'W', 'S', 'A', 'D', VK_SPACE, VK_SHIFT, 'C', 'E', 'Q', 'J', 'M', 'H'};
const char* const BIND_NAME[BIND_N] = {"forward", "back", "left", "right", "jump", "sprint", "crouch", "pack", "drop", "guide", "map", "goals"};
const char* const BIND_LABEL[BIND_N] = {TRN("Forward"), TRN("Back"), TRN("Left"), TRN("Right"), TRN("Jump / swim up"), TRN("Sprint"), TRN("Crouch"), TRN("Pack and crafting"), TRN("Drop one"), TRN("Field guide"), TRN("Map"), TRN("Show goals")};
int g_lastKey = -1;
std::string keyName(int vk) {
    switch (vk) {
    case VK_SPACE: return "Space"; case VK_SHIFT: return "Shift"; case VK_CONTROL: return "Ctrl"; case VK_MENU: return "Alt";
    case VK_TAB: return "Tab"; case VK_RETURN: return "Enter"; case VK_BACK: return "Backspace"; case VK_CAPITAL: return "Caps Lock";
    case VK_UP: return "Up"; case VK_DOWN: return "Down"; case VK_LEFT: return "Left"; case VK_RIGHT: return "Right";
    }
    if ((vk >= 'A' && vk <= 'Z') || (vk >= '0' && vk <= '9')) return std::string(1, (char)vk);
    char b[64] = {};
    UINT sc = MapVirtualKeyA((UINT)vk, MAPVK_VK_TO_VSC);
    if (sc && GetKeyNameTextA((LONG)(sc << 16), b, sizeof b) > 0) return b;
    snprintf(b, sizeof b, "Key %d", vk);
    return b;
}
std::string g_dir;
int g_viewChunks = 32;  // full-detail chunks; distant terrain beyond (lod.cpp)
float g_fps = 60;
bool g_wantResume = false, g_wantQuit = false, g_wantTitle = false, g_wantFullscreen = false;
std::string g_typed;

static HWND g_hwnd;
static bool g_running = true, g_captured = false, g_fullscreen = false;
static bool keys[256], keysPrev[256];
static bool mouseL = false, mouseR = false, mouseRPrev = false;
bool g_mouseHeld = false, g_settingsDirty = false;
float g_fov = 90, g_sens = 1;
static float mdx = 0, mdy = 0;
static int wheel = 0;
static WINDOWPLACEMENT g_wpPrev{sizeof(WINDOWPLACEMENT)};
bool isFullscreen() { return g_fullscreen; }
static const float DAY_LEN = surv::DAY_LEN;  // a full world day is 24 real minutes (sunrise and sunset move with the season: survival.cpp)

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
    if (c) { clipToWindow(); while (ShowCursor(FALSE) >= 0) {} }
    else { ClipCursor(nullptr); while (ShowCursor(TRUE) < 0) {} }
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

static LRESULT CALLBACK wndProc(HWND hw, UINT m, WPARAM wp, LPARAM lp) {
    switch (m) {
    case WM_INPUT: {
        RAWINPUT ri;
        UINT sz = sizeof(ri);
        if (GetRawInputData((HRAWINPUT)lp, RID_INPUT, &ri, &sz, sizeof(RAWINPUTHEADER)) != (UINT)-1 && ri.header.dwType == RIM_TYPEMOUSE &&
            !(ri.data.mouse.usFlags & MOUSE_MOVE_ABSOLUTE)) {
            mdx += (float)ri.data.mouse.lLastX;
            mdy += (float)ri.data.mouse.lLastY;
            if (std::abs(ri.data.mouse.lLastX) + std::abs(ri.data.mouse.lLastY) > 2) g_padActive = false;  // (prompts name keys again)
        }
        break;
    }
    case WM_KEYDOWN: case WM_SYSKEYDOWN:
        if (wp < 256) { if (!keys[wp]) g_lastKey = (int)wp; keys[wp] = true; }
        g_padActive = false;
        if (m == WM_SYSKEYDOWN && wp == VK_F4) break;
        return 0;
    case WM_CHAR:  // (text fields on the title screen)
        if (wp < 128 && g_typed.size() < 64) g_typed += (char)wp;
        return 0;
    case WM_KEYUP: case WM_SYSKEYUP:
        if (wp < 256) keys[wp] = false;
        return 0;
    case WM_MOUSEMOVE:
        g_mouseX = (float)(short)LOWORD(lp);
        g_mouseY = (float)(short)HIWORD(lp);
        return 0;
    case WM_LBUTTONDOWN:
        g_mouseHeld = true;
        g_padActive = false;
        if (g_screen != SCR_NONE) g_click = true;
        else if (!g_captured) setCapture(true);
        else mouseL = true;
        return 0;
    case WM_LBUTTONUP: mouseL = false; g_mouseHeld = false; return 0;
    case WM_RBUTTONDOWN:
        if (g_screen != SCR_NONE) g_rclick = true;
        else if (g_captured) mouseR = true;
        return 0;
    case WM_RBUTTONUP: mouseR = false; return 0;
    case WM_MOUSEWHEEL:
        if (g_screen != SCR_NONE) g_wheelMenu += GET_WHEEL_DELTA_WPARAM(wp) / WHEEL_DELTA;
        else wheel += GET_WHEEL_DELTA_WPARAM(wp) / WHEEL_DELTA;
        return 0;
    case WM_SIZE:
        R.requestResize();
        if (g_captured) clipToWindow();
        return 0;
    case WM_ACTIVATE:
        if (LOWORD(wp) == WA_INACTIVE) { setCapture(false); memset(keys, 0, sizeof keys); if (g_screen == SCR_NONE && !g_smoke) g_screen = SCR_PAUSE; }
        return 0;
    case WM_CLOSE: g_running = false; return 0;
    }
    return DefWindowProcA(hw, m, wp, lp);
}

// ---------------- settings ----------------
static void loadSettings() {
    FILE* f = fopen((g_dir + "settings.ini").c_str(), "r");
    if (!f) return;
    char line[128];
    while (fgets(line, sizeof line, f)) {
        int v;
        if (sscanf(line, "view_chunks = %d", &v) == 1) g_viewChunks = std::max(4, std::min(32, v));
        if (sscanf(line, "vsync = %d", &v) == 1) R.vsync = v != 0;
        // (spectator is not kept: every start and every new world is on foot; F6 flies)
        float fv;
        if (sscanf(line, "fov = %f", &fv) == 1) g_fov = clampf(fv, 50, 130);
        if (sscanf(line, "sensitivity = %f", &fv) == 1) g_sens = clampf(fv, 0.1f, 4);
        if (sscanf(line, "volume = %f", &fv) == 1) g_volume = clampf(fv, 0, 1);
        if (sscanf(line, "effects_volume = %f", &fv) == 1) g_fxVol = clampf(fv, 0, 1);
        if (sscanf(line, "ambient_volume = %f", &fv) == 1) g_ambVol = clampf(fv, 0, 1);
        if (sscanf(line, "brightness = %f", &fv) == 1) g_bright = clampf(fv, 0.6f, 1.6f);
        if (sscanf(line, "ui_scale = %f", &fv) == 1) g_uiMul = clampf(fv, 0.75f, 1.5f);
        if (sscanf(line, "invert_mouse = %d", &v) == 1) g_invertY = v != 0;
        if (sscanf(line, "music_volume = %f", &fv) == 1) g_musicVol = clampf(fv, 0, 1);
        if (sscanf(line, "text_size = %f", &fv) == 1) g_textMul = clampf(fv, 1.0f, 1.4f);
        if (sscanf(line, "subtitles = %d", &v) == 1) g_subtitles = v != 0;
        if (sscanf(line, "colour_filter = %d", &v) == 1) g_cbFilter = std::max(0, std::min(3, v));
        if (sscanf(line, "colour_filter_strength = %f", &fv) == 1) g_cbStrength = clampf(fv, 0, 1);
        if (sscanf(line, "safe_colours = %d", &v) == 1) g_safeColours = v != 0;
        char lc[32];
        if (sscanf(line, "language = %31s", lc) == 1) g_lang = lc;
        for (int i = 0; i < BIND_N; i++) {
            char k[48];
            snprintf(k, sizeof k, "key_%s = %%d", BIND_NAME[i]);
            if (sscanf(line, k, &v) == 1 && v > 0 && v < 256) g_bind[i] = v;
        }
        for (int i = 0; i < PA_N; i++) {
            char k[48];
            snprintf(k, sizeof k, "pad_%s = %%d", PAD_ACT_NAME[i]);
            if (sscanf(line, k, &v) == 1 && v >= 0 && v < PB_N) g_padBind[i] = v;
        }
        if (sscanf(line, "pad_look = %f", &fv) == 1) g_padSens = clampf(fv, 0.2f, 3);
        if (sscanf(line, "pad_invert = %d", &v) == 1) g_padInvert = v != 0;
        if (sscanf(line, "pad_vibration = %d", &v) == 1) g_padVibe = v != 0;
        // keys from the earlier Bryce settings file
        if (sscanf(line, "sens = %f", &fv) == 1) g_sens = clampf(fv, 0.1f, 4);
    }
    fclose(f);
}
static void saveSettings() {
    FILE* f = fopen((g_dir + "settings.ini").c_str(), "w");
    if (!f) return;
    fprintf(f, "view_chunks = %d\nvsync = %d\nfov = %.0f\nsensitivity = %.2f\nvolume = %.2f\n", g_viewChunks, R.vsync ? 1 : 0, g_fov, g_sens, g_volume);
    fprintf(f, "effects_volume = %.2f\nambient_volume = %.2f\nbrightness = %.2f\nui_scale = %.2f\ninvert_mouse = %d\n", g_fxVol, g_ambVol, g_bright, g_uiMul, g_invertY ? 1 : 0);
    fprintf(f, "music_volume = %.2f\ntext_size = %.2f\nsubtitles = %d\n", g_musicVol, g_textMul, g_subtitles ? 1 : 0);
    fprintf(f, "colour_filter = %d\ncolour_filter_strength = %.2f\nsafe_colours = %d\nlanguage = %s\n", g_cbFilter, g_cbStrength, g_safeColours ? 1 : 0, g_lang.c_str());
    for (int i = 0; i < BIND_N; i++) fprintf(f, "key_%s = %d\n", BIND_NAME[i], g_bind[i]);
    for (int i = 0; i < PA_N; i++) fprintf(f, "pad_%s = %d\n", PAD_ACT_NAME[i], g_padBind[i]);
    fprintf(f, "pad_look = %.2f\npad_invert = %d\npad_vibration = %d\n", g_padSens, g_padInvert ? 1 : 0, g_padVibe ? 1 : 0);
    fclose(f);
}

// ---------------- the smoke self-test: the pottery loop through the game's own functions ----------------
static void smokeSelfTest() {
    dv3 sp = PL.pos;
    int bx = (int)std::floor(sp.x) + 2, bz = (int)std::floor(sp.z);
    int placed = 0;
    int ys[5];
    BlockId st[5] = {B_STUDY, B_POTBENCH, B_RACK, B_KILN, B_PINBOARD};
    for (int i = 0; i < 5; i++) {
        int x = bx + i, z = bz + 2;
        int y = W.topSolid(x, z) + 1;
        ys[i] = y;
        W.set(x, y, z, st[i]);
        placed += W.get(x, y, z) == st[i];
    }
    int nb = pot::newDoc(g_pot.docs, pot::NOTEBOOK, "Field notebook");
    PK.add(IT_CLAY, 4);
    PK.add(IT_LOG, 2);
    int clay0 = PK.count(IT_CLAY);
    // study clay at the table
    auto& t = g_store[blockKey(bx, ys[0], bz + 2)];
    t.resize(pot::TABLE_SLOTS);
    t[0] = Slot{(int16_t)nb, 1};
    t[1] = Slot{(int16_t)IT_CLAY, 1};
    PK.remove(IT_CLAY, 1);
    g_openKey = blockKey(bx, ys[0], bz + 2);
    g_openBlock = B_STUDY;
    studyNow();
    bool studied = pot::docFind(*docOfItem(nb), "obs:clay") != nullptr;
    PK.add(nb, 1);  // carry the notebook again
    t[0] = Slot{};
    // shape, dry, fire, water-test
    g_openKey = blockKey(bx + 1, ys[1], bz + 2);
    g_openBlock = B_POTBENCH;
    stationShape(1);
    bool shaped = PK.count(IT_POT_WET) == 1;
    auto& rack = g_pot.racks[blockKey(bx + 2, ys[2], bz + 2)];
    PK.remove(IT_POT_WET, 1);
    pot::rackPut(rack, IT_POT_WET);
    for (int i = 0; i < 400; i++) pot::rackTick(rack, 1.0f, false);
    std::vector<Slot> dried = pot::rackDismantle(rack);
    auto& kiln = g_pot.kilns[blockKey(bx + 3, ys[3], bz + 2)];
    pot::kilnLoad(kiln, dried.empty() ? IT_POT_WET : dried[0].item);
    kiln.fuel = Slot{(int16_t)IT_LOG, 1};
    PK.remove(IT_LOG, 1);
    kiln.mode = pot::STEADY;
    pot::kilnStart(kiln);
    for (int i = 0; i < 400 && kiln.phase != pot::DONE; i++) pot::kilnTick(kiln, 1.0f, g_pot.trials);
    bool fired = kiln.phase == pot::DONE;
    pot::kilnTakeAll(kiln, PK);
    bool intact = PK.count(IT_POT) == 1;
    pot::Result r = pot::waterTest(g_pot, carriedNotebook());
    bool method = pot::docHasMethod(*docOfItem(nb));
    logf("pottery self-test: %d stations placed, study=%d shape=%d fired=%d intact=%d method=%d (%s) clay %d->%d\n",
         placed, studied, shaped, fired, intact, method, r.msg.c_str(), clay0, PK.count(IT_CLAY));
    g_openKey = -1;
    g_screen = SCR_NONE;
}

// ---------------- the frame ----------------
static double g_prof[7], g_profRender, g_gpu[7];
struct FrameSample { float total, sim, mesh, scene, render, fence, pre, gap; };  // pre: input and menus; gap: the window messages and the end of the last frame
static std::vector<FrameSample> g_frameLog;  // (smoke runs: every measured frame, for percentiles and hitches)
static void logFrameStats() {
    if (g_frameLog.empty()) return;
    std::vector<float> t;
    for (auto& f : g_frameLog) t.push_back(f.total);
    std::sort(t.begin(), t.end());
    auto pct = [&](double p) { return t[std::min(t.size() - 1, (size_t)(p * (t.size() - 1) + 0.5))]; };
    double sum = 0; for (float v : t) sum += v;
    float med = pct(0.5);
    int h33 = 0, h50 = 0, h2x = 0;
    for (float v : t) { h33 += v > 33.3f; h50 += v > 50.0f; h2x += v > 2 * med; }
    logf("frame time ms: avg %.2f  p50 %.2f  p90 %.2f  p99 %.2f  p99.9 %.2f  max %.2f   1%% low fps %.1f\n",
         sum / t.size(), med, pct(0.9), pct(0.99), pct(0.999), t.back(), 1000.0 / pct(0.99));
    logf("hitches: %d frames > 2x median, %d > 33 ms, %d > 50 ms (of %zu)\n", h2x, h33, h50, t.size());
    std::vector<FrameSample> w = g_frameLog;
    std::sort(w.begin(), w.end(), [](const FrameSample& a, const FrameSample& b) { return a.total > b.total; });
    for (size_t i = 0; i < std::min<size_t>(8, w.size()); i++)
        logf("  worst %zu: %.1f ms = pre %.1f  sim %.1f  mesh %.1f  scene %.1f  render %.1f (fence %.1f)  messages %.1f\n", i + 1, w[i].total, w[i].pre, w[i].sim, w[i].mesh, w[i].scene, w[i].render, w[i].fence, w[i].gap);
}
static size_t g_slotsDrawn;
static void frame(float dt) {
    // camera
    float eyeH = mobRiding() ? P_EYE + mobRideHeight() * 0.5f : P_EYE - (keys[g_bind[BI_CROUCH]] || keys[VK_CONTROL] || (g_screen == SCR_NONE && padHeld(PA_CROUCH)) ? 0.25f : 0);  // (riding: you sit higher)
    g_eye = PL.pos + v3{0, eyeH, 0};
    {   // the view: wobbling (poisoned, feverish, salt-sick) and shivering (cold) move it a little
        float t = (float)std::fmod(g_time, 10000.0);
        float vy = PL.yaw + g_fx.wobble * 0.05f * std::sin(t * 0.9f) + g_fx.shiver * 0.004f * std::sin(t * 37.0f);
        float vp = clampf(PL.pitch + g_fx.wobble * 0.035f * std::sin(t * 1.3f + 1) + g_fx.shiver * 0.004f * std::sin(t * 41.0f + 2), -1.55f, 1.55f);
        g_fwd = {std::sin(vy) * std::cos(vp), std::sin(vp), -std::cos(vy) * std::cos(vp)};
    }
    // the render origin follows the camera in whole steps; the camera is drawn relative to it
    g_orgX = (int)std::floor(g_eye.x / ORG_STEP) * ORG_STEP;
    g_orgZ = (int)std::floor(g_eye.z / ORG_STEP) * ORG_STEP;
    v3 eye = rel(g_eye);
    float aspect = R.height ? (float)R.width / R.height : 1.0f;
    float fovNow = g_fov;
    {  // (v109) a spyglass held up (right button) looks four times closer; a telescope stand is used by right clicking it
        static int glass = -2;
        if (glass == -2) { glass = contentResolve(CRef("spyglass")); if (glass < 0) glass = -1; }
        static float zoom = 1;
        float want = glass >= 0 && heldItem() == glass && g_rmbDown && g_screen == SCR_NONE ? 4.0f : 1.0f;
        if (g_screen == SCR_NONE && g_itemZoom > want) want = g_itemZoom;  // (v121: a telescope stand looked through)
        zoom += (want - zoom) * std::min(1.0f, dt * 10);
        fovNow = 2.0f * std::atan(std::tan(g_fov * PI / 180.0f * 0.5f) / zoom) * 180.0f / PI;
    }
    float vfov = 2.0f * std::atan(std::tan(fovNow * PI / 180.0f * 0.5f) / aspect);  // g_fov is horizontal
    m4 view = lookDir(eye, g_fwd, {0, 1, 0});
    m4 proj = perspective(vfov, aspect, 0.05f, 2000.0f);
    g_VP = proj * view;
    FrameUBO U{};
    U.vp = g_VP;
    U.vpFar = perspective(vfov, aspect, 32.0f, lodReach() * 1.5f) * view;  // distant terrain: its own depth range
    U.ivp = inverse(g_VP);
    float viewDist = lodReach();  // haze ends at the far edge of the distant terrain
    U.cam = V4(eye, viewDist);
    // the origin for shaders that need world positions (clouds: exact whole blocks; small detail: wrapped)
    U.access = {(float)g_cbFilter, g_cbStrength, 0, 0};
    U.org = {(float)g_orgX, (float)g_orgZ, (float)(((g_orgX % 4096) + 4096) % 4096), (float)(((g_orgZ % 4096) + 4096) % 4096)};
    // sun and moon
    updateSun();
    float ph = ((g_xray || g_caveView ? 0.0f : g_sunT) - 0.25f) * 2 * PI;  // (the ore and caves views: against the night sky)  // 0 at sunrise, PI/2 at noon
    v3 sunDir = norm({std::cos(ph) * 0.85f, std::sin(ph), -0.35f});
    v3 moonDir = norm(v3{-sunDir.x, -sunDir.y, -sunDir.z * 0.5f + 0.25f});
    float night = 1.0f - smoothstepf(-0.12f, 0.12f, sunDir.y);
    {   // the rain and wind layers where the player is, for the weather (sampled now and then: it changes slowly)
        extern float g_localRain, g_localWind;
        static double lastAt = -1e9;
        if (std::fabs(g_time - lastAt) > 10) {
            lastAt = g_time;
            g_localRain = W.gen.rainfall((float)g_eye.x, (float)g_eye.z);
            g_localWind = W.gen.windiness((float)g_eye.x, (float)g_eye.z);
        }
    }
    computeSky(U, sunDir, moonDir, night, (float)g_eye.y, g_time + 330.0);  // +330 s: a new world starts in fair weather
    extern float g_overcast;
    U.sun = V4(sunDir.y > 0 ? sunDir : moonDir, 0);
    U.atmo = {g_sunT, night, 0.45f, (float)g_time};
    BlockId eyeB = W.get((int)std::floor(g_eye.x), (int)std::floor(g_eye.y), (int)std::floor(g_eye.z));
    if (isWaterPlant(eyeB)) eyeB = B_WATER;
    bool under = isLiquid(eyeB);
    if (under) {  // (under the surface: the fog takes the liquid's colour, thick and dark in mud or tar)
        LiquidDef L = liquidDef(eyeB);
        float k = eyeB == B_WATER ? 1.0f : 0.5f;
        v4 fc = eyeB == B_WATER ? v4{0.04f, 0.15f, 0.21f, 1} : v4{L.r * k, L.g * k, L.b * k, 1};
        for (auto& h : U.horizon) h = fc;
        U.fogCol = fc;
    }
    float daylight = (0.2f + 0.8f * (1.0f - night)) * (1.0f - 0.25f * g_overcast);
    float fogD = under ? (eyeB == B_WATER || isWaterLike(eyeB) ? 0.08f : 0.6f) : 0.00009f * (1.0f + 12.0f * g_rain);
    if (!under && !g_xray && !g_caveView) weatherFrame(U, fogD, daylight);  // fog, dust, blizzards, lightning (weather.cpp)
    U.lightInfo = {0, 1, daylight, g_xray || g_caveView ? 1.0f : g_spectator ? 0.55f : 0.0f};  // w: the spectator sees in the dark
    if (!g_xray && !g_caveView) movingLights(U);  // (a held torch; lightInfo.x counts them)
    U.shadow = {0, 1, 1, 0};
    U.params = {(float)g_time, fogD, (float)R.width, (float)R.height};
    // scene
    DL.clear();
    static std::vector<TDraw> slots, cutSlots, lods;
    slots.clear(); cutSlots.clear(); lods.clear();
    lodUpdate(fdiv((int)std::floor(PL.pos.x), CS), fdiv((int)std::floor(PL.pos.z), CS), g_viewChunks);
    if (g_xray || g_caveView) collectOreSlots(slots, g_caveView);  // the ore or caves view: everything else invisible
    else {
        collectChunkSlots(slots, cutSlots);
        if (distantVisible()) lodSlots(lods, U.vpFar);
        drawModels();
        drawWeather();
    }
    drawUI(dt);
    static std::vector<TDraw> none;
    g_slotsDrawn = slots.size();
    LARGE_INTEGER a, b, f;
    QueryPerformanceCounter(&a);
    R.render(U, slots, cutSlots, lods, none, DL);
    QueryPerformanceCounter(&b);
    QueryPerformanceFrequency(&f);
    g_profRender = (b.QuadPart - a.QuadPart) * 1000.0 / f.QuadPart;
}

// ---------------- crash notes: a silent quit leaves its reason in bryce_log.txt ----------------
static LONG WINAPI crashFilter(EXCEPTION_POINTERS* e) {
    HMODULE mod = nullptr;
    void* at = e->ExceptionRecord->ExceptionAddress;
    GetModuleHandleExA(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT, (LPCSTR)at, &mod);
    char name[MAX_PATH] = "?";
    if (mod) GetModuleFileNameA(mod, name, MAX_PATH);
    logf("CRASH: exception 0x%08lx at %p (%s +0x%llx), thread %lu\n", e->ExceptionRecord->ExceptionCode, at, name,
         (unsigned long long)((char*)at - (char*)mod), GetCurrentThreadId());
    if (e->ExceptionRecord->ExceptionCode == EXCEPTION_ACCESS_VIOLATION && e->ExceptionRecord->NumberParameters >= 2)
        logf("CRASH: %s address %p\n", e->ExceptionRecord->ExceptionInformation[0] ? "writing" : "reading", (void*)e->ExceptionRecord->ExceptionInformation[1]);
    return EXCEPTION_CONTINUE_SEARCH;
}
static void crashTerminate() {
    logf("CRASH: std::terminate (an uncaught C++ exception), thread %lu\n", GetCurrentThreadId());
    abort();
}
static void exitNote() { logf("exit\n"); }

int WINAPI WinMain(HINSTANCE hi, HINSTANCE, LPSTR cmdLine, int) {
    g_dir = dataDir();
    SetUnhandledExceptionFilter(crashFilter);
    std::set_terminate(crashTerminate);
    atexit(exitNote);
    contentInit();  // (the tech tree's items and blocks: before anything reads BLOCKS)
    researchInit();
    fluidsInit();
#ifdef BRYCE_SELFTEST
    if (strstr(cmdLine, "-selftest")) {  // the headless self-test (src/selftest.cpp; dev builds only): no window, no Vulkan
        extern int runSelfTest(const char* cmdLine);
        return runSelfTest(cmdLine);
    }
#endif
#ifdef BRYCE_RELEASE
    cmdLine = (LPSTR)"";  // a release build takes no options: no shots, smoke runs, -dev debug keys, x-ray or teleports
#endif
    // (vulkan-1.dll comes with the graphics driver; a release links it late so its absence gets a readable message)
    if (!LoadLibraryA("vulkan-1.dll"))
        fatal("Bryce could not find Vulkan on this computer (vulkan-1.dll).\n\nBryce needs a graphics card that supports Vulkan 1.1 or newer (any NVIDIA, AMD or Intel card from the last ten years). Please install the latest driver for your graphics card and try again.");
    bool validate = strstr(cmdLine, "-validate") != nullptr;
    int smokeFrames = 0;
    if (const char* s = strstr(cmdLine, "-smoke")) { g_smoke = true; smokeFrames = atoi(s + 6); if (smokeFrames <= 0) smokeFrames = 300; }
    std::string shotPath;
    float shotTod = -1, shotPitch = -0.15f, shotYaw = -PI / 2;
    if (const char* s = strstr(cmdLine, "-shot ")) {
        char buf[260] = {};
        sscanf(s + 6, "%259s", buf);
        shotPath = buf;
        g_smoke = true;
        smokeFrames = 4000;  // at most; the shot is taken once the world around is meshed
        if (const char* t = strstr(cmdLine, "-tod ")) shotTod = (float)atof(t + 5);
        if (const char* t = strstr(cmdLine, "-pitch ")) shotPitch = (float)atof(t + 7);
        if (const char* t = strstr(cmdLine, "-yaw ")) shotYaw = (float)atof(t + 5);
        if (const char* t = strstr(cmdLine, "-frames ")) smokeFrames = std::max(70, atoi(t + 8));
    }
    // A list of shots in one run (-shotlist file): lines "out.bmp x z eyeY yaw pitch"; the camera moves from spot to
    // spot in the same world instead of starting the game again for each picture.
    struct ShotSpec { std::string path; double x, z, y; float yaw, pitch; int mob = -1; };  // mob: a creature kind shown alone in front of the camera (model pictures)
    std::vector<ShotSpec> shotList;
    size_t shotIdx = 0;
    if (const char* s = strstr(cmdLine, "-shotlist ")) {
        char buf[260] = {};
        sscanf(s + 10, "%259s", buf);
        if (FILE* f = fopen(buf, "r")) {
            char line[512], out[300];
            double x, z, y;
            float yaw, pitch;
            int mobK = -1;
            while (fgets(line, sizeof line, f))
                if (int nf = sscanf(line, "%299s %lf %lf %lf %f %f %d", out, &x, &z, &y, &yaw, &pitch, &mobK); nf >= 6) shotList.push_back({out, x, z, y, yaw, pitch, nf >= 7 ? mobK : -1});
            fclose(f);
        }
        if (!shotList.empty()) {
            shotPath = shotList[0].path;
            g_smoke = true;
            if (!smokeFrames) smokeFrames = 4000;
            if (const char* t = strstr(cmdLine, "-tod ")) shotTod = (float)atof(t + 5);
            if (const char* t = strstr(cmdLine, "-frames ")) smokeFrames = std::max(70, atoi(t + 8));
            shotYaw = shotList[0].yaw; shotPitch = shotList[0].pitch;
        }
    }
    // -cave: start in a small room dug 24 blocks under the spawn (tests what's drawn when shut in)
    bool startInCave = strstr(cmdLine, "-cave") != nullptr;
    bool fixture = strstr(cmdLine, "-pottery") != nullptr;
    SetProcessDPIAware();
    WNDCLASSA wc{};
    wc.style = CS_OWNDC;
    wc.lpfnWndProc = wndProc;
    wc.hInstance = hi;
    wc.hCursor = LoadCursor(nullptr, IDC_ARROW);
    wc.hIcon = LoadIcon(hi, MAKEINTRESOURCE(1));  // (src\bryce.rc)
    if (!wc.hIcon) wc.hIcon = LoadIcon(nullptr, IDI_APPLICATION);
    wc.lpszClassName = "BryceGame";
    RegisterClassA(&wc);
    RECT r{0, 0, 1600, 900};
    AdjustWindowRect(&r, WS_OVERLAPPEDWINDOW, FALSE);
    int sw = GetSystemMetrics(SM_CXSCREEN), sh = GetSystemMetrics(SM_CYSCREEN);
    int ww = r.right - r.left, wh = r.bottom - r.top;
    int wx = (sw - ww) / 2, wy = (sh - wh) / 2;
    if (!shotPath.empty()) { wx = -ww - 4000; wy = 0; }
    g_hwnd = CreateWindowExA(0, "BryceGame", "Bryce", WS_OVERLAPPEDWINDOW | WS_VISIBLE, wx, wy, ww, wh, nullptr, nullptr, hi, nullptr);
    RAWINPUTDEVICE rid{0x01, 0x02, 0, g_hwnd};
    RegisterRawInputDevices(&rid, 1, sizeof(rid));
    loadSettings();
    g_langDir = g_dir;
    g_langLog = [](const char* l) { logf("%s", l); };
    langLoad(g_lang);  // (English if that language has gone)
    extern int g_weatherForce;
    if (!shotPath.empty()) { g_viewChunks = 32; g_fov = 80; g_weatherForce = 0; }  // shots compare across builds: standard view, FOV 80 (120 bends the edges), clear weather
    if (const char* t = strstr(cmdLine, "-view ")) g_viewChunks = std::max(4, std::min(32, atoi(t + 6)));  // (shots: a nearer view to load faster)
#ifdef BRYCE_RELEASE
    g_dev = false;  // (F5-F10 and G do nothing in a release)
#else
    g_dev = g_smoke || strstr(cmdLine, "-dev") != nullptr;  // (a normal game has no debug keys)
#endif
    if (g_smoke) { R.vsync = false; g_spectator = false; }
    float benchFly = 0;  // -fly N (with -smoke): fly straight at N blocks a second over the land (streaming benchmark)
    if (const char* t = strstr(cmdLine, "-fly ")) benchFly = (float)atof(t + 5);
    if (strstr(cmdLine, "-xray")) g_spectator = g_xray = true;      // start in the ore view
    if (strstr(cmdLine, "-caveview")) g_spectator = g_caveView = true;  // start in the caves view
    if (strstr(cmdLine, "-nightvision")) g_spectator = true;        // (shots: spectator's sight in the dark)
    if (!R.init(g_hwnd, hi, validate)) return 1;
    pot::loadTuning((exeDir() + "pottery.cfg").c_str());
    if (!g_smoke) sndInit();

    genLiveInit(cmdLine);  // world-gen knobs (build\worldgen.ini) before the world is made
    if (g_smoke || fixture) newWorld(g_smoke ? 1 : (uint32_t)GetTickCount(), fixture);
    else menuInit();  // the title screen: pick, make, rename, copy or delete a world (menu.cpp)
    if (!shotPath.empty()) { if (shotTod >= 0) g_tod = shotTod; PL.pitch = shotPitch; PL.yaw = shotYaw; g_sunIsClock = true; }  // (shots: -tod is the sun's time, as before)
    if (startInCave) {
        int x = (int)std::floor(PL.pos.x), z = (int)std::floor(PL.pos.z), y = W.topSolid(x, z) - 24;
        for (int dy = 0; dy < 4; dy++)
            for (int dz = -3; dz <= 3; dz++)
                for (int dx = -3; dx <= 3; dx++) W.set(x + dx, y + dy, z + dz, B_AIR);
        PL.pos = {x + 0.5, (double)y, z + 0.5};
    }
    if (const char* t = strstr(cmdLine, "-goto ")) {  // -goto X Z: start there, on the ground
        double x = 0, z = 0;
        sscanf(t + 6, "%lf %lf", &x, &z);
        x = clampd(x, -WORLD_R + 1, WORLD_R - 2); z = clampd(z, -WORLD_R + 1, WORLD_R - 2);
        PL.pos = {std::floor(x) + 0.5, std::max(W.topSolid((int)std::floor(x), (int)std::floor(z)), 0) + 1.01, std::floor(z) + 0.5};
        PL.fallFrom = (float)PL.pos.y;
    }
    // A screenshot holds the camera still where it starts (no walking, falling or self-test), and is taken once
    // the world around has finished meshing (or at the frame limit).
    bool shotMode = !shotPath.empty();
    extern bool g_mobsInShots;
    g_mobsInShots = strstr(cmdLine, "-mobs") != nullptr;  // (shots with mobs: they spawn and move while the shot waits)
    bool shotNear = strstr(cmdLine, "-near") != nullptr;  // (a shot that only needs the chunks around it: no wait for the far terrain)
    dv3 shotPos = PL.pos;
    if (const char* t = strstr(cmdLine, "-at ")) {  // a shot somewhere else: -at X Z (standing on the ground there)
        double x = 0, z = 0;
        sscanf(t + 4, "%lf %lf", &x, &z);
        x = clampd(x, -WORLD_R, WORLD_R - 1); z = clampd(z, -WORLD_R, WORLD_R - 1);
        shotPos = {x + 0.5, std::max(W.topSolid((int)std::floor(x), (int)std::floor(z)), 0) + 1.6, z + 0.5};
    }
    if (const char* t = strstr(cmdLine, "-up ")) shotPos.y += (float)atof(t + 4);  // a shot from higher up
    if (const char* t = strstr(cmdLine, "-y ")) shotPos.y = (float)atof(t + 3) - P_EYE;  // a shot with the eye at this height
    auto shotSpot = [&](const ShotSpec& s) {
        dv3 p{s.x + 0.5, 0, s.z + 0.5};
        p.y = s.y > 0 ? s.y - P_EYE : std::max(W.topSolid((int)std::floor(s.x), (int)std::floor(s.z)), 0) + 1.6;
        return p;
    };
    // a shot list line with a creature kind: that creature's model, alone, a few body lengths in front of the camera
    auto showMob = [&](const ShotSpec& s) {
        extern void mobsDisplay(int kind, dv3 p, float yaw);
        extern bool mobKindSize(int kind, float& len, float& hgt);
        if (s.mob < 0) { mobsDisplay(-1, {}, 0); return; }
        float L = 1, H = 1;
        mobKindSize(s.mob, L, H);
        float dist = 0.6f + 2.1f * std::max(L, H);  // (small creatures close up, big ones farther)
        dv3 eye = shotPos + dv3{0, P_EYE, 0};
        dv3 c = eye + dv3{std::sin(s.yaw) * std::cos(s.pitch) * dist, std::sin(s.pitch) * dist, -std::cos(s.yaw) * std::cos(s.pitch) * dist};
        mobsDisplay(s.mob, c - dv3{0, H * 0.6, 0} - dv3{std::cos(s.yaw) * L * 0.25, 0, std::sin(s.yaw) * L * 0.25}, s.yaw + 2.3f);  // (three-quarter view: side and face)
    };
    if (!shotList.empty()) { shotPos = shotSpot(shotList[0]); showMob(shotList[0]); }
    int shotStart = 0;  // frame the current shot of a list began on
    bool loaded = false;
    int loadedAt = 0;
    if (!g_smoke && g_screen != SCR_TITLE) setCapture(true);

    LARGE_INTEGER freq, last, now;
    QueryPerformanceFrequency(&freq);
    QueryPerformanceCounter(&last);
    double smokeStart0 = (double)last.QuadPart / freq.QuadPart;
    int frameNo = 0;
    double fpsAcc = 0, smokeStart = 0;
    int fpsN = 0, shotWait = 0;
    bool shotTaken = false;
    float flyHintT = g_spectator ? 4.0f : 0.0f;
    float saveT = 0;
    while (g_running) {
        MSG m;
        while (PeekMessageA(&m, nullptr, 0, 0, PM_REMOVE)) { TranslateMessage(&m); DispatchMessageA(&m); }
        if (!g_running) break;
        QueryPerformanceCounter(&now);
        double dtd = (double)(now.QuadPart - last.QuadPart) / freq.QuadPart;
        last = now;
        float dt = (float)std::min(dtd, 0.05);
        if (dtd > 0) g_fps += (float)(1.0 / dtd - g_fps) * 0.02f;
        if (g_smoke) dt = 1.0f / 60;
        g_shift = keys[VK_SHIFT];
        // the controller (pad.cpp): in play its actions below; on a screen it drives the pointer
        if (!g_smoke) padPoll(dt);
        bool escNow = pressed(VK_ESCAPE);
        if (g_screen != SCR_NONE) padMenu(dt, g_hwnd, escNow);
        else if (padPressed(PA_PAUSE)) escNow = true;
        // menus
        if (escNow) {
            if (g_screen == SCR_NONE) { g_screen = SCR_PAUSE; setCapture(false); }
            else if (g_screen == SCR_TITLE) menuBack();
            else if (g_screen == SCR_VOYAGE) voyageArrive();  // (v117: Esc skips the jump)
            else if (g_screen == SCR_PAUSE) { if (!menuBack()) g_wantResume = true; }
            else { craftGridReturn(); if (PK.cursor.item >= 0) { giveOrDrop(PK.cursor.item, PK.cursor.count, PL.pos); PK.cursor = Slot{}; } g_screen = SCR_NONE; g_openKey = -1; }
        }
        bool padIn = g_screen == SCR_NONE;  // (a pad's world actions only from play: on screens its buttons click and go back)
        if ((pressed(g_bind[BI_PACK]) || (padIn && padPressed(PA_PACK))) && !g_textFocus && (g_screen == SCR_NONE || g_screen == SCR_PACK || g_screen == SCR_STATION || g_screen == SCR_READ || g_screen == SCR_BENCH)) {
            if (g_screen == SCR_NONE) g_screen = SCR_PACK;
            else { craftGridReturn(); if (PK.cursor.item >= 0) { giveOrDrop(PK.cursor.item, PK.cursor.count, PL.pos); PK.cursor = Slot{}; } g_screen = SCR_NONE; g_openKey = -1; }
        }
        bool mapKey = pressed(g_bind[BI_MAP]) || (padIn && padPressed(PA_MAP));
        if (mapKey && !g_spectator && (g_screen == SCR_NONE || g_screen == SCR_MAP)) {  // the paper map (with one in the pack)
            bool has = false;
            for (auto& s : PK.s) has |= s.item == IT_MAP;
            if (g_screen == SCR_MAP) g_screen = SCR_NONE;
            else if (has) g_screen = SCR_MAP;
            else say("You have no map. Make one from 2 paper and a cordage.", false);
            mapKey = false;
        }
        if ((pressed(g_bind[BI_GUIDE]) || (padIn && padPressed(PA_GUIDE))) && !g_textFocus && (g_screen == SCR_NONE || g_screen == SCR_CODEX)) g_screen = g_screen == SCR_NONE ? SCR_CODEX : SCR_NONE;  // field guide
        if (pressed(VK_F11)) toggleFullscreen();
        if (g_wantResume) { g_wantResume = false; g_screen = SCR_NONE; }
        if (g_wantFullscreen) { g_wantFullscreen = false; toggleFullscreen(); }
        if (g_wantTitle) { g_wantTitle = false; menuToTitle(); }
        if (g_wantQuit) { g_running = false; break; }
        bool menu = g_screen != SCR_NONE;
        if (g_dev) genLiveUpdate(dt, !menu && pressed(VK_F9), !menu && pressed(VK_F10), !menu && mapKey && g_spectator, keys[VK_SHIFT], keys[VK_CONTROL]);
        if (!g_smoke) setCapture(!menu && GetForegroundWindow() == g_hwnd);
        // look
        if (g_captured && !menu) {
            PL.yaw += mdx * 0.0022f * g_sens;
            PL.pitch = clampf(PL.pitch - (g_invertY ? -mdy : mdy) * 0.0022f * g_sens, -1.55f, 1.55f);
        }
        mdx = mdy = 0;
        if (!menu && GetForegroundWindow() == g_hwnd) {  // the right stick
            float dy, dp;
            padLook(dt, dy, dp);
            PL.yaw += dy;
            PL.pitch = clampf(PL.pitch + dp, -1.55f, 1.55f);
        }
        if (!menu) {
            if (padPressed(PA_PREV)) wheel += 1;
            if (padPressed(PA_NEXT)) wheel -= 1;
            for (int i = 0; i < HOTBAR; i++) if (pressed('1' + i)) PL.sel = i;
            if (wheel && g_spectator) {  // the wheel sets flying speed
                g_flySpeed = clampf(g_flySpeed * std::pow(1.3f, (float)wheel), 1.0f, 2000.0f);
                flyHintT = 2.0f;
                wheel = 0;
            }
            if (wheel) { PL.sel = ((PL.sel - wheel) % HOTBAR + HOTBAR) % HOTBAR; wheel = 0; }
            if (g_dev && pressed(VK_F6)) { g_spectator = !g_spectator; g_xray = g_caveView = false; flyHintT = 2.0f; g_settingsDirty = true; PL.vel = {0, 0, 0}; }
            if (g_dev && pressed(VK_F7) && g_spectator) { g_xray = !g_xray; g_caveView = false; flyHintT = 2.0f; }
            if (g_dev && pressed(VK_F5) && g_spectator) {  // (testing the far world) to 64 blocks inside the east edge, and back
                static bool away = false;
                static dv3 home;
                if (!away) {
                    home = PL.pos;
                    double x = WORLD_R - 64.5, z = PL.pos.z;
                    PL.pos = {x, std::max(W.topSolid((int)std::floor(x), (int)std::floor(z)), 0) + 30.0, z};
                    say("To the east edge of the world, 1,000,000 blocks out (F5 to go back).");
                } else {
                    PL.pos = home;
                    say("Back where you were.");
                }
                away = !away;
                PL.vel = {0, 0, 0};
            }
            tutorialUpdate(dt, pressed(g_bind[BI_GOALS]) || padPressed(PA_GOALS));
            if (g_dev && pressed(VK_F3)) voyageDevKit(keys[VK_SHIFT]);  // (v117, dev builds: the endgame test kit; Shift+F3 proves the seed)
            if (g_dev && pressed('G')) { g_survey = !g_survey; say(g_survey ? "Survey on: rock, depth, cave and ore readout (G to hide)" : "Survey off"); }
            if (g_dev && pressed(VK_F8) && g_spectator) { g_caveView = !g_caveView; g_xray = false; flyHintT = 2.0f; }
            if ((pressed(g_bind[BI_DROP]) || padPressed(PA_DROP)) && heldItem() >= 0) {  // drop one in front of you
                int it = heldItem();
                int wr = PK.s[PL.sel].wear;
                takeHeld(1);
                Drop d{g_eye + g_fwd * 1.2f, it, 1, -0.5f};
                d.wear = wr;
                g_drops.push_back(d);
            }
        }
        wheel = 0;
        // world
        LARGE_INTEGER p0, p1, p2, p3;
        QueryPerformanceCounter(&p0);
        bool paused = g_screen == SCR_PAUSE || g_screen == SCR_TITLE || g_screen == SCR_ENDING || g_screen == SCR_VOYAGE;
        if (g_screen == SCR_TITLE) { PL.yaw += dt * 0.025f; PL.pitch = -0.05f; }  // (the backdrop turns slowly)
        else if (!g_smoke) menuTick(dt);
        if (!paused) {
            g_time += dt;
            g_tod = std::fmod(g_tod + dt / DAY_LEN, 1.0f);
            { extern float g_yearT; static const char* yo = strstr(cmdLine, "-year "); g_yearT = yo ? (float)atof(yo + 6) : W.gen.yearAt(g_time, DAY_LEN); }  // (the season: leaves, snow and ice are drawn by it; -year T fixes it for shots: 0 midwinter, 0.5 midsummer, 0.8 autumn)
            g_hint.clear();
            if (flyHintT > 0) {
                flyHintT -= dt;
                char hb[128];
                if (g_xray) snprintf(hb, sizeof hb, "Ore view: ores only (F7 to leave). %.0f blocks/s", g_flySpeed);
                else if (g_caveView) snprintf(hb, sizeof hb, "Caves view: space and water below sea level (F8 to leave). %.0f blocks/s", g_flySpeed);
                else if (g_spectator) snprintf(hb, sizeof hb, "Spectator: %.0f blocks/s (scroll for speed, F6 walk, F7 ores, F8 caves)", g_flySpeed);
                else snprintf(hb, sizeof hb, "Walking (F6 to fly)");
                g_hint = hb;
            }
            if (shotMode) g_screen = SCR_NONE;  // (nothing may open a screen over a shot)
            if (shotMode || (g_smoke && !loaded)) {  // held still (a smoke run waits for the world to load)
                PL.pos = shotPos; PL.vel = {0, 0, 0}; PL.air = 10;
            } else if (g_smoke && benchFly > 0) {  // straight across the land, 24 blocks over the ground
                PL.pitch = -0.12f;
                PL.pos.x += std::sin(PL.yaw) * benchFly * dt; PL.pos.z -= std::cos(PL.yaw) * benchFly * dt;
                Chunk* fc = W.chunk(fdiv((int)std::floor(PL.pos.x), CS), fdiv((int)std::floor(PL.pos.z), CS));
                double gy = std::max(0, fc->maxTop) + 24.0;
                PL.pos.y += (gy - PL.pos.y) * std::min(1.0f, dt * 2.0f);
                PL.vel = {0, 0, 0}; PL.air = 10;
            } else if (g_smoke) {
                PL.yaw += dt * 0.4f;
                updatePlayer(dt, true, false, false, false, frameNo % 90 < 10, false, false);
            } else {
                bool pj = !menu && padHeld(PA_JUMP), ps = !menu && padHeld(PA_SPRINT), pc = !menu && padHeld(PA_CROUCH);
                updatePlayer(dt, !menu && keys[g_bind[BI_FWD]], !menu && keys[g_bind[BI_BACK]], !menu && keys[g_bind[BI_LEFT]], !menu && keys[g_bind[BI_RIGHT]], (!menu && keys[g_bind[BI_JUMP]]) || pj, keys[g_bind[BI_SPRINT]] || ps, keys[g_bind[BI_CROUCH]] || keys[VK_CONTROL] || pc);
            }
            bool padBreak = !menu && padHeld(PA_BREAK), padUse = !menu && padHeld(PA_USE), padUseNow = !menu && padPressed(PA_USE);
            g_rmbDown = (mouseR || padUse) && !menu;
            updateInteract(dt, (mouseL || padBreak) && !menu, ((mouseR && !mouseRPrev) || padUseNow) && !menu, keys[g_bind[BI_CROUCH]] || keys[VK_CONTROL] || (!menu && padHeld(PA_CROUCH)));
            if (!shotMode) updateNeeds(dt, (mouseR || padUse) && !menu);
            updateDrops(dt);
            updateKnown();
            updateArrows(dt);
            updateStations(dt);
            updateFires(dt);
            updateFarm(dt);
            updateTools(dt);
            updateMap(dt);
            updateHabitats(dt);
            updateMining(dt);
            updateRuins(dt);
            updateSmelters(dt);
            contentWorldUpdate(dt);  // (the tech tree's PROCESS stations)
            if (!shotMode) codexUpdate(dt);
            if (!shotMode || g_mobsInShots) updateMobs(dt);
            if (!shotMode) updateWeather(dt);
            updateFluids(dt);
        }
        if (!g_smoke) soundTick(dt);  // (music, the screens' sounds, the work around: soundscape.cpp)
        mouseRPrev = mouseR;
        if (g_settingsDirty && !g_mouseHeld) { g_settingsDirty = false; if (!g_smoke) saveSettings(); }
        QueryPerformanceCounter(&p1);
        bool meshed = meshChunks(frameNo < 3 ? 400.0f : 2.5f);
        QueryPerformanceCounter(&p2);
        frame(dt);
        QueryPerformanceCounter(&p3);
        if (g_smoke && !loaded && meshed && streamBusy() == 0 && (lodReady() || shotNear) && frameNo > 60 && frameNo - shotStart > 30) {
            // timings are taken from here on: the world around has been meshed (walking on meshes the new edge)
            loaded = true; loadedAt = frameNo;
            if (shotMode && shotTod >= 0) g_tod = shotTod;  // (shots: the same light however long the world took to load)
            logf("world meshed after %d frames (%.2f s), %zu chunks\n", frameNo, (double)now.QuadPart / freq.QuadPart - smokeStart0, W.chunks.size());
        }
        if (g_smoke && loaded) {  // where the frame goes (ms, averaged over the run)
            auto ms = [&](LARGE_INTEGER a, LARGE_INTEGER b) { return (b.QuadPart - a.QuadPart) * 1000.0 / freq.QuadPart; };
            g_prof[0] += ms(p0, p1); g_prof[1] += ms(p1, p2); g_prof[2] += ms(p2, p3) - g_profRender;
            g_prof[3] += g_profRender; g_prof[4] += R.lastFenceMs; g_prof[5] += R.lastAcquireMs; g_prof[6] += g_slotsDrawn;
            for (int i = 0; i < 7; i++) g_gpu[i] += R.gpuMs[i];
            static LARGE_INTEGER prevEnd = now;
            g_frameLog.push_back({(float)(dtd * 1000.0), (float)ms(p0, p1), (float)ms(p1, p2), (float)(ms(p2, p3) - g_profRender), (float)g_profRender, (float)R.lastFenceMs, (float)ms(now, p0), (float)ms(prevEnd, now)});
            QueryPerformanceCounter(&prevEnd);
        }
        memcpy(keysPrev, keys, sizeof keys);
        g_typed.clear();
        frameNo++;
        if (!g_smoke) {
            saveT += dt;
            if (saveT > 60) { saveT = 0; if (g_screen != SCR_TITLE) saveGame(); }
        } else {
            if (frameNo == 40 && !shotMode) smokeSelfTest();
            if (frameNo == 60) smokeStart = (double)now.QuadPart / freq.QuadPart;
            if (loaded && frameNo > loadedAt) { fpsAcc += dtd; fpsN++; }
            // a smoke run measures smokeFrames frames once loaded; a shot waits 30 frames after loading
            int measure = shotMode ? (g_mobsInShots ? 900 : 30) : smokeFrames;  // (with mobs: 15 s for them to spawn and wander)
            bool end = (loaded && fpsN >= measure) || (shotMode ? frameNo - shotStart >= smokeFrames : (double)now.QuadPart / freq.QuadPart - smokeStart0 > 300.0);  // (a smoke run gives up after 5 minutes)
            if (shotMode) {
                static int mobcamWait = -1;
                if (end && !shotTaken && mobcamWait < 0 && g_mobsInShots && strstr(cmdLine, "-mobcam")) {  // (frame the nearest mob from 5 blocks off)
                    extern bool mobNearest(dv3 from, int nth, dv3& at, const char*& name);
                    dv3 at; const char* nm = "";
                    const char* mc = strstr(cmdLine, "-mobcam");
                    int nth = mc ? atoi(mc + 7) : 0;
                    if (mobNearest(PL.pos, nth, at, nm)) {
                        PL.pos = at + dv3{-3.5, 2.5, 3.5};
                        shotPos = PL.pos;
                        v3 d{(float)(at.x - PL.pos.x), (float)(at.y + 0.5 - PL.pos.y - P_EYE), (float)(at.z - PL.pos.z)};
                        PL.yaw = std::atan2(d.x, -d.z);
                        PL.pitch = std::atan2(d.y, std::sqrt(d.x * d.x + d.z * d.z));
                        logf("mobcam: framing a %s at %.0f %.0f %.0f\n", nm, at.x, at.y, at.z);
                    }
                    mobcamWait = 20;  // (a few frames for the new view to mesh before the capture)
                }
                if (mobcamWait > 0) { mobcamWait--; end = false; }
                if (end && !shotTaken) { R.capturePath = shotPath; shotTaken = true; if (shotTod >= 0) g_tod = shotTod; }  // (daylight even if the frame limit came first)
                end = shotTaken && ++shotWait > 2;  // the capture happens in the next render
                if (end && shotIdx + 1 < shotList.size()) {  // the next shot of the list: move the camera, same world
                    logf("shot %zu of %zu saved after %d frames\n", shotIdx + 1, shotList.size(), frameNo - shotStart);
                    const ShotSpec& s = shotList[++shotIdx];
                    shotPath = s.path;
                    shotPos = shotSpot(s);
                    PL.pos = shotPos; PL.yaw = s.yaw; PL.pitch = s.pitch;
                    showMob(s);
                    loaded = false; shotTaken = false; shotWait = 0; fpsN = 0; fpsAcc = 0;
                    shotStart = frameNo;
                    end = false;
                }
            }
            if (end) {
                if (!loaded) logf("world not fully meshed by frame %d\n", frameNo);
                logf("smoke test ok: %d frames, %.1f fps, %zu chunks, %d mobs\n", frameNo, fpsN ? fpsN / fpsAcc : 0.0, W.chunks.size(), mobCount());
                double n = std::max(1, fpsN);
                logf("frame ms: sim %.3f  mesh %.3f  scene %.3f  render %.3f (fence wait %.3f, acquire %.3f)  terrain draws %.0f\n",
                     g_prof[0] / n, g_prof[1] / n, g_prof[2] / n, g_prof[3] / n, g_prof[4] / n, g_prof[5] / n, g_prof[6] / n);
                logf("gpu ms: sky %.3f  sky+distant %.3f  terrain %.3f  objects %.3f  sky composite %.3f  transparent %.3f  hud %.3f\n",
                     g_gpu[0] / n, g_gpu[1] / n, g_gpu[2] / n, g_gpu[3] / n, g_gpu[4] / n, g_gpu[5] / n, g_gpu[6] / n);
                logFrameStats();
                (void)smokeStart;
                break;
            }
        }
    }
    if (!g_smoke) saveGame();
    sndShutdown();
    codexShutdown();
    streamShutdown();
    lodShutdown();
    freeAllMeshes();
    R.shutdown();
    return 0;
}

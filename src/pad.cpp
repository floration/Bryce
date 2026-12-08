// A game controller (v122): XInput, so Xbox pads and the many that act like one (most PC pads, and PlayStation pads
// through Steam or DS4Windows). xinput1_4.dll (or an older one) is loaded when the game starts; without it, or with
// no pad plugged in, nothing here does anything.
//
// Play: the left stick walks (gently tilted, slowly), the right stick looks, the actions sit on buttons the Controls
// tab can change. Screens (pack, stations, menus, the guide, the map): the left stick moves the pointer, the d-pad
// jumps it to the next button or slot in that direction, A clicks, X right-clicks, Y shift-clicks, B goes back
// (Esc), the right stick scrolls. Every screen already works by pointer, so this reaches all of them.
#include "bryce.h"
#include <xinput.h>
#include <algorithm>
#include <cmath>
#include <cstring>

int g_padBind[PA_N] = {PB_A, PB_LS, PB_B, PB_RT, PB_LT, PB_LB, PB_RB, PB_Y, PB_X, PB_UP, PB_BACK, PB_DOWN, PB_START};
const int PAD_DEFAULT[PA_N] = {PB_A, PB_LS, PB_B, PB_RT, PB_LT, PB_LB, PB_RB, PB_Y, PB_X, PB_UP, PB_BACK, PB_DOWN, PB_START};
const char* const PAD_ACT_NAME[PA_N] = {"jump", "sprint", "crouch", "break", "use", "prev", "next", "pack", "drop", "guide", "map", "goals", "pause"};
const char* const PAD_ACT_LABEL[PA_N] = {TRN("Jump / swim up"), TRN("Sprint"), TRN("Crouch"), TRN("Break / strike"), TRN("Use / place"), TRN("Hotbar left"),
                                         TRN("Hotbar right"), TRN("Pack and crafting"), TRN("Drop one"), TRN("Field guide"), TRN("Map"), TRN("Show goals"), TRN("Pause")};
float g_padSens = 1.0f;
bool g_padInvert = false, g_padVibe = true;
bool g_padActive = false;
float g_padMX = 0, g_padMY = 0;
int g_padLast = -1;

const char* padBtnName(int b) {
    static const char* N[PB_N] = {"A", "B", "X", "Y", "LB", "RB", "LT", "RT", "LS (click)", "RS (click)",
                                  "View", "Menu", "D-pad up", "D-pad down", "D-pad left", "D-pad right"};
    return b >= 0 && b < PB_N ? N[b] : "?";
}

typedef DWORD(WINAPI* GetStateFn)(DWORD, XINPUT_STATE*);
typedef DWORD(WINAPI* SetStateFn)(DWORD, XINPUT_VIBRATION*);
static GetStateFn pGet = nullptr;
static SetStateFn pSet = nullptr;
static bool g_loaded = false;
static int g_idx = -1;          // the pad in use (0-3), -1 none
static float g_seekT = 0;       // (looking for a pad is slow on empty slots: once every 2 s)
static uint32_t g_held = 0, g_prev = 0, g_suppress = 0;  // button bits (1 << PadBtn); suppress: held across a screen closing
static float g_lx, g_ly, g_rx, g_ry;  // the sticks after the dead zone, -1..1
static float g_rumbleT = 0, g_rumbleS = 0;
static bool g_sprintLatch = false;
static int g_lastScreen = SCR_NONE;

static void load() {
    g_loaded = true;
    const char* dlls[] = {"xinput1_4.dll", "xinput1_3.dll", "xinput9_1_0.dll"};
    for (const char* d : dlls) {
        HMODULE m = LoadLibraryA(d);
        if (!m) continue;
        pGet = (GetStateFn)(void*)GetProcAddress(m, "XInputGetState");
        pSet = (SetStateFn)(void*)GetProcAddress(m, "XInputSetState");
        if (pGet) break;
    }
}

// A stick with a round dead zone, rescaled so the edge of the dead zone is 0 and the rim 1.
static void stick(SHORT sx, SHORT sy, float dead, float& ox, float& oy) {
    float x = std::max(-1.0f, sx / 32767.0f), y = std::max(-1.0f, sy / 32767.0f);
    float m = std::sqrt(x * x + y * y);
    if (m <= dead) { ox = oy = 0; return; }
    float k = std::min(1.0f, (m - dead) / (1 - dead)) / m;
    ox = x * k; oy = y * k;
}

bool padConnected() { return g_idx >= 0; }

void padPoll(float dt) {
    if (!g_loaded) load();
    uint32_t held = 0;
    g_lx = g_ly = g_rx = g_ry = 0;
    if (pGet) {
        XINPUT_STATE st;
        if (g_idx >= 0 && pGet((DWORD)g_idx, &st) != ERROR_SUCCESS) g_idx = -1;
        if (g_idx < 0) {
            g_seekT -= dt;
            if (g_seekT <= 0) {
                g_seekT = 2.0f;
                for (int i = 0; i < 4 && g_idx < 0; i++) if (pGet((DWORD)i, &st) == ERROR_SUCCESS) g_idx = i;
            }
        }
        if (g_idx >= 0) {
            const XINPUT_GAMEPAD& p = st.Gamepad;
            static const WORD BIT[PB_N] = {XINPUT_GAMEPAD_A, XINPUT_GAMEPAD_B, XINPUT_GAMEPAD_X, XINPUT_GAMEPAD_Y,
                                           XINPUT_GAMEPAD_LEFT_SHOULDER, XINPUT_GAMEPAD_RIGHT_SHOULDER, 0, 0,
                                           XINPUT_GAMEPAD_LEFT_THUMB, XINPUT_GAMEPAD_RIGHT_THUMB, XINPUT_GAMEPAD_BACK, XINPUT_GAMEPAD_START,
                                           XINPUT_GAMEPAD_DPAD_UP, XINPUT_GAMEPAD_DPAD_DOWN, XINPUT_GAMEPAD_DPAD_LEFT, XINPUT_GAMEPAD_DPAD_RIGHT};
            for (int b = 0; b < PB_N; b++) if (BIT[b] && (p.wButtons & BIT[b])) held |= 1u << b;
            if (p.bLeftTrigger > 80) held |= 1u << PB_LT;
            if (p.bRightTrigger > 80) held |= 1u << PB_RT;
            stick(p.sThumbLX, p.sThumbLY, 0.24f, g_lx, g_ly);
            stick(p.sThumbRX, p.sThumbRY, 0.20f, g_rx, g_ry);
        }
    }
    g_prev = g_held;
    g_held = held;
    uint32_t down = g_held & ~g_prev;
    if (down || g_lx || g_ly || g_rx || g_ry) g_padActive = true;
    for (int b = 0; b < PB_N; b++) if (down & (1u << b)) g_padLast = b;
    // a screen closing with a button down (A on Resume, B out of the pack): that press doesn't also act in the world
    bool menu = g_screen != SCR_NONE;
    if (g_lastScreen != SCR_NONE && !menu) g_suppress = g_held;
    g_suppress &= g_held;
    g_lastScreen = g_screen;
    // the left stick walks; sprint (a click) holds until you stop
    if (!menu) { g_padMX = g_lx; g_padMY = g_ly; }
    else g_padMX = g_padMY = 0;
    if (padPressed(PA_SPRINT)) g_sprintLatch = !g_sprintLatch;
    if (g_lx * g_lx + g_ly * g_ly < 0.04f && !padHeld(PA_SPRINT)) g_sprintLatch = false;
    // rumble
    if (pSet && g_idx >= 0) {
        static bool on = false;
        if (g_rumbleT > 0) {
            g_rumbleT -= dt;
            float s = g_rumbleT > 0 && g_padVibe ? g_rumbleS : 0;
            XINPUT_VIBRATION v{(WORD)(s * 65535), (WORD)(s * 0.6f * 65535)};
            pSet((DWORD)g_idx, &v);
            on = s > 0;
        } else if (on) {
            XINPUT_VIBRATION v{0, 0};
            pSet((DWORD)g_idx, &v);
            on = false;
        }
    }
}

static bool bitHeld(int b) { return b >= 0 && b < PB_N && (g_held & (1u << b)); }
static bool bitDown(int b) { return bitHeld(b) && !(g_prev & (1u << b)); }
bool padHeld(int act) {
    if (act == PA_SPRINT && g_sprintLatch) return true;
    int b = g_padBind[act];
    return bitHeld(b) && !(g_suppress & (1u << b));
}
bool padPressed(int act) {
    int b = g_padBind[act];
    return bitDown(b) && !(g_suppress & (1u << b));
}

void padLook(float dt, float& dYaw, float& dPitch) {
    dYaw = dPitch = 0;
    float m = std::sqrt(g_rx * g_rx + g_ry * g_ry);
    if (m <= 0) return;
    float k = std::pow(m, 1.8f) / m;  // (a curve: fine aim near the middle, a fast turn at the rim)
    dYaw = g_rx * k * 3.4f * g_padSens * dt;
    dPitch = g_ry * k * 2.5f * g_padSens * dt * (g_padInvert ? -1.0f : 1.0f);
}

void padRumble(float strength, float seconds) {
    if (!g_padVibe || g_idx < 0) return;
    g_rumbleS = std::max(g_rumbleT > 0 ? g_rumbleS : 0.0f, clampf(strength, 0, 1));
    g_rumbleT = std::max(g_rumbleT, seconds);
}

// ---------------- screens ----------------
// Every hover area the UI tests in a frame (buttons, slots, rows, tabs) is a place the d-pad can jump to.
struct NavR { float x, y, w, h; };
static std::vector<NavR> g_navNext, g_navCur;
void padNavRect(float x, float y, float w, float h) {
    if (g_navNext.size() < 4000) g_navNext.push_back({x, y, w, h});
}
void padNavFrame(float W_, float H_) {
    g_navCur.clear();
    for (auto& r : g_navNext) {
        if (r.w < 6 || r.h < 6 || r.w > W_ * 0.85f || r.h > H_ * 0.34f) continue;  // (whole panels and lists aren't targets)
        if (r.x + r.w < 0 || r.y + r.h < 0 || r.x > W_ || r.y > H_) continue;
        bool dup = false;
        for (auto& c : g_navCur) if (std::fabs(c.x - r.x) < 2 && std::fabs(c.y - r.y) < 2 && std::fabs(c.w - r.w) < 2 && std::fabs(c.h - r.h) < 2) { dup = true; break; }
        if (!dup) g_navCur.push_back(r);
    }
    g_navNext.clear();
}

static void pointerTo(HWND hw, float x, float y) {
    RECT r;
    GetClientRect(hw, &r);
    x = clampf(x, 0, (float)std::max(1L, r.right - 1));
    y = clampf(y, 0, (float)std::max(1L, r.bottom - 1));
    g_mouseX = x; g_mouseY = y;
    POINT p{(LONG)x, (LONG)y};
    ClientToScreen(hw, &p);
    SetCursorPos(p.x, p.y);
}

// The target nearest the pointer in a direction: mostly along it, a little to the side.
static bool jump(float dx, float dy, float& ox, float& oy) {
    float best = 1e30f;
    float px = g_mouseX, py = g_mouseY;
    for (auto& r : g_navCur) {
        float cx = r.x + r.w / 2, cy = r.y + r.h / 2;
        if (px >= r.x && px < r.x + r.w && py >= r.y && py < r.y + r.h) continue;  // (the one under the pointer)
        float vx = cx - px, vy = cy - py;
        float along = vx * dx + vy * dy, side = std::fabs(vx * dy - vy * dx);
        // (the edge nearest the pointer along the direction, so a wide button beside a slot still counts as beside it)
        float edge = dx > 0 ? r.x - px : dx < 0 ? px - (r.x + r.w) : dy > 0 ? r.y - py : py - (r.y + r.h);
        if (along <= 2 || edge < -2) continue;
        float sideGap = dx != 0 ? std::max(0.0f, std::max(r.y - py, py - (r.y + r.h))) : std::max(0.0f, std::max(r.x - px, px - (r.x + r.w)));
        if (sideGap > along * 2.5f + 40) continue;
        float score = std::max(0.0f, edge) + sideGap * 2.2f + side * 0.15f;
        if (score < best) { best = score; ox = cx; oy = cy; }
    }
    return best < 1e30f;
}

void padMenu(float dt, void* hwndv, bool& esc) {
    HWND hw = (HWND)hwndv;
    if (g_idx < 0 || !hw || GetForegroundWindow() != hw) return;
    if (menuRebinding()) return;  // (the Controls tab is waiting for a button: it reads g_padLast)
    // a screen just opened with the pad in hand: the pointer goes to the button or slot nearest the middle
    static int seen = SCR_NONE;
    static int settle = 0;
    if (seen != g_screen) { seen = g_screen; settle = 2; }
    if (settle > 0 && --settle == 0 && g_padActive && !g_navCur.empty()) {
        RECT r;
        GetClientRect(hw, &r);
        float mx = r.right * 0.5f, my = r.bottom * 0.5f, best = 1e30f, bx = mx, by = my;
        bool inside = false;
        for (auto& n : g_navCur) inside |= g_mouseX >= n.x && g_mouseX < n.x + n.w && g_mouseY >= n.y && g_mouseY < n.y + n.h;
        if (!inside) {
            for (auto& n : g_navCur) {
                float cx = n.x + n.w / 2, cy = n.y + n.h / 2, d = (cx - mx) * (cx - mx) + (cy - my) * (cy - my);
                if (d < best) { best = d; bx = cx; by = cy; }
            }
            pointerTo(hw, bx, by);
        }
    }
    // the left stick: the pointer, faster the further it leans
    if (g_lx || g_ly) {
        RECT r;
        GetClientRect(hw, &r);
        float m = std::sqrt(g_lx * g_lx + g_ly * g_ly);
        float sp = r.bottom * 1.1f * m * m / m;
        pointerTo(hw, g_mouseX + g_lx * sp * dt, g_mouseY - g_ly * sp * dt);
    }
    // the d-pad: to the next target, repeating while held
    static float rep[4] = {0, 0, 0, 0};
    static const int DB[4] = {PB_UP, PB_DOWN, PB_LEFT, PB_RIGHT};
    static const float DX[4] = {0, 0, -1, 1}, DY[4] = {-1, 1, 0, 0};
    for (int i = 0; i < 4; i++) {
        bool go = false;
        if (bitDown(DB[i])) { go = true; rep[i] = 0.38f; }
        else if (bitHeld(DB[i])) { rep[i] -= dt; if (rep[i] <= 0) { go = true; rep[i] = 0.11f; } }
        float tx = 0, ty = 0;
        if (go && bitHeld(PB_A) && DX[i] != 0) { pointerTo(hw, g_mouseX + DX[i] * 6, g_mouseY); continue; }  // (A held on a slider: the d-pad nudges it)
        if (go && jump(DX[i], DY[i], tx, ty)) { pointerTo(hw, tx, ty); uiSnd(SND_UI_TICK, 0.2f); }
    }
    // buttons
    if (bitDown(PB_A)) { g_click = true; g_mouseHeld = true; }
    else if (!bitHeld(PB_A) && (g_prev & (1u << PB_A))) g_mouseHeld = false;
    if (bitDown(PB_X)) g_rclick = true;
    if (bitDown(PB_Y)) { g_click = true; g_shift = true; }
    if (bitDown(PB_B) || bitDown(PB_START)) esc = true;
    // the right stick (or the shoulders) scroll lists, pages and the map's zoom
    static float acc = 0;
    acc += g_ry * dt * 9.0f;
    if (bitDown(PB_LB)) acc += 1;
    if (bitDown(PB_RB)) acc -= 1;
    while (acc >= 1) { g_wheelMenu += 1; acc -= 1; }
    while (acc <= -1) { g_wheelMenu -= 1; acc += 1; }
    if (!g_ry) acc *= 0.8f;
}

// With the pad in use, the game's own words for keys and mouse buttons become its buttons.
std::string padWords(const std::string& s) {
    if (!g_padActive || g_idx < 0) return s;
    std::string brk = padBtnName(g_padBind[PA_BREAK]), use = padBtnName(g_padBind[PA_USE]);
    std::string pack = padBtnName(g_padBind[PA_PACK]), guide = padBtnName(g_padBind[PA_GUIDE]);
    std::string goals = padBtnName(g_padBind[PA_GOALS]), map = padBtnName(g_padBind[PA_MAP]), crouch = padBtnName(g_padBind[PA_CROUCH]);
    const std::pair<const char*, std::string> R[] = {
        {"left-click", brk}, {"Left-click", brk}, {"left click", brk}, {"Left click", brk},
        {"right-click", use}, {"Right-click", use}, {"right click", use}, {"Right click", use},
        {"Press E", "Press " + pack}, {"(E)", "(" + pack + ")"}, {"(J)", "(" + guide + ")"}, {"(H)", "(" + goals + ")"},
        {"(M)", "(" + map + ")"}, {"press H", "press " + goals}, {"Press H", "Press " + goals}, {"press J", "press " + guide},
        {"Press J", "Press " + guide}, {"crouch (C)", "crouch (" + crouch + ")"}};
    std::string o = s;
    for (auto& r : R) {
        size_t n = strlen(r.first);
        for (size_t at = o.find(r.first); at != std::string::npos; at = o.find(r.first, at + r.second.size())) o.replace(at, n, r.second);
    }
    return o;
}

// The title screen and the worlds: each world lives in its own folder under saves\ next to the exe (world.sav, the
// game itself, and world.ini, its name, seed, difficulty and play time). From the title you play, make, rename, copy
// and delete worlds, and open the settings. The pause menu (Esc in a world) is here too.
#include "bryce.h"
#include <algorithm>
#include <cctype>
#include <cstring>
#include <ctime>

std::string g_worldDir;

static const v4 C_BRASS{0.878f, 0.706f, 0.361f, 1}, C_PARCH{0.937f, 0.890f, 0.784f, 1}, C_DIM{0.62f, 0.56f, 0.47f, 1};
static const v4 C_EMBER0{0.85f, 0.42f, 0.30f, 1}, C_SAFE_BAD{0.95f, 0.58f, 0.10f, 1};
#define C_EMBER (g_safeColours ? C_SAFE_BAD : C_EMBER0)  // (Access: safe colours)

// ---------------- the worlds on disk ----------------
struct WorldInfo {
    std::string folder;  // under saves\ (stays the same when the world is renamed)
    std::string name;
    uint32_t seed = 0;
    int diff = surv::NORMAL;
    int64_t created = 0, played = 0;  // unix time
    double playSecs = 0;
    bool hasSave = false;
};
static std::vector<WorldInfo> g_worlds;
static WorldInfo g_cur;  // the world being played
static double g_playSecs = 0;

static std::string savesDir() { return g_dir + "saves\\"; }
static std::string folderPath(const std::string& folder) { return savesDir() + folder + "\\"; }
static bool fileExists(const std::string& p) { DWORD a = GetFileAttributesA(p.c_str()); return a != INVALID_FILE_ATTRIBUTES && !(a & FILE_ATTRIBUTE_DIRECTORY); }
static bool dirExists(const std::string& p) { DWORD a = GetFileAttributesA(p.c_str()); return a != INVALID_FILE_ATTRIBUTES && (a & FILE_ATTRIBUTE_DIRECTORY); }

static bool readInfo(const std::string& folder, WorldInfo& w) {
    w = WorldInfo{};
    w.folder = folder;
    w.name = folder;
    std::string dir = folderPath(folder);
    w.hasSave = fileExists(dir + "world.sav");
    FILE* f = fopen((dir + "world.ini").c_str(), "r");
    if (!f) return w.hasSave;
    char line[256];
    while (fgets(line, sizeof line, f)) {
        std::string l = line;
        while (!l.empty() && (l.back() == '\n' || l.back() == '\r')) l.pop_back();
        auto val = [&](const char* key) -> const char* {
            size_t n = strlen(key);
            if (l.compare(0, n, key) != 0) return nullptr;
            const char* p = l.c_str() + n;
            while (*p == ' ') p++;
            if (*p != '=') return nullptr;
            p++;
            while (*p == ' ') p++;
            return p;
        };
        if (const char* v = val("name")) { if (*v) w.name = v; }
        else if (const char* v = val("seed")) w.seed = (uint32_t)strtoul(v, nullptr, 10);
        else if (const char* v = val("difficulty")) w.diff = std::max(0, std::min((int)surv::DIFF_N - 1, atoi(v)));
        else if (const char* v = val("created")) w.created = strtoll(v, nullptr, 10);
        else if (const char* v = val("played")) w.played = strtoll(v, nullptr, 10);
        else if (const char* v = val("playtime")) w.playSecs = atof(v);
    }
    fclose(f);
    return true;
}
static void writeInfo(const WorldInfo& w) {
    FILE* f = fopen((folderPath(w.folder) + "world.ini").c_str(), "w");
    if (!f) return;
    fprintf(f, "name = %s\nseed = %u\ndifficulty = %d\ncreated = %lld\nplayed = %lld\nplaytime = %.0f\n", w.name.c_str(), w.seed, w.diff,
            (long long)w.created, (long long)w.played, w.playSecs);
    fclose(f);
}
static void scanWorlds() {
    g_worlds.clear();
    WIN32_FIND_DATAA fd;
    HANDLE h = FindFirstFileA((savesDir() + "*").c_str(), &fd);
    if (h == INVALID_HANDLE_VALUE) return;
    do {
        if (!(fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) || fd.cFileName[0] == '.') continue;
        WorldInfo w;
        if (readInfo(fd.cFileName, w)) g_worlds.push_back(w);
    } while (FindNextFileA(h, &fd));
    FindClose(h);
    std::sort(g_worlds.begin(), g_worlds.end(), [](const WorldInfo& a, const WorldInfo& b) {
        return a.played != b.played ? a.played > b.played : a.name < b.name;
    });
}
// A folder name from a world's name: letters, digits, spaces, - and _; a number added if it's taken.
static std::string newFolder(const std::string& name) {
    std::string base;
    for (char c : name)
        if (isalnum((unsigned char)c) || c == ' ' || c == '-' || c == '_') base += c;
    while (!base.empty() && base.back() == ' ') base.pop_back();
    while (!base.empty() && base[0] == ' ') base.erase(base.begin());
    if (base.empty()) base = "World";
    if (base.size() > 40) base.resize(40);
    std::string f = base;
    for (int i = 2; dirExists(folderPath(f)) || fileExists(savesDir() + f); i++) f = base + " " + std::to_string(i);
    return f;
}
static std::string uniqueName(const std::string& want) {
    auto taken = [](const std::string& n) { for (auto& w : g_worlds) if (w.name == n) return true; return false; };
    if (!taken(want)) return want;
    for (int i = 2;; i++) { std::string n = want + " (" + std::to_string(i) + ")"; if (!taken(n)) return n; }
}
// Every file in a world's folder (worlds hold no subfolders).
template <class F> static void eachFile(const std::string& dir, F fn) {
    WIN32_FIND_DATAA fd;
    HANDLE h = FindFirstFileA((dir + "*").c_str(), &fd);
    if (h == INVALID_HANDLE_VALUE) return;
    do { if (!(fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)) fn(std::string(fd.cFileName)); } while (FindNextFileA(h, &fd));
    FindClose(h);
}
static bool deleteWorld(const WorldInfo& w) {
    std::string dir = folderPath(w.folder);
    eachFile(dir, [&](const std::string& f) { DeleteFileA((dir + f).c_str()); });
    return RemoveDirectoryA(dir.c_str()) != 0;
}
static bool copyWorld(const WorldInfo& w) {
    WorldInfo c = w;
    c.name = uniqueName(w.name + " copy");
    c.folder = newFolder(c.name);
    std::string from = folderPath(w.folder), to = folderPath(c.folder);
    if (!CreateDirectoryA(to.c_str(), nullptr)) return false;
    bool ok = true;
    eachFile(from, [&](const std::string& f) { if (f != "world.sav.tmp") ok = ok && CopyFileA((from + f).c_str(), (to + f).c_str(), TRUE); });
    c.created = c.played = (int64_t)time(nullptr);  // (at the top of the list)
    writeInfo(c);
    return ok;
}

// A seed from what was typed: a number as it is, words hashed, nothing a random one.
static uint32_t seedFrom(const std::string& s) {
    std::string t = s;
    while (!t.empty() && t.back() == ' ') t.pop_back();
    if (t.empty()) return (uint32_t)GetTickCount() ^ (uint32_t)time(nullptr) * 2654435761u;
    bool num = true;
    for (size_t i = 0; i < t.size(); i++) num = num && (isdigit((unsigned char)t[i]) || (i == 0 && t[i] == '-'));
    if (num && t.size() <= 11) return (uint32_t)strtoll(t.c_str(), nullptr, 10);
    uint32_t h = 2166136261u;  // FNV-1a
    for (unsigned char c : t) { h ^= c; h *= 16777619u; }
    return h;
}

// ---------------- playing a world ----------------
static std::string g_status;  // a line under the list (what went wrong, what was done)
// A free name for a file kept aside: base, then base.2, base.3 ... (an earlier one is never written over)
static std::string freeName(const std::string& base) {
    if (!fileExists(base)) return base;
    for (int i = 2; i < 1000; i++) { std::string t = base + "." + std::to_string(i); if (!fileExists(t)) return t; }
    return base + ".last";
}
// false: the world wasn't opened (g_status says why)
static bool playWorld(const WorldInfo& w) {
    g_cur = w;
    g_worldDir = folderPath(w.folder);
    g_saveFile = "world.sav";  // (v117: the home world; voyageAfterOpen goes on to dest.sav if the player was there)
    clearMessages();
    tutorialClear();  // (a saved world sets its own goals in loadGame)
    bool loaded = false;
    std::string sav = g_worldDir + "world.sav";
    if (w.hasSave) {
        // the save as it was when the world was last opened, before this session writes over it (v117)
        CopyFileA(sav.c_str(), (sav + ".prev").c_str(), FALSE);
        loaded = loadGame();
        if (!loaded && g_loadResult == LOAD_NEWER) {  // (a newer Bryce's save: left as it is, and the world isn't opened)
            char m[200];
            snprintf(m, sizeof m, "%s was saved by a newer Bryce (save version %u; this one reads up to %u). Nothing was changed.", w.name.c_str(), g_loadVer, saveVersion());
            g_status = m;
            logf("%s\n", m);
            g_worldDir.clear();
            return false;
        }
        if (!loaded) {  // (keep the file that couldn't be read rather than writing over it)
            std::string keep = freeName(sav + ".unreadable");
            MoveFileExA(sav.c_str(), keep.c_str(), MOVEFILE_REPLACE_EXISTING);
            logf("world.sav kept as %s\n", keep.c_str());
        }
    }
    if (!loaded) {
        g_surv.diff = (uint8_t)w.diff;
        newWorld(w.seed, false);
        if (w.hasSave) {
            clearMessages();
            say(g_loadResult == LOAD_OLD ? TR("This world's save is from before v78 and can't be read. It is kept as world.sav.unreadable; a fresh world of the same seed was started.")
                                         : TR("This world's save could not be read. It is kept as world.sav.unreadable (and the last good one as world.sav.prev); a fresh world of the same seed was started."), false);
        }
    }
    g_cur.seed = W.gen.seed;
    if (loaded) voyageAfterOpen();
    g_playSecs = g_cur.playSecs;
    g_cur.played = (int64_t)time(nullptr);
    g_screen = SCR_NONE;
    g_spectator = g_xray = g_caveView = false;
    saveGame();  // (a new world is on disk at once; world.ini gets the time it was opened)
    return true;
}
void worldSaved() {
    if (g_worldDir.empty()) return;
    if (g_saveFile == "world.sav") g_cur.seed = W.gen.seed;  // (v117: the list keeps the home world's seed, not the destination's)
    g_cur.diff = g_surv.diff;
    g_cur.playSecs = g_playSecs;
    g_cur.played = (int64_t)time(nullptr);
    writeInfo(g_cur);
}
void menuTick(float dt) { if (!g_worldDir.empty()) g_playSecs += dt; }

// ---------------- the pages ----------------
enum Page { P_LIST, P_NEW, P_RENAME, P_DELETE, P_SETTINGS, P_ABOUT };
static int g_page = P_LIST, g_pausePage = P_LIST;
static int g_sel = -1, g_scroll = 0;
static std::string g_fName, g_fSeed;
static int g_fDiff = surv::NORMAL;
static int g_focus = 0;  // the text field being typed in

void menuInit() {
    CreateDirectoryA(savesDir().c_str(), nullptr);
    scanWorlds();
    // A world from before the title screen (world.sav next to the exe) becomes the first world in the list.
    std::string old = g_dir + "world.sav";
    if (fileExists(old)) {
        WorldInfo w;
        w.name = uniqueName(TR("My world"));
        w.folder = newFolder(w.name);
        if (CreateDirectoryA(folderPath(w.folder).c_str(), nullptr) && MoveFileA(old.c_str(), (folderPath(w.folder) + "world.sav").c_str())) {
            if (FILE* f = fopen((folderPath(w.folder) + "world.sav").c_str(), "rb")) {  // (the seed is the third word)
                uint32_t hd[3] = {};
                if (fread(hd, 4, 3, f) == 3) w.seed = hd[2];
                fclose(f);
            }
            w.created = w.played = (int64_t)time(nullptr);
            writeInfo(w);
            logf("moved world.sav into saves\\%s\\\n", w.folder.c_str());
            scanWorlds();
        }
    }
    // The backdrop: the landscape of the world played last (never saved), the camera turning slowly over it.
    newWorld(g_worlds.empty() ? 1u : g_worlds[0].seed, false);
    clearMessages();
    g_worldDir.clear();
    g_screen = SCR_TITLE;
    g_page = P_LIST;
    g_sel = g_worlds.empty() ? -1 : 0;
}

void menuToTitle() {
    saveGame();
    g_worldDir.clear();
    g_screen = SCR_TITLE;
    g_page = g_pausePage = P_LIST;
    g_spectator = g_xray = g_caveView = false;
    scanWorlds();
    g_sel = g_worlds.empty() ? -1 : 0;
    g_scroll = 0;
    g_status.clear();
}

// (the Controls tab: which tab, and the action waiting for its new key)
static int g_setTab = 0, g_rebind = -1, g_padRebind = -1;
bool menuRebinding() { return g_rebind >= 0 || g_padRebind >= 0; }
bool menuBack() {
    g_focus = 0;
    g_rebind = g_padRebind = -1;
    if (g_screen == SCR_TITLE) { if (g_page != P_LIST) { g_page = P_LIST; return true; } return false; }
    if (g_screen == SCR_PAUSE && g_pausePage != P_LIST) { g_pausePage = P_LIST; return true; }
    return false;
}

// A one-line text field: click to type in it; Enter returns true.
static bool textField(float x, float y, float w, float h, std::string& s, int id, size_t maxLen, const char* hint) {
    float U = uiScale();
    bool o = uiOver(x, y, w, h);
    if (g_click && o) g_focus = id;
    bool on = g_focus == id, enter = false;
    if (on) {
        for (char c : g_typed) {
            if (c == '\b') { if (!s.empty()) s.pop_back(); }
            else if (c == '\r') enter = true;
            else if (c >= 32 && c < 127 && s.size() < maxLen) s += c;
        }
    }
    uiRect(x, y, w, h, on ? v4{0.10f, 0.08f, 0.06f, 0.98f} : v4{0.16f, 0.12f, 0.09f, 0.97f});
    uiFrame(x, y, w, h, on ? C_BRASS : v4{0.878f, 0.706f, 0.361f, 0.5f}, on ? 2.0f : 1.2f);
    float ts = 17 * U, ty = y + (h - ts) / 2;
    if (s.empty() && !on) uiText(x + 10 * U, ty, ts, hint, C_DIM);
    else {
        uiText(x + 10 * U, ty, ts, s, C_PARCH);
        if (on && (GetTickCount() / 500) % 2 == 0) uiRect(x + 10 * U + uiTextW(s, ts) + 2 * U, ty, 2 * U, ts, C_PARCH);
    }
    return enter;
}

static std::string ago(int64_t t) {
    if (t <= 0) return TR("never");
    time_t tt = (time_t)t;
    struct tm* lt = localtime(&tt);
    if (!lt) return "?";
    char b[64];
    strftime(b, sizeof b, "%b %d, %Y %H:%M", lt);
    return b;
}
static std::string hours(double s) {
    int m = (int)(s / 60);
    char b[32];
    if (m < 60) snprintf(b, sizeof b, TR("%d min"), m);
    else snprintf(b, sizeof b, TR("%d h %d min"), m / 60, m % 60);
    return b;
}

// The settings: the same page from the title and from the pause menu. Four tabs (v117): Game, Sound, Controls
// (key rebinding, v115) and Access (brightness, interface and text size, subtitles, invert mouse).
static void settingsPage(float x, float y, float w) {
    float U = uiScale(), bh = 40 * U, gap = 50 * U;
    float hw = (w - 10 * U) / 2;
    {
        static const char* TAB[5] = {TRN("Game"), TRN("Sound"), TRN("Keys"), TRN("Controller"), TRN("Access")};
        static const int TID[5] = {0, 2, 1, 4, 3};  // (Controls keeps its old number; the controller is v122)
        float tw = (w - 40 * U) / 5;
        for (int i = 0; i < 5; i++) {
            std::string l = g_setTab == TID[i] ? std::string("[ ") + TR(TAB[i]) + " ]" : TR(TAB[i]);
            if (uiButton(x + i * (tw + 10 * U), y, tw, 34 * U, l)) { g_setTab = TID[i]; g_rebind = g_padRebind = -1; }
        }
    }
    y += 46 * U;
    float rx = x + hw + 10 * U;  // the right column
    if (g_setTab == 4) {  // the controller: each action's button (click it, then press the button), look speed, rumble
        if (g_padRebind >= 0 && g_padLast >= 0) {
            for (int i = 0; i < PA_N; i++) if (i != g_padRebind && g_padBind[i] == g_padLast) g_padBind[i] = g_padBind[g_padRebind];  // (a swap)
            g_padBind[g_padRebind] = g_padLast;
            g_settingsDirty = true;
            g_padRebind = -1;
        }
        if (g_padRebind >= 0 && g_lastKey == VK_ESCAPE) g_padRebind = -1;
        float rh = 32 * U, rg = 37 * U, cw = (w - 20 * U) / 3;
        for (int i = 0; i < PA_N; i++) {
            float cx = x + (i % 3) * (cw + 10 * U), cy = y + (i / 3) * rg;
            std::string lab = TRF("%s: %s", TR(PAD_ACT_LABEL[i]), g_padRebind == i ? TR("press...") : padBtnName(g_padBind[i]));
            if (uiButton(cx, cy, cw, rh, lab)) { g_padRebind = i; g_padLast = -1; g_lastKey = -1; }
        }
        y += ((PA_N + 2) / 3) * rg + 4 * U;
        float bh2 = 36 * U, g2 = 42 * U;
        if (uiSlider(x, y, hw, bh2, TR("Look speed"), g_padSens, 0.2f, 3.0f, "%.2f")) g_settingsDirty = true;
        if (uiButton(rx, y, hw, bh2, g_padInvert ? TR("Invert look: on") : TR("Invert look: off"))) { g_padInvert = !g_padInvert; g_settingsDirty = true; }
        y += g2;
        if (uiButton(x, y, hw, bh2, g_padVibe ? TR("Vibration: on") : TR("Vibration: off"))) { g_padVibe = !g_padVibe; g_settingsDirty = true; if (g_padVibe) padRumble(0.5f, 0.25f); }
        if (uiButton(rx, y, hw, bh2, TR("Default buttons"))) {
            for (int i = 0; i < PA_N; i++) g_padBind[i] = PAD_DEFAULT[i];
            g_padSens = 1; g_padInvert = false; g_padVibe = true;
            g_settingsDirty = true;
        }
        y += g2;
        uiTextC(x + w / 2, y, 13 * U, padConnected() ? TR("Controller found. Left stick walks, right stick looks; sprint stays on until you stop.")
                                                    : TR("No controller found (an Xbox pad, or one that works like it). Plug one in at any time."), C_DIM);
        uiTextC(x + w / 2, y + 17 * U, 13 * U, TR("On screens: stick or d-pad points, A click, X half, Y move a stack, B back, right stick scrolls."), C_DIM);
        return;
    }
    if (g_setTab == 1) {  // each action: click, then press the key for it (Esc cancels)
        if (g_rebind >= 0 && g_padLast >= 0) g_rebind = -1;  // (a pad button cancels waiting for a key)
        if (g_rebind >= 0 && g_lastKey >= 0) {
            if (g_lastKey != VK_ESCAPE && g_lastKey != VK_LBUTTON) {
                for (int i = 0; i < BIND_N; i++) if (i != g_rebind && g_bind[i] == g_lastKey) g_bind[i] = g_bind[g_rebind];  // (a swap: no key does two things)
                g_bind[g_rebind] = g_lastKey;
                g_settingsDirty = true;
            }
            g_rebind = -1;
        }
        float rh = 34 * U, rg = 40 * U;
        for (int i = 0; i < BIND_N; i++) {
            float cx = x + (i % 2) * (hw + 10 * U), cy = y + (i / 2) * rg;
            std::string lab = TRF("%s: %s", TR(BIND_LABEL[i]), g_rebind == i ? TR("press a key...") : keyName(g_bind[i]).c_str());
            if (uiButton(cx, cy, hw, rh, lab)) { g_rebind = i; g_lastKey = -1; g_padLast = -1; }
        }
        y += ((BIND_N + 1) / 2) * rg + 6 * U;
        uiTextC(x + w / 2, y, 13 * U, TR("Ctrl always crouches too. The mouse buttons and 1-9 stay as they are."), C_DIM);
        y += 24 * U;
        if (uiButton(x, y, w, 34 * U, TR("Default keys"))) {
            static const int DEF[BIND_N] = {'W', 'S', 'A', 'D', VK_SPACE, VK_SHIFT, 'C', 'E', 'Q', 'J', 'M', 'H'};
            for (int i = 0; i < BIND_N; i++) g_bind[i] = DEF[i];
            g_settingsDirty = true;
        }
        return;
    }
    if (g_setTab == 2) {  // sound: the master volume, then each kind under it
        float vol = g_volume * 100, mu = g_musicVol * 100;
        if (uiSlider(x, y, hw, bh, TR("Volume"), vol, 0, 100, "%.0f")) { g_volume = vol / 100; g_settingsDirty = true; }
        if (uiSlider(rx, y, hw, bh, TR("Music"), mu, 0, 100, "%.0f")) { g_musicVol = mu / 100; g_settingsDirty = true; }
        y += gap;
        float fx = g_fxVol * 100, am = g_ambVol * 100;
        if (uiSlider(x, y, hw, bh, TR("Effects"), fx, 0, 100, "%.0f")) { g_fxVol = fx / 100; g_settingsDirty = true; }
        if (uiSlider(rx, y, hw, bh, TR("Ambience"), am, 0, 100, "%.0f")) { g_ambVol = am / 100; g_settingsDirty = true; }
        y += gap;
        if (uiButton(x, y, w, bh, g_subtitles ? TR("Subtitles: on") : TR("Subtitles: off"))) { g_subtitles = !g_subtitles; g_settingsDirty = true; }
        y += gap;
        uiWrap(x, y, w, 13 * U, TR("Subtitles name the sounds around you at the bottom right, with < or > for the side they come from."), C_DIM);
        return;
    }
    if (g_setTab == 3) {  // accessibility
        if (uiSlider(x, y, hw, bh, TR("Brightness"), g_bright, 0.6f, 1.6f, "%.2f")) g_settingsDirty = true;
        float um = g_uiMul;
        if (uiSlider(rx, y, hw, bh, TR("Interface size"), um, 0.75f, 1.5f, "%.2f")) { g_uiMul = um; g_settingsDirty = true; }
        y += gap;
        if (uiSlider(x, y, hw, bh, TR("Text size"), g_textMul, 1.0f, 1.4f, "%.2f")) g_settingsDirty = true;
        if (uiButton(rx, y, hw, bh, g_subtitles ? TR("Subtitles: on") : TR("Subtitles: off"))) { g_subtitles = !g_subtitles; g_settingsDirty = true; }
        y += gap;
        if (uiButton(x, y, hw, bh, g_invertY ? TR("Invert mouse: on") : TR("Invert mouse: off"))) { g_invertY = !g_invertY; g_settingsDirty = true; }
        if (uiButton(rx, y, hw, bh, TR("Reset these"))) {
            g_bright = 1; g_uiMul = 1; g_textMul = 1; g_subtitles = false; g_invertY = false;
            g_cbFilter = 0; g_cbStrength = 1; g_safeColours = false;  // (not the language)
            g_settingsDirty = true;
        }
        y += gap;
        // colour vision: a filter for the whole picture, and safe colours for the interface's good and bad
        static const char* CB[4] = {TRN("Colour filter: off"), TRN("Colour filter: red-weak"), TRN("Colour filter: green-weak"), TRN("Colour filter: blue-weak")};
        if (uiButton(x, y, hw, bh, TR(CB[std::max(0, std::min(3, g_cbFilter))]))) { g_cbFilter = (g_cbFilter + 1) % 4; g_settingsDirty = true; }
        if (uiButton(rx, y, hw, bh, g_safeColours ? TR("Safe colours: on") : TR("Safe colours: off"))) { g_safeColours = !g_safeColours; g_settingsDirty = true; }
        y += gap;
        if (g_cbFilter > 0) { if (uiSlider(x, y, hw, bh, TR("Filter strength"), g_cbStrength, 0.0f, 1.0f, "%.2f")) g_settingsDirty = true; }
        else uiButton(x, y, hw, bh, TR("Filter strength"), false);
        // the language: each press steps to the next one (English, then the others by name)
        if (uiButton(rx, y, hw, bh, TRF("Language: %s", langName()))) {
            std::vector<LangInfo> ls = langList();
            size_t k = 0;
            while (k < ls.size() && ls[k].code != g_lang) k++;
            langLoad(ls[(k + 1) % ls.size()].code);
            g_settingsDirty = true;
        }
        y += gap;
        uiWrap(x, y, w, 13 * U, TR("Text size makes messages, goals, tips, captions and written pages larger. Interface size scales everything. "
                                   "The colour filter shifts the colours you can't tell apart into ones you can; safe colours show good and bad as blue and orange."), C_DIM);
        return;
    }
    if (uiSlider(x, y, hw, bh, TR("Field of view"), g_fov, 50, 130, "%.0f")) g_settingsDirty = true;
    if (uiSlider(rx, y, hw, bh, TR("Mouse speed"), g_sens, 0.1f, 4.0f, "%.2f")) g_settingsDirty = true;
    y += gap;
    extern int g_viewChunks;
    float vc = (float)g_viewChunks;
    if (uiSlider(x, y, hw, bh, TR("Detail distance"), vc, 4, 32, "%.0f")) { g_viewChunks = (int)(vc + 0.5f); g_settingsDirty = true; }
    {   // render distance presets: Low for older PCs, Max as shipped
        static const char* PN[4] = {TRN("Low"), TRN("Med"), TRN("High"), TRN("Max")};
        static const int PV[4] = {8, 16, 24, 32};
        float pw = (hw - 18 * U) / 4;
        for (int i = 0; i < 4; i++) {
            std::string l = g_viewChunks == PV[i] ? std::string("[") + TR(PN[i]) + "]" : TR(PN[i]);
            if (uiButton(rx + i * (pw + 6 * U), y, pw, bh, l)) { g_viewChunks = PV[i]; g_settingsDirty = true; }
        }
    }
    y += gap;
    if (uiButton(x, y, hw, bh, R.vsync ? TR("VSync: on") : TR("VSync: off"))) { R.vsync = !R.vsync; R.requestResize(); g_settingsDirty = true; }
    if (uiButton(rx, y, hw, bh, isFullscreen() ? TR("Fullscreen: on (F11)") : TR("Fullscreen: off (F11)"))) g_wantFullscreen = true;
    y += gap;
    if (uiButton(x, y, hw, bh, g_invertY ? TR("Invert mouse: on") : TR("Invert mouse: off"))) { g_invertY = !g_invertY; g_settingsDirty = true; }
    y += gap;
    uiWrap(x, y, w, 13 * U, TR("Detail distance is how far full blocks reach, in chunks of 16. Lower it if the game stutters; distant land is still drawn beyond it."), C_DIM);
}

static void diffLine(float x, float y, float w, int d) {
    static const char* WHAT[surv::DIFF_N] = {
        TRN("Only health counts; nothing attacks; you keep everything when you die. Machines cost what their parts list says."),
        TRN("Needs, damage and sickness at half; fewer predators; you keep your hotbar when you die. Big machines cost about half the extra."),
        TRN("The game as it is meant to be played: about 270 hours to the self-replicating factory."),
        TRN("Needs, damage and sickness 1.5x; neutral creatures attack; more predators; big machines cost a quarter more."),
        TRN("Needs, damage and sickness doubled; neutral creatures attack; the most predators; big machines cost half as much again.")};
    uiWrap(x, y, w, 14 * uiScale(), TR(WHAT[std::max(0, std::min((int)surv::DIFF_N - 1, d))]), C_DIM);
}

static void listPage(float W_, float H_) {
    float U = uiScale();
    float w = std::min(W_ - 40 * U, 680 * U), x = (W_ - w) / 2;
    float top = H_ * 0.08f;
    uiTextC(W_ / 2, top, 64 * U, "BRYCE", C_BRASS);
    float y = top + 84 * U;
    float bh = 42 * U, gapB = 8 * U;
    float buttonsH = 3 * bh + 2 * gapB + 30 * U;
    float listH = std::max(120 * U, H_ - y - buttonsH - 40 * U);
    uiPanel(x, y, w, listH);
    float row = 58 * U;
    int vis = std::max(1, (int)((listH - 12 * U) / row));
    int n = (int)g_worlds.size();
    if (uiOver(x, y, w, listH)) g_scroll -= g_wheelMenu;
    g_scroll = std::max(0, std::min(std::max(0, n - vis), g_scroll));
    if (n == 0) uiTextC(W_ / 2, y + listH / 2 - 10 * U, 17 * U, TR("No worlds yet. Make one with New world."), C_DIM);
    static DWORD lastClick = 0;
    static int lastIdx = -1;
    bool play = false;
    for (int k = 0; k < vis && k + g_scroll < n; k++) {
        int i = k + g_scroll;
        const WorldInfo& wi = g_worlds[i];
        float ry = y + 6 * U + k * row, rx = x + 6 * U, rw = w - 12 * U;
        bool o = uiOver(rx, ry, rw, row - 4 * U);
        uiRect(rx, ry, rw, row - 4 * U, i == g_sel ? v4{0.36f, 0.27f, 0.17f, 0.97f} : o ? v4{0.25f, 0.19f, 0.13f, 0.9f} : v4{0.18f, 0.14f, 0.10f, 0.8f});
        if (i == g_sel) uiFrame(rx, ry, rw, row - 4 * U, C_BRASS, 1.5f);
        uiText(rx + 12 * U, ry + 7 * U, 19 * U, wi.name, C_PARCH);
        std::string sub = TRF("%s   seed %u   played %s   last %s", TR(surv::diffName(wi.diff)), wi.seed, hours(wi.playSecs).c_str(), ago(wi.played).c_str()) +
                          (wi.hasSave ? "" : TR("   (not started)"));
        uiHudText(rx + 12 * U, ry + 32 * U, 14 * U, sub, C_DIM);
        if (o && g_click) {
            DWORD now = GetTickCount();
            if (lastIdx == i && now - lastClick < 400) play = true;
            lastClick = now; lastIdx = i; g_sel = i;
            g_status.clear();
            g_click = false;
        }
    }
    if (n > vis) {  // where the list is scrolled to
        float th = listH * vis / n, ty = y + (listH - th) * g_scroll / std::max(1, n - vis);
        uiRect(x + w - 5 * U, ty, 3 * U, th, {0.878f, 0.706f, 0.361f, 0.6f});
    }
    bool has = g_sel >= 0 && g_sel < n;
    y += listH + 12 * U;
    if (!g_status.empty()) uiTextC(W_ / 2, y, 15 * U, g_status, C_EMBER);
    y += 24 * U;
    float hw = (w - gapB) / 2, tw = (w - 2 * gapB) / 3;
    if (uiButton(x, y, hw, bh, TR("Play selected world"), has) || (play && has)) { playWorld(g_worlds[g_sel]); return; }  // (not opened: the reason is on the status line)
    if (uiButton(x + hw + gapB, y, hw, bh, TR("New world"))) {
        g_page = P_NEW;
        g_fName = uniqueName(TR("New world"));
        g_fSeed.clear();
        g_fDiff = surv::NORMAL;
        g_focus = 1;
        g_click = false;
        return;
    }
    y += bh + gapB;
    if (uiButton(x, y, tw, bh, TR("Rename"), has)) { g_page = P_RENAME; g_fName = g_worlds[g_sel].name; g_focus = 1; g_click = false; return; }
    if (uiButton(x + tw + gapB, y, tw, bh, TR("Copy"), has)) {
        bool ok = copyWorld(g_worlds[g_sel]);
        scanWorlds();
        g_sel = g_worlds.empty() ? -1 : 0;
        g_scroll = 0;
        g_status = ok ? TRF("Copied: %s", g_worlds[0].name.c_str()) : TR("Couldn't copy all of that world.");
    }
    if (uiButton(x + 2 * (tw + gapB), y, tw, bh, TR("Delete"), has)) { g_page = P_DELETE; g_click = false; return; }
    y += bh + gapB;
    if (uiButton(x, y, tw, bh, TR("Settings"))) { g_page = P_SETTINGS; g_click = false; return; }
    if (uiButton(x + tw + gapB, y, tw, bh, TR("About"))) { g_page = P_ABOUT; g_click = false; return; }
    extern bool g_wantQuit;
    if (uiButton(x + 2 * (tw + gapB), y, tw, bh, TR("Quit game"))) g_wantQuit = true;
    uiTextC(W_ / 2, H_ - 24 * U, 13 * U, TRF("version %s", BRYCE_VERSION), C_DIM);
}

// About (v130): the version, who made it, the font's licence, and where the worlds are kept.
static void aboutPage(float W_, float H_) {
    float U = uiScale();
    float w = std::min(W_ - 40 * U, 620 * U), ph = std::min(H_ - 40 * U, 470 * U), x = (W_ - w) / 2, y = (H_ - ph) / 2;
    uiPanel(x, y, w, ph);
    uiTextC(W_ / 2, y + 16 * U, 26 * U, "Bryce", C_BRASS);
    uiTextC(W_ / 2, y + 50 * U, 15 * U, TRF("version %s", BRYCE_VERSION), C_DIM);
    float ix = x + 28 * U, iw = w - 56 * U, cy = y + 86 * U;
    cy += uiWrap(ix, cy, iw, 16 * U, TR("A survival and building game: from a knapped flint by a river to a seed ship bound for another star."), C_PARCH) + 14 * U;
    cy += uiWrap(ix, cy, iw, 15 * U, TR("Made by q, with Claude (Anthropic)."), C_PARCH) + 14 * U;
    cy += uiWrap(ix, cy, iw, 14 * U, TR("Interface font: Fira Sans Condensed, under the SIL Open Font License 1.1 (OFL.txt, with the game). Graphics through Vulkan."), C_DIM) + 18 * U;
    std::string dir = dataDir();
    cy += uiWrap(ix, cy, iw, 14 * U, TR("Your worlds, settings and the log are kept in:"), C_PARCH) + 4 * U;
    cy += uiWrap(ix, cy, iw, 14 * U, dir, C_BRASS) + 12 * U;
    if (uiButton(ix, cy, iw, 38 * U, TR("Open that folder"))) {
        std::string d = dir;
        while (!d.empty() && (d.back() == '\\' || d.back() == '/')) d.pop_back();  // (a trailing backslash would escape the closing quote)
        std::string cmd = "explorer.exe \"" + d + "\"";
        STARTUPINFOA si{};
        si.cb = sizeof si;
        PROCESS_INFORMATION pi{};
        if (CreateProcessA(nullptr, &cmd[0], nullptr, nullptr, FALSE, 0, nullptr, nullptr, &si, &pi)) { CloseHandle(pi.hThread); CloseHandle(pi.hProcess); }
    }
    if (uiButton(x + 24 * U, y + ph - 58 * U, w - 48 * U, 40 * U, TR("Back"))) g_page = P_LIST;
}

static void newPage(float W_, float H_) {
    float U = uiScale();
    float w = std::min(W_ - 40 * U, 480 * U), x = (W_ - w) / 2, ph = 420 * U, y = (H_ - ph) / 2;
    uiPanel(x, y, w, ph);
    float ix = x + 24 * U, iw = w - 48 * U;
    uiTextC(W_ / 2, y + 16 * U, 22 * U, TR("New world"), C_BRASS);
    float yy = y + 60 * U;
    uiText(ix, yy, 15 * U, TR("Name"), C_DIM);
    bool enter = textField(ix, yy + 20 * U, iw, 40 * U, g_fName, 1, 40, TR("New world"));
    yy += 76 * U;
    uiText(ix, yy, 15 * U, TR("Seed (blank for a random one; words work too)"), C_DIM);
    enter = textField(ix, yy + 20 * U, iw, 40 * U, g_fSeed, 2, 32, TR("Random")) || enter;
    yy += 76 * U;
    if (uiButton(ix, yy, iw, 40 * U, TRF("Difficulty: %s", TR(surv::diffName(g_fDiff))))) g_fDiff = (g_fDiff + 1) % surv::DIFF_N;
    diffLine(ix, yy + 48 * U, iw, g_fDiff);
    yy = y + ph - 60 * U;
    float hw = (iw - 10 * U) / 2;
    if (uiButton(ix, yy, hw, 40 * U, TR("Create and play")) || enter) {
        WorldInfo w;
        std::string nm = g_fName;
        while (!nm.empty() && nm.back() == ' ') nm.pop_back();
        w.name = uniqueName(nm.empty() ? TR("New world") : nm);
        w.folder = newFolder(w.name);
        w.seed = seedFrom(g_fSeed);
        w.diff = g_fDiff;
        w.created = (int64_t)time(nullptr);
        if (!CreateDirectoryA(folderPath(w.folder).c_str(), nullptr)) { g_status = TR("Couldn't make the world's folder."); g_page = P_LIST; return; }
        writeInfo(w);
        g_focus = 0;
        g_page = P_LIST;
        playWorld(w);
        scanWorlds();
        g_sel = 0;
        return;
    }
    if (uiButton(ix + hw + 10 * U, yy, hw, 40 * U, TR("Cancel"))) { g_page = P_LIST; g_focus = 0; }
}

static void renamePage(float W_, float H_) {
    float U = uiScale();
    if (g_sel < 0 || g_sel >= (int)g_worlds.size()) { g_page = P_LIST; return; }
    float w = std::min(W_ - 40 * U, 480 * U), x = (W_ - w) / 2, ph = 190 * U, y = (H_ - ph) / 2;
    uiPanel(x, y, w, ph);
    float ix = x + 24 * U, iw = w - 48 * U;
    uiTextC(W_ / 2, y + 16 * U, 22 * U, TR("Rename world"), C_BRASS);
    bool enter = textField(ix, y + 60 * U, iw, 40 * U, g_fName, 1, 40, TR("Name"));
    float hw = (iw - 10 * U) / 2, by = y + ph - 60 * U;
    if (uiButton(ix, by, hw, 40 * U, TR("Rename")) || enter) {
        std::string nm = g_fName;
        while (!nm.empty() && nm.back() == ' ') nm.pop_back();
        WorldInfo& wi = g_worlds[g_sel];
        if (!nm.empty() && nm != wi.name) { wi.name = uniqueName(nm); writeInfo(wi); }
        g_page = P_LIST; g_focus = 0;
        return;
    }
    if (uiButton(ix + hw + 10 * U, by, hw, 40 * U, TR("Cancel"))) { g_page = P_LIST; g_focus = 0; }
}

static void deletePage(float W_, float H_) {
    float U = uiScale();
    if (g_sel < 0 || g_sel >= (int)g_worlds.size()) { g_page = P_LIST; return; }
    float w = std::min(W_ - 40 * U, 480 * U), x = (W_ - w) / 2, ph = 190 * U, y = (H_ - ph) / 2;
    uiPanel(x, y, w, ph);
    float ix = x + 24 * U, iw = w - 48 * U;
    uiTextC(W_ / 2, y + 16 * U, 22 * U, TR("Delete world"), C_BRASS);
    uiWrap(ix, y + 56 * U, iw, 16 * U, TRF("Delete \"%s\" for good? It can't be brought back.", g_worlds[g_sel].name.c_str()), C_PARCH);
    float hw = (iw - 10 * U) / 2, by = y + ph - 60 * U;
    if (uiButton(ix, by, hw, 40 * U, TR("Delete it"))) {
        std::string nm = g_worlds[g_sel].name;
        g_status = deleteWorld(g_worlds[g_sel]) ? TRF("Deleted %s.", nm.c_str()) : TRF("Couldn't delete all of %s.", nm.c_str());
        scanWorlds();
        g_sel = g_worlds.empty() ? -1 : std::min(g_sel, (int)g_worlds.size() - 1);
        g_page = P_LIST;
        return;
    }
    if (uiButton(ix + hw + 10 * U, by, hw, 40 * U, TR("Keep it"))) g_page = P_LIST;
}

void drawTitle(float W_, float H_) {
    float U = uiScale();
    uiRect(0, 0, W_, H_, {0.03f, 0.025f, 0.02f, 0.45f});
    if (g_page == P_LIST) listPage(W_, H_);
    else if (g_page == P_ABOUT) aboutPage(W_, H_);
    else if (g_page == P_NEW) newPage(W_, H_);
    else if (g_page == P_RENAME) renamePage(W_, H_);
    else if (g_page == P_DELETE) deletePage(W_, H_);
    else if (g_page == P_SETTINGS) {
        float w = std::min(W_ - 40 * U, 620 * U), x = (W_ - w) / 2, ph = std::min(H_ - 20 * U, 440 * U), y = (H_ - ph) / 2;
        uiPanel(x, y, w, ph);
        settingsPage(x + 24 * U, y + 16 * U, w - 48 * U);
        if (uiButton(x + 24 * U, y + ph - 58 * U, w - 48 * U, 40 * U, TR("Back"))) g_page = P_LIST;
    }
}

void drawPause(float W_, float H_) {
    float U = uiScale();
    uiRect(0, 0, W_, H_, {0, 0, 0, 0.5f});
    float w = 360 * U, x = (W_ - w) / 2;
    if (g_pausePage == P_SETTINGS) {
        float sw = std::min(W_ - 40 * U, 620 * U), sx = (W_ - sw) / 2;
        float ph = std::min(H_ - 20 * U, 440 * U), y = (H_ - ph) / 2;
        float x = sx, w = sw;
        uiPanel(x, y, w, ph);
        settingsPage(x + 20 * U, y + 16 * U, w - 40 * U);
        if (uiButton(x + 20 * U, y + ph - 58 * U, w - 40 * U, 40 * U, TR("Back"))) g_pausePage = P_LIST;
        return;
    }
    float ph = 400 * U, y = (H_ - ph) / 2;
    uiPanel(x, y, w, ph);
    uiTextC(W_ / 2, y + 14 * U, 24 * U, TR("Paused"), C_BRASS);
    uiTextC(W_ / 2, y + 44 * U, 15 * U, g_cur.name, C_DIM);
    extern bool g_wantResume, g_wantQuit;
    float bx = x + 20 * U, bw = w - 40 * U, by = y + 74 * U, step = 50 * U;
    if (uiButton(bx, by, bw, 40 * U, TR("Resume"))) g_wantResume = true;
    by += step;
    if (uiButton(bx, by, bw, 40 * U, TR("Settings"))) { g_pausePage = P_SETTINGS; g_click = false; return; }
    by += step;
    if (uiButton(bx, by, bw, 40 * U, TRF("Difficulty: %s", TR(surv::diffName(g_surv.diff))))) {
        g_surv.diff = (uint8_t)((g_surv.diff + 1) % surv::DIFF_N);
    }
    diffLine(bx, by + 44 * U, bw, g_surv.diff);
    by += step + 24 * U;
    if (uiButton(bx, by, bw, 40 * U, TR("Save and return to title"))) { g_wantTitle = true; g_pausePage = P_LIST; }
    by += step;
    if (uiButton(bx, by, bw, 40 * U, TR("Save and quit game"))) g_wantQuit = true;
}

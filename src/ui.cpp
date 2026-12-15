// Everything drawn flat on the screen: the HUD, the pack and crafting list, station screens and the reader.
#include "bryce.h"
#include "content.h"
#include "atlas_data.h"
#include "hudfont_data.h"
#include "glyphs.h"
#include <algorithm>
#include <cstring>

float g_mouseX = 0, g_mouseY = 0;
bool g_click = false, g_rclick = false, g_shift = false;
int g_wheelMenu = 0;
std::string g_hint;

// ---------------- messages ----------------
struct Msg { std::string s; bool good; float t; };
static std::vector<Msg> g_msgs;
static std::vector<Msg> g_notes;  // lines in the middle of the screen
#ifdef BRYCE_SELFTEST
extern void (*g_sayHook)(const std::string& s, bool good);  // (selftest.cpp listens)
#endif
void notice(const std::string& s) {
    if (s.empty()) return;
#ifdef BRYCE_SELFTEST
    if (g_sayHook) g_sayHook(s, true);
#endif
    g_notes.push_back({s, true, 6});
    if (g_notes.size() > 3) g_notes.erase(g_notes.begin());
    logf("notice: %s\n", s.c_str());
}
void say(const std::string& s, bool good) {
    if (s.empty()) return;
#ifdef BRYCE_SELFTEST
    if (g_sayHook) g_sayHook(s, good);
#endif
    if (!g_msgs.empty() && g_msgs.back().s == s) { g_msgs.back().t = 6; return; }
    g_msgs.push_back({s, good, 6});
    if (g_msgs.size() > 6) g_msgs.erase(g_msgs.begin());
    logf("say: %s\n", s.c_str());
}

void clearMessages() { g_msgs.clear(); g_notes.clear(); }  // (a world is opened from the title screen)

// ---------------- drawing primitives ----------------
static float U = 1;  // UI scale (1 at 720 lines)
static const v4 C_PANEL{0.118f, 0.090f, 0.071f, 0.94f}, C_SLOT{0.180f, 0.141f, 0.106f, 0.95f}, C_SLOT_HI{0.29f, 0.22f, 0.15f, 0.95f};
static const v4 C_BRASS{0.878f, 0.706f, 0.361f, 1}, C_PARCH{0.937f, 0.890f, 0.784f, 1}, C_DIM{0.62f, 0.56f, 0.47f, 1};
static const v4 C_MOSS0{0.498f, 0.627f, 0.353f, 1}, C_EMBER0{0.85f, 0.42f, 0.30f, 1};
// Safe colours (Access tab): good and bad as sky blue and orange (Okabe-Ito), which every kind of colour vision
// tells apart, instead of green and red; bad messages also get a "!" mark.
static const v4 C_SAFE_GOOD{0.34f, 0.71f, 0.91f, 1}, C_SAFE_BAD{0.95f, 0.58f, 0.10f, 1};
#define C_MOSS (g_safeColours ? C_SAFE_GOOD : C_MOSS0)
#define C_EMBER (g_safeColours ? C_SAFE_BAD : C_EMBER0)
static v4 A(v4 c, float a) { c.w = a; return c; }

static void rect(float x, float y, float w, float h, v4 c) {
    float u = (R.atlasW - 2) / (float)R.atlasW, v = (R.atlasH - 2) / (float)R.atlasH;
    HudVert a{x, y, u, v, c.x, c.y, c.z, c.w}, b{x + w, y, u, v, c.x, c.y, c.z, c.w}, cc{x + w, y + h, u, v, c.x, c.y, c.z, c.w}, d{x, y + h, u, v, c.x, c.y, c.z, c.w};
    DL.hud.insert(DL.hud.end(), {a, b, cc, a, cc, d});
}
static void frame(float x, float y, float w, float h, v4 c, float t) {
    rect(x, y, w, t, c); rect(x, y + h - t, w, t, c); rect(x, y + t, t, h - 2 * t, c); rect(x + w - t, y + t, t, h - 2 * t, c);
}
static void panel(float x, float y, float w, float h) {
    rect(x, y, w, h, C_PANEL);
    frame(x, y, w, h, A(C_BRASS, 0.7f), 1.5f);
}
// Every drawing call below looks its text up in the string table (lang.h), so a literal English string passed to
// text(), button(), wrapText(), hudText()... shows translated without a TR() at the call (tools/strings.py lists
// those literals too). Text joined from pieces needs TRF() at the call.
static float textW(const char* s, float size) { return utf8Len(TR(s)) * R.fontAdvance * size / R.fontCellH; }
static void text1(float x, float y, float size, const char* s, v4 c) {
    float sc = size / R.fontCellH, adv = R.fontAdvance * sc, gw = R.fontCellW * sc;
    for (const char* p = s; *p;) {
        uint32_t ch = utf8Next(p);
        int idx = glyphIndex(ch);
        float u0 = (idx % R.fontCols) * R.fontCellW / (float)R.atlasW, v0 = (idx / R.fontCols) * R.fontCellH / (float)R.atlasH;
        float u1 = u0 + R.fontCellW / (float)R.atlasW, v1 = v0 + R.fontCellH / (float)R.atlasH;
        if (ch != ' ') {
            HudVert a{x, y, u0, v0, c.x, c.y, c.z, c.w}, b{x + gw, y, u1, v0, c.x, c.y, c.z, c.w}, cc{x + gw, y + size, u1, v1, c.x, c.y, c.z, c.w}, d{x, y + size, u0, v1, c.x, c.y, c.z, c.w};
            DL.hud.insert(DL.hud.end(), {a, b, cc, a, cc, d});
        }
        x += adv;
    }
}
static void text(float x, float y, float size, const std::string& s0, v4 c) {
    const char* s = TR(s0.c_str());
    text1(x + 1.5f, y + 1.5f, size, s, {0, 0, 0, c.w * 0.6f});
    text1(x, y, size, s, c);
}
static void textC(float cx, float y, float size, const std::string& s, v4 c) { text(cx - textW(s.c_str(), size) / 2, y, size, s, c); }
// Word-wrapped text (by characters, not bytes: UTF-8); returns the height used.
static float wrapText(float x, float y, float w, float size, const std::string& s0, v4 c, bool draw = true) {
    const std::string s = TR(s0);
    if (s.empty()) return 0;
    float y0 = y;
    std::string line, word;
    auto flushLine = [&]() { if (draw) text(x, y, size, line, c); y += size * 1.25f; line.clear(); };
    size_t end = s.size() - (s.back() == '\n' ? 1 : 0);  // (a closing line break adds no empty line)
    for (size_t i = 0; i <= end; i++) {
        char ch = i < end ? s[i] : '\n';
        if (ch == ' ' || ch == '\n') {
            std::string t = line.empty() ? word : line + " " + word;
            if (textW(t.c_str(), size) > w && !line.empty()) { flushLine(); line = word; }
            else line = t;
            while (textW(line.c_str(), size) > w && utf8Len(line.c_str()) > 1) {  // (a word longer than the line: cut it)
                const char* p = line.c_str();
                int keep = std::max(1, (int)(w / (R.fontAdvance * size / R.fontCellH)));
                for (int k = 0; k < keep && *p; k++) utf8Next(p);
                std::string rest = p;
                line.resize(p - line.c_str());
                flushLine();
                line = rest;
            }
            word.clear();
            if (ch == '\n') flushLine();
        } else word += ch;
    }
    return y - y0;
}
// ---------------- the HUD font (Fira Sans Condensed, proportional; '\x7f' is the degree sign) ----------------
static float hudW(const std::string& s0, float size) {
    const std::string& s = TR(s0);
    float w = 0;
    for (const char* p = s.c_str(); *p;) w += HUDFONT_ADV[glyphIndex(utf8Next(p))];
    return w * size / HUDFONT_SIZE;
}
static void hud1(float x, float y, float size, const std::string& s, v4 c) {
    float sc = size / HUDFONT_SIZE, gw = HUDFONT_CW * sc, gh = HUDFONT_CH * sc;
    y -= (HUDFONT_CH - HUDFONT_SIZE) * 0.5f * sc;  // (y is the top of the text's em box)
    for (const char* p = s.c_str(); *p;) {
        uint32_t ch = utf8Next(p);
        int i = glyphIndex(ch);
        if (ch != ' ') {
            float u0 = (i % HUDFONT_COLS) * HUDFONT_CW / (float)R.atlasW, v0 = (R.hudFontY + (i / HUDFONT_COLS) * HUDFONT_CH) / (float)R.atlasH;
            float u1 = u0 + HUDFONT_CW / (float)R.atlasW, v1 = v0 + HUDFONT_CH / (float)R.atlasH;
            float x0 = x - HUDFONT_PAD * sc;
            HudVert a{x0, y, u0, v0, c.x, c.y, c.z, c.w}, b{x0 + gw, y, u1, v0, c.x, c.y, c.z, c.w}, cc{x0 + gw, y + gh, u1, v1, c.x, c.y, c.z, c.w}, d{x0, y + gh, u0, v1, c.x, c.y, c.z, c.w};
            DL.hud.insert(DL.hud.end(), {a, b, cc, a, cc, d});
        }
        x += HUDFONT_ADV[i] * sc;
    }
}
static void hudText(float x, float y, float size, const std::string& s0, v4 c) {
    const std::string s = TR(s0);
    hud1(x + size * 0.07f, y + size * 0.07f, size, s, {0, 0, 0, c.w * 0.55f});
    hud1(x, y, size, s, c);
}
static void hudTextC(float cx, float y, float size, const std::string& s, v4 c) { hudText(cx - hudW(s, size) / 2, y, size, s, c); }
// Word-wrapped HUD text; returns the height used.
static float hudWrap(float x, float y, float w, float size, const std::string& s0, v4 c) {
    const std::string s = TR(s0);
    float y0 = y;
    std::string line, word;
    auto flushLine = [&]() { if (!line.empty()) { hudText(x, y, size, line, c); y += size * 1.3f; line.clear(); } };
    for (size_t i = 0; i <= s.size(); i++) {
        char ch = i < s.size() ? s[i] : ' ';
        if (ch == ' ' || ch == '\n') {
            std::string t = line.empty() ? word : line + " " + word;
            if (!word.empty() && hudW(t, size) > w && !line.empty()) { flushLine(); line = word; }
            else if (!word.empty()) line = t;
            word.clear();
            if (ch == '\n') flushLine();
        } else word += ch;
    }
    flushLine();
    return y - y0;
}

static bool over(float x, float y, float w, float h) { padNavRect(x, y, w, h); return g_mouseX >= x && g_mouseX < x + w && g_mouseY >= y && g_mouseY < y + h; }
static bool button(float x, float y, float w, float h, const std::string& label, bool enabled = true, const char* tip = nullptr) {
    bool o = over(x, y, w, h);
    rect(x, y, w, h, enabled ? (o ? v4{0.36f, 0.27f, 0.17f, 0.97f} : v4{0.25f, 0.19f, 0.13f, 0.97f}) : v4{0.15f, 0.12f, 0.10f, 0.9f});
    frame(x, y, w, h, A(C_BRASS, enabled ? 0.8f : 0.3f), 1.2f);
    float ts = std::min(h * 0.55f, 17 * U);
    textC(x + w / 2, y + (h - ts) / 2, ts, label, enabled ? C_PARCH : C_DIM);
    static std::string tipText;
    if (o && tip) tipText = tip;
    if (enabled && o && g_click) uiSnd(SND_UI_CLICK, 0.35f);
    return enabled && o && g_click;
}

// A horizontal slider: drag (or click) anywhere on it. Returns true while the value changes.
static bool slider(float x, float y, float w, float h, const char* label, float& v, float lo, float hi, const char* fmt) {
    static float* active = nullptr;
    if (!g_mouseHeld) active = nullptr;
    if (g_click && over(x, y, w, h)) active = &v;
    float old = v;
    if (active == &v) v = clampf(lo + (g_mouseX - x) / w * (hi - lo), lo, hi);
    rect(x, y, w, h, {0.25f, 0.19f, 0.13f, 0.97f});
    float f = (v - lo) / (hi - lo);
    rect(x, y, w * f, h, {0.45f, 0.33f, 0.18f, 0.97f});
    frame(x, y, w, h, A(C_BRASS, 0.8f), 1.2f);
    char b[64];
    snprintf(b, sizeof b, fmt, v);
    std::string s = std::string(TR(label)) + ": " + b;
    float ts = std::min(h * 0.55f, 16 * U);
    textC(x + w / 2, y + (h - ts) / 2, ts, s, C_PARCH);
    return v != old;
}

// The same primitives for the title screen, world list, settings and pause menu (menu.cpp).
float uiScale() { return U; }
void uiRect(float x, float y, float w, float h, v4 c) { rect(x, y, w, h, c); }
void uiFrame(float x, float y, float w, float h, v4 c, float t) { frame(x, y, w, h, c, t); }
void uiPanel(float x, float y, float w, float h) { panel(x, y, w, h); }
void uiText(float x, float y, float size, const std::string& s, v4 c) { text(x, y, size, s, c); }
void uiTextC(float cx, float y, float size, const std::string& s, v4 c) { textC(cx, y, size, s, c); }
float uiTextW(const std::string& s, float size) { return textW(s.c_str(), size); }
void uiHudText(float x, float y, float size, const std::string& s, v4 c) { hudText(x, y, size, s, c); }
float uiHudW(const std::string& s, float size) { return hudW(s, size); }
float uiWrap(float x, float y, float w, float size, const std::string& s, v4 c) { return wrapText(x, y, w, size, s, c); }
bool uiOver(float x, float y, float w, float h) { return over(x, y, w, h); }
bool uiButton(float x, float y, float w, float h, const std::string& label, bool enabled) { return button(x, y, w, h, label, enabled); }
bool uiSlider(float x, float y, float w, float h, const char* label, float& v, float lo, float hi, const char* fmt) { return slider(x, y, w, h, label, v, lo, hi, fmt); }

// ---------------- item icons ----------------
static int iconOf(int item) {
    switch (item) {
    case IT_STICK: return ICON_STICK; case IT_FLINT: return ICON_FLINT; case IT_FIBER: return ICON_FIBER;
    case IT_CORDAGE: return ICON_CORDAGE; case IT_CLAY: return ICON_CLAY; case IT_REED: return ICON_REED;
    case IT_PAPER: return ICON_PAPER; case IT_POT_WET: return ICON_POT_WET; case IT_POT_LEATHER: return ICON_POT_LEATHER;
    case IT_POT_DRY: return ICON_POT_DRY; case IT_POT: return ICON_POT; case IT_POT_WATER: return ICON_POT_WATER;
    case IT_SHARDS: return ICON_SHARDS; case IT_FORMER: return ICON_FORMER; case IT_KNIFE: return ICON_KNIFE;
    case IT_AXE: return ICON_AXE; case IT_HAMMER: return ICON_HAMMER; case IT_DIGGER: return ICON_DIGGER;
    case IT_COPPER_KNIFE: return ICON_COPPER_KNIFE; case IT_COPPER_AXE: return ICON_COPPER_AXE; case IT_COPPER_PICK: return ICON_COPPER_PICK; case IT_COPPER_SHOVEL: return ICON_COPPER_SHOVEL;
    case IT_BRONZE_KNIFE: return ICON_BRONZE_KNIFE; case IT_BRONZE_AXE: return ICON_BRONZE_AXE; case IT_BRONZE_PICK: return ICON_BRONZE_PICK; case IT_BRONZE_SHOVEL: return ICON_BRONZE_SHOVEL;
    case IT_IRON_KNIFE: return ICON_IRON_KNIFE; case IT_IRON_AXE: return ICON_IRON_AXE; case IT_IRON_PICK: return ICON_IRON_PICK; case IT_IRON_SHOVEL: return ICON_IRON_SHOVEL;
    case IT_STUDY: return ICON_STUDY; case IT_POTBENCH: return ICON_POTBENCH; case IT_RACK: return ICON_RACK;
    case IT_KILN: return ICON_KILN; case IT_PINBOARD: return ICON_PINBOARD;
    case IT_RAW_MEAT: return ICON_RAW_MEAT; case IT_HIDE: return ICON_HIDE; case IT_FEATHER: return ICON_FEATHER;
    case IT_BONE: return ICON_BONE; case IT_CHITIN: return ICON_CHITIN; case IT_RAW_FISH: return ICON_RAW_FISH;
    case IT_SILK: return ICON_SILK; case IT_BEESWAX: return ICON_BEESWAX; case IT_HONEYCOMB: return ICON_HONEYCOMB;
    case IT_VENOM: return ICON_VENOM; case IT_GLOW_SAC: return ICON_GLOW_SAC;
    case IT_LARGE_BONE: return ICON_LARGE_BONE; case IT_SCALES: return ICON_SCALES; case IT_GUTS: return ICON_GUTS;
    case IT_FAT: return ICON_FAT; case IT_SINEW: return ICON_SINEW;
    case IT_HORN: return ICON_HORN; case IT_ANTLER: return ICON_ANTLER; case IT_WOOL: return ICON_WOOL; case IT_WHALE_OIL: return ICON_WHALE_OIL;
    case IT_MANDIBLE: return ICON_MANDIBLE; case IT_STINGER: return ICON_STINGER; case IT_WING: return ICON_WING; case IT_FORMIC_ACID: return ICON_FORMIC_ACID;
    case IT_FUR_PELT: return ICON_FUR_PELT; case IT_BLUBBER: return ICON_BLUBBER; case IT_TURTLE_SHELL: return ICON_TURTLE_SHELL; case IT_FISH_OIL: return ICON_FISH_OIL;
    case IT_BERRIES: return ICON_BERRIES; case IT_COMPASS: return ICON_COMPASS; case IT_MAP: return ICON_MAP;
    case IT_GRUB: return ICON_GRUB; case IT_RED_DYE: return ICON_RED_DYE; case IT_SHELLAC: return ICON_SHELLAC;
    case IT_WHITE_MEAT: return ICON_WHITE_MEAT; case IT_DARK_MEAT: return ICON_DARK_MEAT; case IT_ORGAN_MEAT: return ICON_ORGAN_MEAT;
    case IT_COOKED_MEAT: return ICON_COOKED_MEAT; case IT_COOKED_FOWL: return ICON_COOKED_FOWL; case IT_COOKED_ORGAN: return ICON_COOKED_ORGAN;
    case IT_COOKED_FISH: return ICON_COOKED_FISH; case IT_ROAST_GRUBS: return ICON_ROAST_GRUBS; case IT_ROAST_ROOTS: return ICON_ROAST_ROOTS;
    case IT_COOKED_BEANS: return ICON_COOKED_BEANS; case IT_PARCHED_GRAIN: return ICON_PARCHED_GRAIN; case IT_COOKED_MUSHROOMS: return ICON_COOKED_MUSHROOMS;
    case IT_STEW: return ICON_STEW; case IT_POT_BOILED: return ICON_POT_BOILED;
    case IT_SKIN_EMPTY: return ICON_SKIN_EMPTY; case IT_SKIN_1: return ICON_SKIN_1; case IT_SKIN_2: return ICON_SKIN_2;
    case IT_SKIN_3: return ICON_SKIN_3; case IT_SKIN_FULL: return ICON_SKIN_FULL;
    case blockItem(B_CAMPFIRE): return ICON_CAMPFIRE;
    case blockItem(B_BEDROLL): return ICON_BEDROLL; case blockItem(B_BED): return ICON_BED;
    case blockItem(B_SMELTER): return ICON_SMELTER; case blockItem(B_ANVIL): return ICON_ANVIL; case IT_CHARCOAL: return ICON_CHARCOAL;
    case IT_COPPER_INGOT: return ICON_COPPER_INGOT; case IT_TIN_INGOT: return ICON_TIN_INGOT; case IT_BRONZE_INGOT: return ICON_BRONZE_INGOT;
    case IT_IRON_BLOOM: return ICON_IRON_BLOOM; case IT_IRON_INGOT: return ICON_IRON_INGOT; case IT_LEAD_INGOT: return ICON_LEAD_INGOT;
    case IT_SILVER_INGOT: return ICON_SILVER_INGOT; case IT_GOLD_INGOT: return ICON_GOLD_INGOT;
    case blockItem(B_BEACON): return ICON_BEACON;
    case IT_WATCH: return ICON_WATCH; case IT_THERMOMETER: return ICON_THERMOMETER;
    case IT_ARROW: return ICON_ARROW; case IT_BOW: return ICON_BOW; case IT_FLINT_SPEAR: return ICON_FLINT_SPEAR;
    case IT_COPPER_SPEAR: return ICON_COPPER_SPEAR; case IT_BRONZE_SPEAR: return ICON_BRONZE_SPEAR;
    case IT_BRONZE_SWORD: return ICON_BRONZE_SWORD; case IT_IRON_SWORD: return ICON_IRON_SWORD;
    }
    if (isArmorItem(item)) return ICON_ARMOR_0 + (item - IT_ARMOR0);
    if (isDocItem(item)) {
        pot::Doc* d = docOfItem(item);
        int k = d ? d->kind : pot::PAGE;
        return k == pot::NOTEBOOK ? ICON_NOTEBOOK : k == pot::BOOK ? ICON_BOOK : ICON_PAGE;
    }
    return -1;
}
// shape: 0 the whole tile; for built pieces' icons 1 the lower half (slab), 2 a step (stairs), 3 a post and rails
// (wall or fence), 4 a gate, 5 a narrow upright (door, torch, ladder)
static bool iconMask(int shape, int i, int j) {
    switch (shape) {
    case 1: return j >= 8;
    case 2: return j >= 8 || i < 8;
    case 3: return (i >= 5 && i < 11) || (j >= 4 && j < 7) || (j >= 10 && j < 13);
    case 4: return i < 3 || i >= 13 || (j >= 4 && j < 7) || (j >= 10 && j < 13);
    case 5: return i >= 4 && i < 12;
    default: return true;
    }
}
static void tilePixels(int tile, float x, float y, float s, float shade, float alpha = 1, int shape = 0) {
    int tx = (tile % 16) * 16, ty = (tile / 16) * 16;
    float p = s / 16;
    for (int j = 0; j < 16; j++)
        for (int i = 0; i < 16; i++) {
            const uint8_t* c = &ATLAS_RGBA[((ty + j) * 256 + tx + i) * 4];
            if (c[3] < 128 || !iconMask(shape, i, j)) continue;
            rect(x + i * p, y + j * p, p + 0.3f, p + 0.3f, {c[0] * 2 / 255.0f * shade, c[1] * 2 / 255.0f * shade, c[2] * 2 / 255.0f * shade, alpha});
        }
}
// A content item's icon (content.h): its generic shape tinted, or a placed block's tile.
static void contentIcon(int item, float x, float y, float s) {
    static std::unordered_map<int, std::vector<uint8_t>> cache;
    const CItem* c = contentItem(item);
    if (c && c->icon == IC_BLOCK) {
        const CBlock* b = contentBlockDef(c->block);
        if (b && b->side < 0x10000 && (b->form == CF_CUBE || b->form == CF_SLAB)) {
            float in = s * 0.1f;
            tilePixels((int)b->side, x + in, y + in, s - 2 * in, 1, 1, b->form == CF_SLAB ? 1 : 0);
            frame(x + in, y + in, s - 2 * in, s - 2 * in, {0, 0, 0, 0.35f}, 1);
            return;
        }
    }
    auto it = cache.find(item);
    if (it == cache.end()) { std::vector<uint8_t> v(16 * 16 * 4); contentIconPixels(item, v.data()); it = cache.emplace(item, std::move(v)).first; }
    const uint8_t* px = it->second.data();
    float p = s / 16;
    for (int j = 0; j < 16; j++)
        for (int i = 0; i < 16; i++) {
            const uint8_t* q = px + (j * 16 + i) * 4;
            if (q[3] < 128) continue;
            rect(x + i * p, y + j * p, p + 0.3f, p + 0.3f, {q[0] / 255.0f, q[1] / 255.0f, q[2] / 255.0f, 1});
        }
}
static void drawIcon(int item, float x, float y, float s) {
    if (isContentItem(item)) { contentIcon(item, x, y, s); return; }
    int ic = iconOf(item);
    if (ic >= 0) { tilePixels(iconTile(ic), x, y, s, 1); return; }
    if (isUniqueItem(item)) { tilePixels(UNIQUE_ICON_BASE + (item - ID_UNIQUE), x, y, s, 1); return; }
    if (isBuildItem(item)) {  // built blocks: the material's tile, cut to the piece's outline
        int k = buildItemKind(item);
        int shape = k == SK_SLAB ? 1 : k == SK_STAIRS ? 2 : k == SK_POST ? 3 : k == SK_GATE ? 4 : (item == IT_DOOR || item == IT_TORCH || item == IT_LADDER) ? 5 : 0;
        float in = s * 0.1f;
        tilePixels(buildItemTile(item), x + in, y + in, s - 2 * in, 1, 1, shape);
        bool sprite = item == IT_FLOUR || item == IT_BREAD || item == IT_PANE || item == IT_GLASS || isHoe(item) || (item >= IT_SHEARS && item <= IT_SWARM) || (item >= IT_LEAD && item <= IT_BANANA && item != IT_COMPOST_BIN);  // (no block outline)
        if (!shape && !sprite) frame(x + in, y + in, s - 2 * in, s - 2 * in, {0, 0, 0, 0.35f}, 1);
        return;
    }
    if (int b = itemBlockId(item)) {
        const BlockDef& d = BLOCKS[b];
        float in = s * 0.1f;
        tilePixels(d.side, x + in, y + in, s - 2 * in, 1);
        frame(x + in, y + in, s - 2 * in, s - 2 * in, {0, 0, 0, 0.35f}, 1);
    }
}
static void slotBox(float x, float y, float s, const Slot& sl, bool hi = false) {
    rect(x, y, s, s, hi ? C_SLOT_HI : C_SLOT);
    rect(x, y, s, 2, {0.04f, 0.03f, 0.02f, 0.55f});
    rect(x, y + 2, 2, s - 2, {0.04f, 0.03f, 0.02f, 0.55f});
    if (sl.item < 0) return;
    drawIcon(sl.item, x + s * 0.12f, y + s * 0.12f, s * 0.76f);
    if (sl.wear > 0 && toolLife(sl.item) > 0) {  // what's left of a tool's life
        float f = 1.0f - (float)sl.wear / std::max(1, toolLife(sl.item));
        rect(x + s * 0.12f, y + s - s * 0.14f, s * 0.76f, s * 0.07f, {0.05f, 0.04f, 0.03f, 0.9f});
        rect(x + s * 0.12f, y + s - s * 0.14f, s * 0.76f * f, s * 0.07f, f > 0.5f ? C_MOSS : f > 0.2f ? C_BRASS : C_EMBER);
    }
    if (sl.count > 1) {
        std::string n = std::to_string(sl.count);
        float ts = s * 0.34f;
        text(x + s - textW(n.c_str(), ts) - 3, y + s - ts - 1, ts, n, C_PARCH);
    }
}
static std::string g_tip;
// A clickable slot bound to real storage; returns true if clicked.
static bool slotUI(float x, float y, float s, Slot& sl, bool canPut = true) {
    bool o = over(x, y, s, s);
    slotBox(x, y, s, sl, o);
    if (o && sl.item >= 0) {
        g_tip = itemLabel(sl.item);
        if (const CItem* c = contentItem(sl.item)) if (c->desc && c->desc[0]) g_tip += std::string(": ") + c->desc;
        if (toolLife(sl.item) > 0) g_tip += TRF("  (%d of %d uses left)", toolLife(sl.item) - sl.wear, toolLife(sl.item));
    }
    if (o && (g_click || g_rclick)) {
        if (!canPut && PK.cursor.item >= 0) {
            if (sl.item >= 0 && sl.item == PK.cursor.item) {}  // can't stack into an output
            else return true;
        }
        slotClick(sl, PK.cursor, g_rclick);
        uiSnd(SND_UI_TICK, 0.4f, 0.9f + 0.2f * sndRand());
        return true;
    }
    return false;
}

// ---------------- the pack ----------------
static void packGrid(float x, float y, float s) {
    float gap = s * 0.1f;
    for (int i = 0; i < PACK; i++) {
        int row = i < HOTBAR ? 3 : (i - HOTBAR) / 9, col = i < HOTBAR ? i : (i - HOTBAR) % 9;
        float sx = x + col * (s + gap), sy = y + row * (s + gap) + (i < HOTBAR ? gap * 2 : 0);
        bool o = over(sx, sy, s, s);
        if (o && g_shift && g_click && PK.s[i].item >= 0) {
            if (g_screen == SCR_STATION) stationShiftClick(PK.s[i]);
            else PK.quickMove(i);
            g_click = false;
        }
        slotUI(sx, sy, s, PK.s[i]);
        if (i == PL.sel) frame(sx, sy, s, s, C_BRASS, 2);
    }
}

// One content recipe row (content.h), the same as recipeRow; shift-click makes up to 16.
static void contentRecipeRow(float x, float ry, float w, float row, int i) {
    const CRecipeR& r = contentRecipes()[i];
    const char* why = contentCraftBlocked(PK, i);
    bool o = over(x + 6 * U, ry, w - 12 * U, row - 4 * U);
    rect(x + 6 * U, ry, w - 12 * U, row - 4 * U, o ? v4{0.25f, 0.19f, 0.13f, 0.9f} : v4{0.16f, 0.12f, 0.09f, 0.9f});
    drawIcon(r.out, x + 10 * U, ry + 4 * U, 34 * U);
    std::string nm = TR(r.src->name);
    if (r.outN > 1) nm += " x" + std::to_string(r.outN);
    text(x + 52 * U, ry + 4 * U, 16 * U, nm, why ? C_DIM : C_PARCH);
    text(x + 52 * U, ry + 23 * U, 13 * U, contentInputsText(i), why && strcmp(why, "Missing materials") == 0 ? C_EMBER : C_DIM);
    const CItem* ci = contentItem(r.out);
    std::string hint = r.src->hint && r.src->hint[0] ? r.src->hint : ci && ci->desc ? ci->desc : "";
    if (o) g_tip = why ? TR(hint) + "  [" + TR(why) + "]" : hint;
    if (o && g_click && !why) {
        int n = g_shift ? 16 : 1;
        std::string msg;
        bool ok = false;
        for (int k = 0; k < n && contentCraft(PK, i, msg); k++) ok = true;
        if (ok) say(msg, true); else say(msg, false);
        uiSnd(ok ? SND_CRAFT : SND_DENY, 0.6f);
    }
}
// ---------------- station panels ----------------
static void rackPanel(float x, float y, float w, float s) {
    auto& r = g_pot.racks[g_openKey];
    text(x + 12 * U, y + 10 * U, 19 * U, "Drying rack", C_BRASS);
    for (int i = 0; i < pot::RACK_SLOTS; i++) {
        float sx = x + 16 * U, sy = y + 44 * U + i * (s + 16 * U);
        if (slotUI(sx, sy, s, r.s[i])) {
            if (r.s[i].item >= 0 && !pot::isGreenware(r.s[i].item)) { std::swap(r.s[i], PK.cursor); }
            pot::rackNormalize(r);
        }
        if (r.s[i].item >= 0) {
            float f = pot::rackFrac(r, i);
            rect(sx + s + 10 * U, sy + s * 0.55f, w - s - 50 * U, 8 * U, {0.1f, 0.08f, 0.06f, 1});
            rect(sx + s + 10 * U, sy + s * 0.55f, (w - s - 50 * U) * f, 8 * U, f >= 1 ? C_MOSS : C_BRASS);
            text(sx + s + 10 * U, sy + 4 * U, 15 * U, pot::dryName(pot::dryOf(r.s[i].item)), C_PARCH);
        }
    }
    int x0, y0, z0;
    unpackKey(g_openKey, x0, y0, z0);
    wrapText(x + 16 * U, y + 44 * U + 3 * (s + 16 * U), w - 32 * U, 14 * U,
             g_rain > 0.3f ? "It's raining: an open rack stops drying until it eases (a roof over it keeps it going)." :
                             "Wet pots turn leather-hard, then dry. Only dry pots survive a firing.", C_DIM);
}

static void kilnPanel(float x, float y, float w, float s) {
    auto& k = g_pot.kilns[g_openKey];
    text(x + 12 * U, y + 10 * U, 19 * U, "Rough kiln", C_BRASS);
    bool idle = k.phase == pot::IDLE;
    for (int i = 0; i < pot::KILN_SLOTS; i++) {
        float sx = x + 16 * U + i * (s + 10 * U), sy = y + 44 * U;
        Slot& sl = k.ware[i];
        bool o = over(sx, sy, s, s);
        slotBox(sx, sy, s, sl, o);
        if (o && sl.item >= 0) g_tip = itemLabel(sl.item) + (k.outcome[i] ? std::string(": ") + pot::outcomeShort(k.outcome[i]) : "");
        if (o && g_click && k.phase != pot::FIRING) {
            if (sl.item >= 0 && PK.cursor.item < 0) { pot::kilnTakeSlot(k, i, PK); }
            else if (PK.cursor.item >= 0 && idle && pot::isGreenware(PK.cursor.item) && sl.item < 0) {
                sl = Slot{PK.cursor.item, 1};
                k.loadedDry[i] = (uint8_t)pot::dryOf(PK.cursor.item);
                if (--PK.cursor.count <= 0) PK.cursor = Slot{};
            } else if (PK.cursor.item >= 0 && idle && pot::isGlassSand(PK.cursor.item) && (sl.item < 0 || sl.item == PK.cursor.item)) {
                int have = sl.item < 0 ? 0 : sl.count, n = std::min((int)PK.cursor.count, pot::GLASS_SAND - have);
                if (n > 0) {
                    sl = Slot{PK.cursor.item, (int16_t)(have + n)};
                    PK.cursor.count = (int16_t)(PK.cursor.count - n);
                    if (PK.cursor.count <= 0) PK.cursor = Slot{};
                }
            }
        }
        if (k.phase == pot::DONE && k.outcome[i]) text(sx, sy + s + 2 * U, 12 * U, pot::outcomeShort(k.outcome[i]), (k.outcome[i] == pot::O_INTACT || k.outcome[i] == pot::O_GLASS) ? C_MOSS : C_EMBER);
    }
    float fy = y + 44 * U + s + 26 * U;
    text(x + 16 * U, fy + s * 0.3f, 15 * U, "Fuel", C_PARCH);
    float fx = x + 70 * U;
    bool fo = over(fx, fy, s, s);
    slotBox(fx, fy, s, k.fuel, fo);
    if (fo && g_click && idle) {
        if (PK.cursor.item >= 0 && pot::isKilnFuel(PK.cursor.item)) slotClick(k.fuel, PK.cursor, false);
        else if (PK.cursor.item < 0) slotClick(k.fuel, PK.cursor, false);
    }
    float by = fy + s + 14 * U, bw = (w - 44 * U) / 2;
    if (idle) {
        if (button(x + 16 * U, by, bw, 32 * U, "Steady fire", true)) k.mode = pot::STEADY;
        if (button(x + 28 * U + bw, by, bw, 32 * U, "Hard fire", true)) k.mode = pot::HARD;
        frame(k.mode == pot::STEADY ? x + 16 * U : x + 28 * U + bw, by, bw, 32 * U, C_PARCH, 2.5f);
        const char* why = pot::kilnCantStart(k);
        if (button(x + 16 * U, by + 42 * U, w - 32 * U, 34 * U, why ? why : "Light the kiln", !why)) {
            if (pot::kilnStart(k)) say(k.mode == pot::HARD ? "You build the fire up hard and fast." : "You bring the fire up slowly and hold it.");
        }
        wrapText(x + 16 * U, by + 86 * U, w - 32 * U, 13 * U,
                 "Steady takes longer. Hard is quick. Each firing burns one log. A rough kiln is rough: what you learn here goes in your notebook. Sand (up to 8 a slot) melts into glass in a hard fire.", C_DIM);
    } else if (k.phase == pot::FIRING) {
        float f = k.t / std::max(1.0f, k.tMax);
        text(x + 16 * U, by, 16 * U, k.mode == pot::HARD ? "Firing hard..." : "Firing steadily...", C_BRASS);
        rect(x + 16 * U, by + 26 * U, w - 32 * U, 10 * U, {0.1f, 0.08f, 0.06f, 1});
        rect(x + 16 * U, by + 26 * U, (w - 32 * U) * f, 10 * U, C_EMBER);
        int left = (int)std::ceil(k.tMax - k.t);
        text(x + 16 * U, by + 44 * U, 14 * U, TRF("%d s left (it keeps going while you're away)", (int)left), C_DIM);
    } else {
        text(x + 16 * U, by, 16 * U, "Cooled. Take the ware out.", C_BRASS);
        if (button(x + 16 * U, by + 30 * U, w - 32 * U, 34 * U, "Take everything", true)) pot::kilnTakeAll(k, PK);
        float ty = by + 74 * U;
        for (int i = 0; i < pot::KILN_SLOTS; i++)
            if (k.outcome[i]) ty += wrapText(x + 16 * U, ty, w - 32 * U, 13 * U, pot::outcomeText(k.outcome[i]), k.outcome[i] == pot::O_INTACT ? C_MOSS : C_PARCH) + 4 * U;
    }
}

static void firePanel(float x, float y, float w, float s) {
    Fire& f = g_fires[g_openKey];
    int x0, y0, z0;
    unpackKey(g_openKey, x0, y0, z0);
    bool lit = W.get(x0, y0, z0) == B_CAMPFIRE_LIT;
    text(x + 12 * U, y + 10 * U, 19 * U, lit ? "Campfire (burning)" : "Campfire (cold)", lit ? C_EMBER : C_BRASS);
    // three cooking lanes: raw in, cooked out
    for (int i = 0; i < FIRE_LANES; i++) {
        float sy = y + 44 * U + i * (s + 12 * U), ix = x + 16 * U, ox = x + w - 16 * U - s;
        bool io = over(ix, sy, s, s), oo = over(ox, sy, s, s);
        slotBox(ix, sy, s, f.lane[i], io);
        slotBox(ox, sy, s, f.out[i], oo);
        if (io && g_click) {
            if (PK.cursor.item < 0 || cookedOf(PK.cursor.item) >= 0) slotClick(f.lane[i], PK.cursor, false);
            else say("That won't cook.", false);
        }
        if (oo && g_click && f.out[i].item >= 0) {
            if (PK.cursor.item < 0) std::swap(PK.cursor, f.out[i]);
            else if (PK.cursor.item == f.out[i].item) { PK.cursor.count = (int16_t)(PK.cursor.count + f.out[i].count); f.out[i] = Slot{}; }
        }
        float bx = ix + s + 10 * U, bw = ox - bx - 10 * U;
        rect(bx, sy + s * 0.45f, bw, 8 * U, {0.1f, 0.08f, 0.06f, 1});
        rect(bx, sy + s * 0.45f, bw * f.prog[i], 8 * U, C_EMBER);
        if (io && f.lane[i].item >= 0) g_tip = itemLabel(f.lane[i].item) + " -> " + itemLabel(cookedOf(f.lane[i].item));
    }
    float fy = y + 44 * U + FIRE_LANES * (s + 12 * U) + 8 * U;
    text(x + 16 * U, fy + s * 0.3f, 15 * U, "Fuel", C_PARCH);
    float fx = x + 70 * U;
    bool fo = over(fx, fy, s, s);
    slotBox(fx, fy, s, f.fuel, fo);
    if (fo && g_click) {
        if (PK.cursor.item < 0 || fireFuel(PK.cursor.item) > 0) slotClick(f.fuel, PK.cursor, false);
        else say("That won't burn well.", false);
    }
    float bx = fx + s + 12 * U, bw = w - (bx - x) - 16 * U;
    rect(bx, fy + s * 0.45f, bw, 8 * U, {0.1f, 0.08f, 0.06f, 1});
    rect(bx, fy + s * 0.45f, bw * clampf(f.burn / 240.0f, 0, 1), 8 * U, C_BRASS);
    float by = fy + s + 14 * U;
    if (!lit) {
        bool flint = PK.count(IT_FLINT) > 0;
        if (button(x + 16 * U, by, w - 32 * U, 34 * U, flint ? "Strike flint to light it" : "Needs flint to light", flint)) fireLight(g_openKey);
    } else text(x + 16 * U, by + 8 * U, 15 * U, TRF("%d s on this fuel", (int)f.burn), C_DIM);
    const char* why = stewBlocked(g_openKey);
    if (button(x + 16 * U, by + 44 * U, w - 32 * U, 34 * U, why ? why : "Make stew (pot of water + meat + veg)", !why)) makeStew(g_openKey);
    wrapText(x + 16 * U, by + 90 * U, w - 32 * U, 13 * U,
             "Raw food goes on the left; it comes off cooked on the right. A pot of water boils clean here. "
             "Sticks burn 40 s, logs 4 min. Heavy rain puts an open fire out; inside a closed room the smoke chokes you, so leave a gap to the sky.", C_DIM);
}

static void smelterPanel(float x, float y, float w, float s) {
    Smelter& m = g_smelters[g_openKey];
    int x0, y0, z0;
    unpackKey(g_openKey, x0, y0, z0);
    bool lit = W.get(x0, y0, z0) == B_SMELTER_LIT;
    text(x + 12 * U, y + 10 * U, 19 * U, lit ? (m.hot ? "Smelter (hot)" : "Smelter (wood fire)") : "Smelter (cold)", lit ? C_EMBER : C_BRASS);
    auto cell = [&](float sx, float sy, Slot& sl, int kind) {  // kind 0 input, 1 fuel, 2 output
        bool o = over(sx, sy, s, s);
        slotBox(sx, sy, s, sl, o);
        if (!o || !g_click) return;
        if (kind == 2) {
            if (sl.item < 0) return;
            if (PK.cursor.item < 0) std::swap(PK.cursor, sl);
            else if (PK.cursor.item == sl.item && PK.cursor.count + sl.count <= stackMax(sl.item)) { PK.cursor.count = (int16_t)(PK.cursor.count + sl.count); sl = Slot{}; }
            return;
        }
        bool hot;
        bool okIn = PK.cursor.item < 0 || (kind == 0 ? (smeltsTo(PK.cursor.item, nullptr) >= 0 || PK.cursor.item == IT_COPPER_INGOT || PK.cursor.item == IT_TIN_INGOT) : smeltFuel(PK.cursor.item, &hot) > 0);
        if (okIn) slotClick(sl, PK.cursor, false);
        else say(kind == 0 ? "That won't smelt." : "That won't burn well.", false);
    };
    float iy = y + 50 * U;
    text(x + 16 * U, iy - 4 * U, 13 * U, "Ore or logs", C_DIM);
    cell(x + 16 * U, iy + 12 * U, m.in[0], 0);
    cell(x + 26 * U + s, iy + 12 * U, m.in[1], 0);
    float ox = x + w - 16 * U - s;
    text(ox, iy - 4 * U, 13 * U, "Out", C_DIM);
    cell(ox, iy + 12 * U, m.out, 2);
    float bx = x + 36 * U + 2 * s, bw = ox - bx - 10 * U;
    rect(bx, iy + 12 * U + s * 0.45f, bw, 8 * U, {0.1f, 0.08f, 0.06f, 1});
    rect(bx, iy + 12 * U + s * 0.45f, bw * m.prog, 8 * U, C_EMBER);
    float fy = iy + s + 34 * U;
    text(x + 16 * U, fy + s * 0.3f, 15 * U, "Fuel", C_PARCH);
    cell(x + 70 * U, fy, m.fuel, 1);
    float gx = x + 82 * U + s, gw = w - (gx - x) - 16 * U;
    rect(gx, fy + s * 0.45f, gw, 8 * U, {0.1f, 0.08f, 0.06f, 1});
    rect(gx, fy + s * 0.45f, gw * clampf(m.burn / 90.0f, 0, 1), 8 * U, m.hot ? C_EMBER : C_BRASS);
    float by = fy + s + 14 * U;
    if (!lit) {
        bool flint = PK.count(IT_FLINT) > 0;
        if (button(x + 16 * U, by, w - 32 * U, 34 * U, flint ? "Strike flint to light it" : "Needs flint to light", flint)) smelterLight(g_openKey);
    } else {
        const char* st = smelterStatus(g_openKey);
        text(x + 16 * U, by + 8 * U, 15 * U, st ? st : "Smelting...", st ? C_EMBER : C_MOSS);
    }
    wrapText(x + 16 * U, by + 46 * U, w - 32 * U, 13 * U,
             "Charcoal or coal burns hot enough to smelt: copper, tin, lead, silver and gold ore become ingots, and iron ore an iron bloom "
             "(hammer it into iron at the anvil). Put 3 copper ingots and 1 tin ingot in the two slots for 4 bronze. Wood burns too cool to smelt, "
             "but logs put in it char into charcoal. It keeps working while you're away.", C_DIM);
}

static int g_anvilScroll = 0;
static void anvilPanel(float x, float y, float w, float h) {
    text(x + 12 * U, y + 10 * U, 19 * U, "Stone anvil", C_BRASS);
    float row = 44 * U, top = y + 44 * U;
    int visible = std::max(1, (int)((h - 190 * U) / row));
    std::vector<int> cl;
    contentRecipesAt(AT_ANVIL, cl);  // (the tech tree's anvil work)
    int total = ANVIL_COUNT + (int)cl.size();
    g_anvilScroll = std::max(0, std::min(total - visible, g_anvilScroll - g_wheelMenu));
    for (int k = 0; k < visible && k + g_anvilScroll < total; k++) {
        int i = k + g_anvilScroll;
        if (i >= ANVIL_COUNT) { contentRecipeRow(x, top + k * row, w, row, cl[i - ANVIL_COUNT]); continue; }
        const AnvilRecipe& r = ANVIL[i];
        float ry = top + k * row;
        const char* why = anvilBlocked(i);
        bool o = over(x + 6 * U, ry, w - 12 * U, row - 4 * U);
        rect(x + 6 * U, ry, w - 12 * U, row - 4 * U, o ? v4{0.25f, 0.19f, 0.13f, 0.9f} : v4{0.16f, 0.12f, 0.09f, 0.9f});
        drawIcon(r.out, x + 10 * U, ry + 4 * U, 32 * U);
        text(x + 50 * U, ry + 3 * U, 16 * U, r.name, why ? C_DIM : C_PARCH);
        std::string in = std::to_string(r.metalN) + " " + TR(itemName(r.metal));
        if (r.sticks) in += r.sticks > 1 ? TRF(", %d sticks", r.sticks) : TRF(", %d stick", r.sticks);
        text(x + 50 * U, ry + 22 * U, 13 * U, in, C_DIM);
        if (o) g_tip = why ? std::string(why) : std::string("Hammer it out (wears your hammer once)");
        if (o && g_click && !why) anvilMake(i);
    }
    float ry = top + visible * row + 10 * U;
    const Slot& held = PK.s[PL.sel];
    const char* why = repairBlocked(held);
    std::string lbl = why ? std::string(why) : TRF("Mend the %s (1 %s)", TR(itemName(held.item)), TR(itemName(metalOfTool(held.item))));
    if (button(x + 16 * U, ry, w - 32 * U, 34 * U, lbl.c_str(), !why)) repairHeld();
    wrapText(x + 16 * U, ry + 44 * U, w - 32 * U, 13 * U,
             "Metal is shaped here with a hammer from your pack. Copper tools last 250 uses, bronze 450, iron 800; "
             "a worn metal tool in your hand is mended with one ingot of its metal.", C_DIM);
}

static void benchPanel(float x, float y, float w) {
    text(x + 12 * U, y + 10 * U, 19 * U, "Potter's bench", C_BRASS);
    int x0, y0, z0;
    unpackKey(g_openKey, x0, y0, z0);
    const char* src = methodSourceAt(blockCentre(x0, y0, z0));
    text(x + 16 * U, y + 44 * U, 15 * U, TRF("Clay in your pack: %d", PK.count(IT_CLAY)), C_PARCH);
    if (button(x + 16 * U, y + 74 * U, w - 32 * U, 36 * U, "Shape one pot (1 clay)", PK.count(IT_CLAY) >= 1 && PK.room(IT_POT_WET) >= 1)) stationShape(1);
    const char* why = pot::batchBlocked(PK, src != nullptr);
    std::string lb = TRF("Shape a batch of %d with the former", pot::T.batch);
    if (button(x + 16 * U, y + 120 * U, w - 32 * U, 36 * U, why ? why : lb, !why)) stationShape(pot::T.batch);
    wrapText(x + 16 * U, y + 170 * U, w - 32 * U, 14 * U,
             src ? TRF("Method known from %s.", TR(src)) :
                   "A batch needs a verified method: in the notebook you carry, or a written copy pinned or lying within reach of this bench.",
             src ? C_MOSS : C_DIM);
}

static int g_entrySel = 0;
static void studyPanel(float x, float y, float w, float h, float s) {
    auto& t = g_store[g_openKey];
    if (t.size() < pot::TABLE_SLOTS) t.resize(pot::TABLE_SLOTS);
    text(x + 12 * U, y + 10 * U, 19 * U, "Study table", C_BRASS);
    text(x + 16 * U, y + 40 * U, 13 * U, "Notebook", C_DIM);
    text(x + 26 * U + s, y + 40 * U, 13 * U, "Sample", C_DIM);
    slotUI(x + 16 * U, y + 58 * U, s, t[0]);
    slotUI(x + 26 * U + s, y + 58 * U, s, t[1]);
    if (button(x + 36 * U + 2 * s, y + 58 * U, w - 52 * U - 2 * s, s, "Study the sample", t[0].item >= 0 && t[1].item >= 0)) studyNow();
    pot::Doc* nb = t[0].item >= 0 ? docOfItem(t[0].item) : nullptr;
    float ly = y + 70 * U + s;
    if (!nb) {
        wrapText(x + 16 * U, ly, w - 32 * U, 14 * U, "Put your field notebook in the first slot and something to study in the second. Studying doesn't use up the sample.", C_DIM);
        return;
    }
    text(x + 16 * U, ly, 15 * U, pot::docName(*nb), C_PARCH);
    ly += 24 * U;
    int n = (int)nb->e.size();
    g_entrySel = std::max(0, std::min(n - 1, g_entrySel));
    float listH = h - (ly - y) - 100 * U;
    int rows = std::max(1, (int)(listH / (24 * U)));
    for (int i = 0; i < n && i < rows; i++) {
        float ry = ly + i * 24 * U;
        bool o = over(x + 16 * U, ry, w - 32 * U, 22 * U);
        rect(x + 16 * U, ry, w - 32 * U, 22 * U, i == g_entrySel ? v4{0.30f, 0.23f, 0.15f, 0.95f} : o ? v4{0.22f, 0.17f, 0.12f, 0.9f} : v4{0.15f, 0.11f, 0.08f, 0.9f});
        text(x + 22 * U, ry + 3 * U, 14 * U, nb->e[i].title, C_PARCH);
        if (o && g_click) g_entrySel = i;
    }
    float by = y + h - 90 * U;
    std::string cp = TRF("Copy to a page (%d paper)", pot::T.pagePaper);
    if (button(x + 16 * U, by, w - 32 * U, 34 * U, cp, n > 0 && PK.count(IT_PAPER) >= pot::T.pagePaper)) copyEntry(g_entrySel);
    std::string bb = TRF("Bind the notebook as a book (%d paper)", pot::T.bookPaper);
    if (button(x + 16 * U, by + 42 * U, w - 32 * U, 34 * U, bb, n > 0 && PK.count(IT_PAPER) >= pot::T.bookPaper)) bindBook();
}

static void pilePanel(float x, float y, float w, float s) {
    auto& st = g_store[g_openKey];
    text(x + 12 * U, y + 10 * U, 19 * U, "Your dropped belongings", C_BRASS);
    int per = std::max(1, (int)((w - 32 * U) / (s + 6 * U)));
    for (size_t i = 0; i < st.size(); i++)
        slotUI(x + 16 * U + (i % per) * (s + 6 * U), y + 44 * U + (i / per) * (s + 6 * U), s, st[i]);
    float by = y + 44 * U + ((st.size() + per - 1) / per) * (s + 6 * U) + 10 * U;
    if (button(x + 16 * U, by, w - 32 * U, 34 * U, "Take everything", true)) {
        for (auto& sl : st) if (sl.item >= 0) { int left = addSlot(PK.s, PACK, sl); sl.count = (int16_t)left; if (!left) sl = Slot{}; }
    }
}

// A chest, basket or storage jar.
static void storePanel(float x, float y, float w, float s) {
    auto& st = g_store[g_openKey];
    if ((int)st.size() < containerSlots(g_openBlock)) st.resize(containerSlots(g_openBlock));
    bool bag = g_openKey == BAG_STORE_KEY, post = g_openKey == POST_STORE_KEY;  // (v121: your bags; the post)
    text(x + 12 * U, y + 10 * U, 19 * U, bag ? "Your bags" : post ? "The post" : BLOCKS[g_openBlock].name, C_BRASS);
    int per = std::max(1, (int)((w - 32 * U) / (s + 6 * U)));
    for (size_t i = 0; i < st.size(); i++) {
        float sx = x + 16 * U + (i % per) * (s + 6 * U), sy = y + 44 * U + (i / per) * (s + 6 * U);
        if (over(sx, sy, s, s) && g_shift && g_click && st[i].item >= 0) {
            int left = addSlot(PK.s, PACK, st[i]);
            st[i].count = (int16_t)left;
            if (!left) st[i] = Slot{};
            g_click = false;
        }
        slotUI(sx, sy, s, st[i]);
    }
    float by = y + 44 * U + ((st.size() + per - 1) / per) * (s + 6 * U) + 10 * U;
    wrapText(x + 16 * U, by, w - 32 * U, 13 * U,
             bag ? "Shift-click moves a stack between your pack and your bags. The biggest bag you carry sets the room (a belt pouch adds 4); without the bag, what it held falls out." :
             post ? "Every post box and dispatch office opens on the same post: put something in here and take it out at any other." :
                    "Shift-click moves a stack between your pack and this. Breaking it spills what's inside.", C_DIM);
}

// ---------------- the tech tree's stations (content.h, world_content.cpp) ----------------
static int g_contentScroll = 0;
static void contentPanel(float x, float y, float w, float h, float s) {
    const CBlock* d = contentBlockDef(g_openBlock);
    const CStation* st = contentStationAt(g_openBlock);
    if (!st) { if (d && d->use == CU_STORAGE) storePanel(x, y, w, s); return; }
    text(x + 12 * U, y + 10 * U, 19 * U, st->name, C_BRASS);
    int at = contentStationItem(*st);
    float row = 46 * U;
    if (st->type == ST_MAKE) {
        std::vector<int> cl;
        contentRecipesAt(at, cl);
        float top = y + 44 * U;
        float helpH = st->help && st->help[0] ? 50 * U : 0;
        int visible = std::max(1, (int)((h - 54 * U - helpH) / row));
        g_contentScroll = std::max(0, std::min((int)cl.size() - visible, g_contentScroll - g_wheelMenu));
        for (int k = 0; k < visible && k + g_contentScroll < (int)cl.size(); k++) contentRecipeRow(x, top + k * row, w, row, cl[k + g_contentScroll]);
        if (cl.empty()) wrapText(x + 16 * U, top, w - 32 * U, 13 * U, "Nothing can be made here yet.", C_DIM);
        if (helpH > 0) wrapText(x + 16 * U, y + h - helpH, w - 32 * U, 13 * U, st->help, C_DIM);
        return;
    }
    // PROCESS: inputs, fuel, outputs, progress
    CProcState& m = g_cproc[g_openKey];
    int nIn = std::max(1, std::min(2, (int)st->inputs));
    auto cell = [&](float sx, float sy, Slot& sl, int kind) {  // kind 0 input, 1 fuel, 2 output
        bool o = over(sx, sy, s, s);
        slotBox(sx, sy, s, sl, o);
        if (o && sl.item >= 0) g_tip = itemLabel(sl.item);
        if (!o || !g_click) return;
        if (kind == 2) {
            if (sl.item < 0) return;
            if (PK.cursor.item < 0) std::swap(PK.cursor, sl);
            else if (PK.cursor.item == sl.item && PK.cursor.count + sl.count <= stackMax(sl.item)) { PK.cursor.count = (int16_t)(PK.cursor.count + sl.count); sl = Slot{}; }
            return;
        }
        bool okIn = PK.cursor.item < 0 || (kind == 0 ? contentProcInput(at, PK.cursor.item) : contentFuelSecs(PK.cursor.item, nullptr) > 0);
        if (okIn) slotClick(sl, PK.cursor, false);
        else say(kind == 0 ? "That isn't worked here." : "That won't burn.", false);
    };
    float iy = y + 50 * U;
    text(x + 16 * U, iy - 4 * U, 13 * U, "In", C_DIM);
    for (int i = 0; i < nIn; i++) cell(x + 16 * U + i * (s + 10 * U), iy + 12 * U, m.in[i], 0);
    float ox = x + w - 26 * U - 2 * s;
    text(ox, iy - 4 * U, 13 * U, "Out", C_DIM);
    cell(ox, iy + 12 * U, m.out[0], 2);
    cell(ox + s + 10 * U, iy + 12 * U, m.out[1], 2);
    float bx = x + 26 * U + nIn * (s + 10 * U), bw = ox - bx - 10 * U;
    rect(bx, iy + 12 * U + s * 0.45f, bw, 8 * U, {0.1f, 0.08f, 0.06f, 1});
    rect(bx, iy + 12 * U + s * 0.45f, bw * clampf(m.prog, 0, 1), 8 * U, C_MOSS);
    float fy = iy + s + 34 * U;
    if (st->fuel) {
        text(x + 16 * U, fy + s * 0.3f, 15 * U, "Fuel", C_PARCH);
        cell(x + 70 * U, fy, m.fuel, 1);
        float gx = x + 82 * U + s, gw = w - (gx - x) - 16 * U;
        rect(gx, fy + s * 0.45f, gw, 8 * U, {0.1f, 0.08f, 0.06f, 1});
        rect(gx, fy + s * 0.45f, gw * clampf(m.burnMax > 0 ? m.burn / m.burnMax : 0, 0, 1), 8 * U, m.heat + st->heatBonus >= 2 ? C_EMBER : C_BRASS);
        fy += s + 14 * U;
    }
    int x0, y0, z0;
    unpackKey(g_openKey, x0, y0, z0);
    const char* status = contentStatus(g_openKey);
    if (!contentNeedMet(*st, x0, y0, z0) && st->needText && st->needText[0]) status = st->needText;
    text(x + 16 * U, fy, 15 * U, status ? status : "Working...", status ? C_EMBER : C_MOSS);
    // what it does
    float ly = fy + 28 * U;
    std::vector<std::string> lines;
    for (auto& r : contentProcs()) {
        if (!contentStationRuns(*st, r.at)) continue;
        std::string l = (r.src->name ? std::string(TR(r.src->name)) + ": " : std::string()) + (r.inN[0] > 0 ? std::to_string(r.inN[0]) + " " + contentRefName(r.in[0]) : std::string(TR("in time")));
        if (r.inN[1] > 0) l += " + " + std::to_string(r.inN[1]) + " " + contentRefName(r.in[1]);
        l += " -> " + std::to_string(r.outN) + " " + TR(itemName(r.out));
        if (r.out2N > 0) l += " + " + std::to_string(r.out2N) + " " + TR(itemName(r.out2));
        char t[48];
        snprintf(t, sizeof t, " (%.0fs%s)", r.secs, r.heat >= 3 ? ", very hot" : r.heat == 2 ? ", hot" : "");
        lines.push_back(l + t);
    }
    int vis = std::max(1, (int)((y + h - 70 * U - ly) / (18 * U)));
    g_contentScroll = std::max(0, std::min((int)lines.size() - vis, g_contentScroll - g_wheelMenu));
    for (int k = 0; k < vis && k + g_contentScroll < (int)lines.size(); k++) text(x + 16 * U, ly + k * 18 * U, 13 * U, lines[k + g_contentScroll], C_PARCH);
    if (st->help && st->help[0]) wrapText(x + 16 * U, y + h - 60 * U, w - 32 * U, 13 * U, st->help, C_DIM);
}

// ---------------- the paper map (M, with a map in the pack) ----------------
static float g_mapZoom = 2.0f;  // screen pixels (at 720p) a block
static v4 tileColour(int tile) {
    static std::vector<v4> cache;
    if (cache.empty()) cache.assign(2048, v4{-1, 0, 0, 0});
    if (tile < 0 || tile >= 2048) return {0.5f, 0.5f, 0.5f, 1};
    if (cache[tile].x >= 0) return cache[tile];
    int tx = (tile % 16) * 16, ty = (tile / 16) * 16;
    float r = 0, g = 0, b = 0, n = 0;
    for (int j = 0; j < 16; j++)
        for (int i = 0; i < 16; i++) {
            const uint8_t* c = &ATLAS_RGBA[((ty + j) * 256 + tx + i) * 4];
            if (c[3] < 128) continue;
            r += c[0]; g += c[1]; b += c[2]; n++;
        }
    if (n == 0) n = 1;
    return cache[tile] = v4{r / n / 255, g / n / 255, b / n / 255, 1};
}
static v4 mixv(v4 a, v4 b, float t) { return {a.x + (b.x - a.x) * t, a.y + (b.y - a.y) * t, a.z + (b.z - a.z) * t, 1}; }
static void mapScreen(float W_, float H_) {
    const v4 paper{0.86f, 0.81f, 0.70f, 1}, ink{0.25f, 0.18f, 0.12f, 1};
    float w = std::min(W_ - 40 * U, 900 * U), h = H_ - 60 * U, x0 = (W_ - w) / 2, y0 = 30 * U;
    rect(0, 0, W_, H_, {0, 0, 0, 0.45f});
    rect(x0, y0, w, h, paper);
    frame(x0, y0, w, h, {0.42f, 0.30f, 0.18f, 1}, 3);
    float mx0 = x0 + 12 * U, my0 = y0 + 40 * U, mw = w - 24 * U, mh = h - 80 * U;
    if (over(mx0, my0, mw, mh) && g_wheelMenu) g_mapZoom = clampf(g_mapZoom * (g_wheelMenu > 0 ? 1.25f : 0.8f), 0.5f, 8.0f);
    g_wheelMenu = 0;
    float ppb = g_mapZoom * U;  // pixels a block
    double cxw = PL.pos.x, czw = PL.pos.z;  // (the map is centred on you)
    auto toScr = [&](double wx, double wz, float& sx, float& sy) { sx = (float)(mx0 + mw / 2 + (wx - cxw) * ppb); sy = (float)(my0 + mh / 2 + (wz - czw) * ppb); };
    double wx0 = cxw - mw / 2 / ppb, wx1 = cxw + mw / 2 / ppb, wz0 = czw - mh / 2 / ppb, wz1 = czw + mh / 2 / ppb;
    int c0x = (int)std::floor(wx0 / CS), c1x = (int)std::floor(wx1 / CS), c0z = (int)std::floor(wz0 / CS), c1z = (int)std::floor(wz1 / CS);
    float cell = 4 * ppb;
    for (int cz = c0z; cz <= c1z; cz++)
        for (int cx = c0x; cx <= c1x; cx++) {
            const MapCell* m = mapCellAt(cx, cz);
            if (!m) continue;
            const MapCell* west = mapCellAt(cx - 1, cz);
            const MapCell* north = mapCellAt(cx, cz - 1);
            for (int j = 0; j < 4; j++)
                for (int i = 0; i < 4; i++) {
                    int k = j * 4 + i;
                    float sx, sy;
                    toScr(cx * CS + i * 4, cz * CS + j * 4, sx, sy);
                    float ex = sx + cell, ey = sy + cell;
                    if (ex < mx0 || ey < my0 || sx > mx0 + mw || sy > my0 + mh) continue;
                    sx = std::max(sx, mx0); sy = std::max(sy, my0); ex = std::min(ex, mx0 + mw); ey = std::min(ey, my0 + mh);
                    v4 c;
                    if (m->col[k] & 0x8000) {
                        float d = std::min(1.0f, (m->col[k] & 15) / 10.0f);
                        c = mixv(v4{0.55f, 0.70f, 0.78f, 1}, v4{0.25f, 0.40f, 0.60f, 1}, d);
                    } else {
                        BlockId tb = (BlockId)m->col[k];
                        c = validBlock(tb) ? tileColour(BLOCKS[tb].top) : v4{0.5f, 0.5f, 0.5f, 1};
                        // hill shading: lit from the north-west
                        int hw = i > 0 ? m->h[k - 1] : west ? west->h[k + 3] : m->h[k];
                        int hn = j > 0 ? m->h[k - 4] : north ? north->h[k + 12] : m->h[k];
                        float sh = clampf(1 + ((m->h[k] - hw) + (m->h[k] - hn)) * 0.06f, 0.6f, 1.35f);
                        c = v4{c.x * sh, c.y * sh, c.z * sh, 1};
                    }
                    rect(sx, sy, ex - sx, ey - sy, mixv(c, paper, 0.35f));
                }
        }
    // pins: where you started, your bed, your things, and your own
    struct P { double x, z; std::string name; v4 c; int idx; };
    std::vector<P> pins;
    dv3 sp = W.gen.spawnPoint();
    pins.push_back({sp.x, sp.z, "start", {0.35f, 0.55f, 0.25f, 1}, -1});
    if (g_hasBed) pins.push_back({g_bedPos[0] + 0.5, g_bedPos[2] + 0.5, "bed", {0.65f, 0.45f, 0.2f, 1}, -1});
    if (g_hasDeathPos) pins.push_back({g_deathPos.x, g_deathPos.z, "your things", {0.75f, 0.2f, 0.2f, 1}, -1});
    static const v4 PC[6] = {{0.75f, 0.2f, 0.2f, 1}, {0.2f, 0.35f, 0.7f, 1}, {0.2f, 0.55f, 0.25f, 1}, {0.6f, 0.3f, 0.6f, 1}, {0.75f, 0.5f, 0.1f, 1}, {0.2f, 0.2f, 0.2f, 1}};
    for (size_t i = 0; i < g_pins.size(); i++) pins.push_back({g_pins[i].x + 0.5, g_pins[i].z + 0.5, g_pins[i].name, PC[g_pins[i].colour % 6], (int)i});
    int nearPin = -1;
    float nearD = 12 * U;
    for (size_t i = 0; i < pins.size(); i++) {
        float sx, sy;
        toScr(pins[i].x, pins[i].z, sx, sy);
        if (sx < mx0 || sy < my0 || sx > mx0 + mw || sy > my0 + mh) continue;
        rect(sx - 4 * U, sy - 4 * U, 8 * U, 8 * U, pins[i].c);
        frame(sx - 4 * U, sy - 4 * U, 8 * U, 8 * U, ink, 1);
        double dx = pins[i].x - PL.pos.x, dz = pins[i].z - PL.pos.z;
        text(sx + 7 * U, sy - 8 * U, 12 * U, TRF("%s  %d m", TR(pins[i].name.c_str()), (int)std::sqrt(dx * dx + dz * dz)), ink);
        float d = std::hypot(g_mouseX - sx, g_mouseY - sy);
        if (pins[i].idx >= 0 && d < nearD) { nearD = d; nearPin = pins[i].idx; }
    }
    // you: a dot and the way you face
    {
        float sx, sy;
        toScr(PL.pos.x, PL.pos.z, sx, sy);
        float fx = std::sin(PL.yaw), fz = -std::cos(PL.yaw);
        for (int k = 0; k < 5; k++) rect(sx + fx * k * 2.5f * U - 1.5f * U, sy + fz * k * 2.5f * U - 1.5f * U, 3 * U, 3 * U, {0.75f, 0.15f, 0.1f, 1});
        rect(sx - 3 * U, sy - 3 * U, 6 * U, 6 * U, {0.75f, 0.15f, 0.1f, 1});
    }
    // clicks: left adds a pin, right takes the nearest one off
    if (over(mx0, my0, mw, mh)) {
        if (g_click) {
            int wx = (int)std::floor(cxw + (g_mouseX - (mx0 + mw / 2)) / ppb), wz = (int)std::floor(czw + (g_mouseY - (my0 + mh / 2)) / ppb);
            mapAddPin(wx, wz);
        } else if (g_rclick && nearPin >= 0) mapRemovePin(nearPin);
    }
    // north, the scale and how to use it
    textC(x0 + w / 2, y0 + 10 * U, 19 * U, "Map", ink);
    text(x0 + 16 * U, y0 + 12 * U, 14 * U, "N  ^", ink);
    float bar = 100 * ppb;
    while (bar > mw / 3) bar /= 2;
    int barBlocks = (int)std::round(bar / ppb);
    rect(x0 + 16 * U, y0 + h - 30 * U, bar, 3 * U, ink);
    text(x0 + 20 * U + bar, y0 + h - 37 * U, 12 * U, TRF("%d blocks", barBlocks), ink);
    std::string help = "It fills in as you walk with it. Click: add a pin.  Right click a pin: remove it.  Wheel: zoom.  M or Esc: close.";
    text(x0 + w - textW(help.c_str(), 12 * U) - 16 * U, y0 + h - 34 * U, 12 * U, help, {0.42f, 0.34f, 0.25f, 1});
}

// ---------------- canvas walls (v130, canvas.cpp): the easel ----------------
static bool packHas(int item);
static std::string s_cvTip;
static uint16_t packRGB(v4 c) {
    auto q = [](float v) { return (int)(clampf(v, 0, 1) * 31 + 0.5f); };
    return (uint16_t)(0x8000 | (q(c.x) << 10) | (q(c.y) << 5) | q(c.z));
}
static v4 unpackRGB(uint16_t c) { return {((c >> 10) & 31) / 31.0f, ((c >> 5) & 31) / 31.0f, (c & 31) / 31.0f, 1}; }
static v4 hexv(uint32_t h) { return {((h >> 16) & 255) / 255.0f, ((h >> 8) & 255) / 255.0f, (h & 255) / 255.0f, 1}; }
static const uint32_t CV_PAL[16] = {0x1c1a18, 0xf2efe6, 0x8a8a86, 0x6b4428, 0xa0522d, 0xb8432e, 0xe07a2e, 0xd99a2b,
                                    0xe8d25a, 0x5e7d3a, 0x2f5a2e, 0x5aa8b0, 0x3f6f9a, 0x253c6b, 0x7a4a8a, 0xd98aa0};
static const char* CV_NAME[16] = {"Charcoal", "Chalk", "Ash", "Umber", "Sienna", "Red ochre", "Orange", "Yellow ochre",
                                  "Yellow", "Green earth", "Deep green", "Teal", "Blue", "Indigo", "Purple", "Pink"};
static uint16_t s_cvCol = 0;  // (0: the rag, which wipes back to bare cloth)
static int s_cvBrush = 1;
static bool s_cvStroke = false, s_cvInit = false;
static std::vector<uint16_t> s_cvUndo;
static CanvasView s_cvUndoView;

static void canvasSnapshot() {
    const CanvasView& v = g_canvasView;
    int PW = v.w * CANVAS_RES, PH = v.h * CANVAS_RES;
    s_cvUndo.resize((size_t)PW * PH);
    for (int gy = 0; gy < PH; gy++) for (int gx = 0; gx < PW; gx++) s_cvUndo[(size_t)gy * PW + gx] = canvasGet(gx, gy);
    s_cvUndoView = v;
}
static bool canvasCanUndo() {
    const CanvasView& v = g_canvasView, &u = s_cvUndoView;
    return !s_cvUndo.empty() && u.x0 == v.x0 && u.ytop == v.ytop && u.z == v.z && u.w == v.w && u.h == v.h;
}

// The paper map printed onto the wall, centred where the wall stands: a pixel is one map square (4 blocks), north up.
static void canvasPrintMap() {
    const CanvasView& v = g_canvasView;
    int PW = v.w * CANVAS_RES, PH = v.h * CANVAS_RES;
    const v4 paper{0.86f, 0.81f, 0.70f, 1};
    double cx = v.x0 + v.w * 0.5, cz = v.z + 0.5;
    int found = 0;
    for (int gy = 0; gy < PH; gy++)
        for (int gx = 0; gx < PW; gx++) {
            int bx = (int)std::floor(cx + (gx - PW * 0.5 + 0.5) * 4), bz = (int)std::floor(cz + (gy - PH * 0.5 + 0.5) * 4);
            int chx = (int)std::floor((double)bx / CS), chz = (int)std::floor((double)bz / CS);
            const MapCell* m = mapCellAt(chx, chz);
            if (!m) { canvasSet(gx, gy, packRGB(paper)); continue; }
            found++;
            int i = (bx - chx * CS) / 4, j = (bz - chz * CS) / 4, k = j * 4 + i;
            v4 c;
            if (m->col[k] & 0x8000) {
                float d = std::min(1.0f, (m->col[k] & 15) / 10.0f);
                c = mixv(v4{0.55f, 0.70f, 0.78f, 1}, v4{0.25f, 0.40f, 0.60f, 1}, d);
            } else {
                BlockId tb = (BlockId)m->col[k];
                c = validBlock(tb) ? tileColour(BLOCKS[tb].top) : v4{0.5f, 0.5f, 0.5f, 1};
                int hw = i > 0 ? m->h[k - 1] : m->h[k], hn = j > 0 ? m->h[k - 4] : m->h[k];
                float sh = clampf(1 + ((m->h[k] - hw) + (m->h[k] - hn)) * 0.06f, 0.6f, 1.35f);
                c = v4{c.x * sh, c.y * sh, c.z * sh, 1};
            }
            canvasSet(gx, gy, packRGB(mixv(c, paper, 0.25f)));
        }
    // marks: the wall itself, your bed, where you started, and your pins
    auto mark = [&](double wx, double wz, uint32_t col, bool cross) {
        int gx = (int)std::floor((wx - cx) / 4 + PW * 0.5), gy = (int)std::floor((wz - cz) / 4 + PH * 0.5);
        uint16_t c = packRGB(hexv(col));
        canvasSet(gx, gy, c);
        if (cross) { canvasSet(gx - 1, gy, c); canvasSet(gx + 1, gy, c); canvasSet(gx, gy - 1, c); canvasSet(gx, gy + 1, c); }
    };
    dv3 sp = W.gen.spawnPoint();
    mark(sp.x, sp.z, 0x3a7a2a, false);
    for (auto& p : g_pins) mark(p.x + 0.5, p.z + 0.5, 0x2a4aa0, false);
    if (g_hasBed) mark(g_bedPos[0] + 0.5, g_bedPos[2] + 0.5, 0xa06a20, false);
    mark(cx, cz, 0xb02018, true);
    say(found ? "You copy your map onto the canvas. The red cross is this wall." : "Your map has nothing drawn around here yet: walk about with it first.", false);
}

static void canvasScreen(float W_, float H_) {
    const CanvasView& v = g_canvasView;
    s_cvTip.clear();
    if (v.w <= 0 || !isCanvasAt(v.x0, v.ytop, v.z)) { g_screen = SCR_NONE; return; }
    if (!s_cvInit) { s_cvInit = true; s_cvCol = packRGB(hexv(CV_PAL[0])); }
    int PW = v.w * CANVAS_RES, PH = v.h * CANVAS_RES;
    const v4 ink{0.25f, 0.18f, 0.12f, 1}, cloth{0.78f, 0.69f, 0.63f, 1};
    rect(0, 0, W_, H_, {0, 0, 0, 0.5f});
    float w = std::min(W_ - 40 * U, 1000 * U), h = H_ - 60 * U, x0 = (W_ - w) / 2, y0 = 30 * U;
    rect(x0, y0, w, h, {0.20f, 0.15f, 0.10f, 0.97f});
    frame(x0, y0, w, h, A(C_BRASS, 0.8f), 2);
    textC(x0 + w / 2, y0 + 10 * U, 19 * U, v.w * v.h > 1 ? TRF("Canvas wall: %d x %d panels", v.w, v.h) : std::string(TR("Canvas wall")), C_PARCH);
    // the picture
    float side = 190 * U, aw = w - side - 40 * U, ah = h - 110 * U;
    float cell = std::max(1.0f, std::min(aw / PW, ah / PH));
    float ax = x0 + 20 * U + (aw - cell * PW) / 2, ay = y0 + 46 * U + (ah - cell * PH) / 2;
    frame(ax - 6 * U, ay - 6 * U, cell * PW + 12 * U, cell * PH + 12 * U, {0.45f, 0.32f, 0.20f, 1}, 6 * U);
    for (int gy = 0; gy < PH; gy++)
        for (int gx = 0; gx < PW; gx++) {
            uint16_t c = canvasGet(gx, gy);
            rect(ax + gx * cell, ay + gy * cell, cell + 0.5f, cell + 0.5f, c ? unpackRGB(c) : cloth);
        }
    for (int i = 1; i < v.w; i++) rect(ax + i * CANVAS_RES * cell - 0.5f, ay, 1, cell * PH, {0, 0, 0, 0.25f});
    for (int j = 1; j < v.h; j++) rect(ax, ay + j * CANVAS_RES * cell - 0.5f, cell * PW, 1, {0, 0, 0, 0.25f});
    if (!g_mouseHeld) s_cvStroke = false;
    if (over(ax, ay, cell * PW, cell * PH)) {
        int gx = (int)((g_mouseX - ax) / cell), gy = (int)((g_mouseY - ay) / cell);
        int r0 = -(s_cvBrush - 1) / 2, r1 = s_cvBrush / 2;
        if (g_click) { canvasSnapshot(); s_cvStroke = true; }
        if (s_cvStroke && g_mouseHeld)
            for (int dy = r0; dy <= r1; dy++) for (int dx = r0; dx <= r1; dx++) canvasSet(gx + dx, gy + dy, s_cvCol);
        if (g_rclick) { uint16_t c = canvasGet(gx, gy); s_cvCol = c; }
        frame(ax + (gx + r0) * cell, ay + (gy + r0) * cell, (r1 - r0 + 1) * cell, (r1 - r0 + 1) * cell, {1, 1, 1, 0.7f}, 1.5f);
    }
    // the colours
    float sx = x0 + w - side - 10 * U, sy = y0 + 46 * U, sw = 40 * U;
    text(sx, sy, 14 * U, "Colours", C_PARCH);
    sy += 22 * U;
    for (int i = 0; i < 16; i++) {
        float px = sx + (i % 4) * (sw + 6 * U), py = sy + (i / 4) * (sw + 6 * U);
        uint16_t c = packRGB(hexv(CV_PAL[i]));
        rect(px, py, sw, sw, hexv(CV_PAL[i]));
        bool o = over(px, py, sw, sw);
        frame(px, py, sw, sw, s_cvCol == c ? v4{1, 1, 1, 1} : o ? A(C_BRASS, 0.9f) : v4{0, 0, 0, 0.6f}, s_cvCol == c ? 3 : 1.2f);
        if (o) { s_cvTip = CV_NAME[i]; if (g_click) s_cvCol = c; }
    }
    sy += 4 * (sw + 6 * U) + 4 * U;
    {   // the rag, and the colour in hand
        rect(sx, sy, sw, sw, cloth);
        bool o = over(sx, sy, sw, sw);
        frame(sx, sy, sw, sw, s_cvCol == 0 ? v4{1, 1, 1, 1} : o ? A(C_BRASS, 0.9f) : v4{0, 0, 0, 0.6f}, s_cvCol == 0 ? 3 : 1.2f);
        text(sx + 6 * U, sy + 12 * U, 12 * U, "rag", ink);
        if (o) { s_cvTip = "Rag: wipes back to bare cloth"; if (g_click) s_cvCol = 0; }
        rect(sx + 2 * (sw + 6 * U), sy, 2 * sw + 6 * U, sw, s_cvCol ? unpackRGB(s_cvCol) : cloth);
        frame(sx + 2 * (sw + 6 * U), sy, 2 * sw + 6 * U, sw, {0, 0, 0, 0.6f}, 1.2f);
    }
    sy += sw + 14 * U;
    float bw = 4 * sw + 18 * U, bh = 30 * U;
    static const char* BR[3] = {"Fine", "Medium", "Broad"};
    for (int i = 0; i < 3; i++) {
        float bx = sx + i * (bw + 6 * U) / 3;
        if (button(bx, sy, (bw - 12 * U) / 3, bh, (s_cvBrush == i + 1 ? "> " : "") + std::string(TR(BR[i])))) s_cvBrush = i + 1;
    }
    sy += bh + 8 * U;
    if (button(sx, sy, bw, bh, "Fill with this colour")) {
        canvasSnapshot();
        for (int gy = 0; gy < PH; gy++) for (int gx = 0; gx < PW; gx++) canvasSet(gx, gy, s_cvCol);
    }
    sy += bh + 8 * U;
    if (button(sx, sy, bw, bh, "Undo", canvasCanUndo())) {
        std::vector<uint16_t> back = s_cvUndo;
        canvasSnapshot();
        for (int gy = 0; gy < PH; gy++) for (int gx = 0; gx < PW; gx++) canvasSet(gx, gy, back[(size_t)gy * PW + gx]);
    }
    sy += bh + 8 * U;
    bool hasMap = packHas(IT_MAP);
    if (button(sx, sy, bw, bh, "Print my map", hasMap, "Copies your paper map onto the wall, centred here")) { canvasSnapshot(); canvasPrintMap(); }
    if (!hasMap && over(sx, sy, bw, bh)) s_cvTip = "Needs a paper map in your pack";
    sy += bh + 8 * U;
    if (button(sx, sy, bw, bh, "Wipe it clean")) {
        canvasSnapshot();
        for (int gy = 0; gy < PH; gy++) for (int gx = 0; gx < PW; gx++) canvasSet(gx, gy, 0);
    }
    if (button(sx, y0 + h - 50 * U, bw, 36 * U, "Done")) g_screen = SCR_NONE;
    std::string help = "Click and drag: paint.  Right click: pick up a colour from the picture.  Panels side by side join into one picture.  Esc: done.";
    text(x0 + 20 * U, y0 + h - 34 * U, 12 * U, help, {0.75f, 0.68f, 0.55f, 1});
    if (!s_cvTip.empty()) {
        float ts = 15 * U * g_textMul, tw = textW(s_cvTip.c_str(), ts) + 16 * U;
        float tx = std::max(4.0f, std::min(g_mouseX + 16 * U, W_ - tw - 4));
        rect(tx, g_mouseY + 16 * U, tw, ts + 11 * U, {0.05f, 0.04f, 0.03f, 0.95f});
        text(tx + 8 * U, g_mouseY + 20 * U, ts, s_cvTip, C_PARCH);
    }
}

// ---------------- reader ----------------
static int g_readScroll = 0;
static void reader(float W_, float H_) {
    pot::Doc* d = docOfItem(g_readDoc);
    float w = std::min(W_ - 40 * U, 760 * U), h = H_ - 80 * U, x = (W_ - w) / 2, y = 40 * U;
    rect(x, y, w, h, {0.86f, 0.81f, 0.70f, 0.98f});
    frame(x, y, w, h, {0.35f, 0.25f, 0.15f, 1}, 3);
    v4 ink{0.20f, 0.14f, 0.09f, 1}, faint{0.42f, 0.34f, 0.25f, 1};
    if (!d) { text(x + 20 * U, y + 20 * U, 18 * U, "The page is torn and blank.", ink); return; }
    textC(x + w / 2, y + 16 * U, 22 * U, pot::docName(*d), ink);
    float cy = y + 56 * U - g_readScroll * 40 * U;
    float bottom = y + h - 60 * U;
    for (auto& e : d->e) {
        if (cy > y + 40 * U && cy < bottom) text(x + 24 * U, cy, 17 * U, TR(e.title) + (e.count > 1 ? "  (x" + std::to_string(e.count) + ")" : ""), ink);
        cy += 24 * U;
        float eh = wrapText(x + 32 * U, cy, w - 64 * U, 14 * U * g_textMul, e.body, faint, false);
        if (cy > y + 40 * U && cy + eh < bottom) wrapText(x + 32 * U, cy, w - 64 * U, 14 * U * g_textMul, e.body, faint);
        cy += eh + 14 * U;
    }
    if (d->e.empty()) text(x + 24 * U, y + 60 * U, 16 * U, "Nothing written yet. Study something at a study table.", faint);
    g_readScroll = std::max(0, g_readScroll - g_wheelMenu);
    float by = y + h - 50 * U;
    bool canCopy = d->kind != pot::NOTEBOOK && carriedNotebook() != nullptr;
    if (button(x + 20 * U, by, 260 * U, 36 * U, "Copy into my notebook", canCopy)) copyIntoNotebook();
    if (g_readBoardKey >= 0 && button(x + 300 * U, by, 200 * U, 36 * U, "Take it down", true)) pinboardTake();
    if (button(x + w - 140 * U, by, 120 * U, 36 * U, "Close", true)) g_screen = SCR_NONE;
}

// ---------------- the ending (v115): the seed ship is away ----------------
static void endingScreen(float W_, float H_) {
    rect(0, 0, W_, H_, {0.02f, 0.02f, 0.05f, 0.88f});
    float w = std::min(W_ - 40 * U, 720 * U), x = (W_ - w) / 2, y = H_ * 0.14f;
    textC(W_ / 2, y, 44 * U, "The first batch on another world", v4{0.878f, 0.706f, 0.361f, 1});
    y += 70 * U;
    int days = (int)(g_time / surv::DAY_LEN) + 1;
    char b[200];
    snprintf(b, sizeof b, "Day %d.", days);
    textC(W_ / 2, y, 18 * U, b, C_BRASS);
    y += 40 * U;
    const char* story =
        "You came to a world with nothing but your hands. You knapped flint by a river, slept under a bank, and fired your first pot. "
        "From copper to bronze, iron to steam, wires to chips, you built a seed that builds itself, proved it, and flew it to another star.";
    y += wrapText(x, y, w, 17 * U, story, C_PARCH) + 14 * U;
    std::string farTxt = voyageEndingText();  // (v117: what the landed seed did, from its own record)
    if (!farTxt.empty()) y += wrapText(x, y, w, 17 * U, farTxt, C_PARCH) + 14 * U;
    y += wrapText(x, y, w, 17 * U, "The seed ship ferries you between the worlds: right-click it to fly. The interstellar teleport link steps between them too, "
                  "and the star chart and the return beacon follow the seed.", C_DIM) + 30 * U;
    textC(W_ / 2, y, 22 * U, "You won Bryce. Thank you for playing.", C_BRASS);
    y += 60 * U;
    float bw = 240 * U, bh = 42 * U;
    if (button(W_ / 2 - bw - 10 * U, y, bw, bh, "Keep playing", true)) g_screen = SCR_NONE;
    if (button(W_ / 2 + 10 * U, y, bw, bh, "Back to the title", true)) { g_screen = SCR_NONE; g_wantTitle = true; }
}

// ---------------- the jump (v117): the seed ship between the stars (voyage.cpp) ----------------
static void voyageScreen(float W_, float H_) {
    static uint64_t t0 = 0, last = 0;
    uint64_t now = GetTickCount64();
    if (now - last > 500) t0 = now;  // (a new jump: the screen was not up a moment ago)
    last = now;
    float t = (now - t0) / 1000.0f;
    rect(0, 0, W_, H_, {0.0f, 0.0f, 0.02f, 1});
    // stars streaming past
    for (int i = 0; i < 160; i++) {
        uint32_t h = (uint32_t)i * 2654435761u;
        float sx = (h % 1000) / 1000.0f - 0.5f, sy = ((h >> 10) % 1000) / 1000.0f - 0.5f;
        float z = std::fmod(((h >> 20) % 1000) / 1000.0f + t * (0.15f + std::min(t, 6.0f) * 0.12f), 1.0f);
        float k = 0.08f / std::max(0.02f, 1.0f - z), len = 1 + std::min(t, 6.0f) * 4 * z;
        float px = W_ / 2 + sx * W_ * k * 4, py = H_ / 2 + sy * H_ * k * 4;
        if (px < 0 || py < 0 || px > W_ || py > H_) continue;
        float b = std::min(1.0f, z * 1.4f);
        rect(px, py, 2 * U * len * std::fabs(sx) + 2 * U, 2 * U * len * std::fabs(sy) + 2 * U, {0.8f * b, 0.85f * b, b, 1});
    }
    static const char* LOG[] = {
        "The seed ship climbs on a column of light.",
        "Orbit. The mission controller checks the seed, the cargo and the destination.",
        "The drive folds the distance. The stars smear and go out.",
        "Another star. A rocky world below, with air, water and rock.",
        "The heat shield glows. The ion thrusters steer for a dry, level landing ground.",
        "Down."};
    float y = H_ * 0.2f;
    textC(W_ / 2, y, 40 * U, std::string("To ") + voyagePlanet(), v4{0.878f, 0.706f, 0.361f, 1});
    y += 70 * U;
    int shown = std::min(6, (int)(t / 1.4f) + 1);
    for (int i = 0; i < shown; i++) { textC(W_ / 2, y, 18 * U, LOG[i], C_PARCH); y += 32 * U; }
    y += 30 * U;
    float bw = 300 * U, bh = 44 * U;
    if (shown >= 6 && button(W_ / 2 - bw / 2, y, bw, bh, "Step out onto the new world", true)) voyageArrive();
}

// ---------------- HUD ----------------
// World-gen map overlay (M): the fields around the player, a pixel per 32 blocks, north up.
static void genMapPanel(float W_, float H_) {
    if (!genMapOn()) return;
    float sz = std::min(H_ * 0.62f, W_ * 0.45f), x0 = W_ - sz - 14 * U, y0 = 104 * U;
    rect(x0 - 6 * U, y0 - 30 * U, sz + 12 * U, sz + 54 * U, A(C_PANEL, 0.9f));
    const GenMapImage* m = genMapImage();
    if (!m) { textC(x0 + sz / 2, y0 + sz / 2, 15 * U, "sampling...", C_PARCH); return; }
    char b[160];
    snprintf(b, sizeof b, "Map: %s", m->name);
    text(x0, y0 - 24 * U, 15 * U, b, C_BRASS);
    int n = m->n;
    float px = sz / n;
    for (int y = 0; y < n; y++) {
        int x = 0;
        while (x < n) {  // one rect per run of (nearly) the same colour
            v3 c = m->rgb[y * n + x];
            int qr = (int)(c.x * 48), qg = (int)(c.y * 48), qb = (int)(c.z * 48), e = x + 1;
            while (e < n) {
                v3 d = m->rgb[y * n + e];
                if ((int)(d.x * 48) != qr || (int)(d.y * 48) != qg || (int)(d.z * 48) != qb) break;
                e++;
            }
            rect(x0 + x * px, y0 + y * px, (e - x) * px + 0.5f, px + 0.5f, v4{c.x, c.y, c.z, 1});
            x = e;
        }
    }
    // the player: where, and which way they face
    float sx = x0 + sz / 2 + (PL.pos.x - m->cx) / m->bpp * px, sy = y0 + sz / 2 + (PL.pos.z - m->cz) / m->bpp * px;
    float fx = std::sin(PL.yaw), fz = -std::cos(PL.yaw);
    for (int i = 1; i <= 6; i++) rect(sx + fx * i * 2.5f * U - 1.5f * U, sy + fz * i * 2.5f * U - 1.5f * U, 3 * U, 3 * U, {1, 1, 1, 1});
    rect(sx - 4 * U, sy - 4 * U, 8 * U, 8 * U, {0, 0, 0, 1});
    rect(sx - 3 * U, sy - 3 * U, 6 * U, 6 * U, {1, 0.2f, 0.8f, 1});
    snprintf(b, sizeof b, "%d blocks across, seed %u   M next, Shift+M off", (int)(n * m->bpp), W.gen.seed);
    text(x0, y0 + sz + 6 * U, 13 * U, b, C_DIM);
}

// ---------------- field guide (J) and survey (G) ----------------
static int g_codexScroll = 0;
static void codexScreen(float W_, float H_) {
    rect(0, 0, W_, H_, {0, 0, 0, 0.45f});
    float w = std::min(W_ - 40 * U, 1100 * U), h = H_ - 80 * U, x = (W_ - w) / 2, y = 40 * U;
    panel(x, y, w, h);
    std::vector<CodexSection> secs;
    codexSections(secs);
    int f = 0, t = 0;
    for (auto& s : secs) { f += s.found; t += s.total; }
    char b[200];
    static int page = -1;  // (a creature's page, open over the lists)
    snprintf(b, sizeof b, "Field guide: %d of %d found (%d%%)", f, t, t ? f * 100 / t : 0);
    text(x + 18 * U, y + 12 * U, 21 * U, b, C_BRASS);
    {
        int best = 0, next = 0, sc = codexScore(&best);
        const char* rk = codexRank(sc, &next);
        if (next > 0) snprintf(b, sizeof b, "%s: %d points (next rank at %d)", rk, sc, next);
        else snprintf(b, sizeof b, "%s: %d points", rk, sc);
        text(x + 18 * U + textW("Field guide: 0000 of 0000 found (100%)", 21 * U) + 24 * U, y + 16 * U, 15 * U, b, C_PARCH);
    }
    textC(x + w - 150 * U, y + 16 * U, 13 * U, page >= 0 ? "click to go back" : "click a creature to read about it; J or Esc to close", C_DIM);
    if (page >= 0) {
        std::vector<std::string> L;
        codexCreaturePage(page, L);
        float px = x + 60 * U, py = y + 70 * U, pw = w - 120 * U;
        rect(px - 20 * U, py - 20 * U, pw + 40 * U, h - 110 * U, A(C_PANEL, 0.97f));
        frame(px - 20 * U, py - 20 * U, pw + 40 * U, h - 110 * U, C_BRASS, 2);
        for (size_t i = 0; i < L.size(); i++) {
            float sz = i == 0 ? 24 * U : 16 * U;
            if (i == 0) { text(px, py, sz, L[i], C_BRASS); py += 40 * U; }
            else py += wrapText(px, py, pw, sz, L[i], C_PARCH) + 10 * U;
        }
        if (g_click || g_rclick) page = -1;
        g_wheelMenu = 0;
        return;
    }
    float cw = (w - 36 * U) / secs.size(), top = y + 52 * U, bottom = y + h - 16 * U, lh = 18 * U;
    g_codexScroll = std::max(0, g_codexScroll - g_wheelMenu * 3);
    for (size_t i = 0; i < secs.size(); i++) {
        auto& s = secs[i];
        float cx = x + 18 * U + i * cw;
        snprintf(b, sizeof b, "%s  %d/%d", s.title.c_str(), s.found, s.total);
        text(cx, top, 16 * U, b, C_PARCH);
        rect(cx, top + 22 * U, cw - 20 * U, 4 * U, {0, 0, 0, 0.4f});
        rect(cx, top + 22 * U, (cw - 20 * U) * (s.total ? (float)s.found / s.total : 0), 4 * U, C_BRASS);
        float cy = top + 34 * U - g_codexScroll * lh;
        for (auto& it : s.items) {
            if (cy >= top + 30 * U && cy + lh < bottom) {
                bool hot = it.found && it.id >= 0 && over(cx, cy, cw - 20 * U, lh);
                if (hot) rect(cx - 4 * U, cy - 1 * U, cw - 16 * U, lh, {1, 1, 1, 0.08f});
                text(cx, cy, 14 * U, it.name, hot ? C_BRASS : it.found ? C_PARCH : C_DIM);
                if (hot && g_click) { page = it.id; g_click = false; }
            }
            cy += lh;
        }
    }
}
static void surveyPanel(float W_, float H_) {
    if (!g_survey) return;
    auto& L = surveyLines();
    if (L.empty()) return;
    float w = 0;
    for (auto& s : L) w = std::max(w, textW(s.c_str(), 14 * U));
    float x = 14 * U, y = H_ * 0.42f, lh = 19 * U;
    rect(x - 6 * U, y - 28 * U, w + 16 * U, L.size() * lh + 36 * U, A(C_PANEL, 0.8f));
    text(x, y - 24 * U, 15 * U, "Survey (G)", C_BRASS);
    for (size_t i = 0; i < L.size(); i++) text(x, y + i * lh, 14 * U, L[i], C_PARCH);
}


// ---------------- the status band (top centre: the needs, the compass, body temperature, the clock) ----------------
// Each need: its mark, ten notches and its number; a gold outline when it runs low. Health, food, water and
// temperature from the start; rest, salt and diet join the first time they matter; air only while it is bad.
static const v4 C_HEALTH{0.769f, 0.345f, 0.227f, 1}, C_FOOD{0.878f, 0.706f, 0.361f, 1}, C_WATER{0.373f, 0.659f, 0.847f, 1};
static const v4 C_REST{0.612f, 0.525f, 0.784f, 1}, C_DIET{0.498f, 0.627f, 0.353f, 1}, C_AIRC{0.75f, 0.85f, 0.91f, 1};
static const v4 C_GOLD{0.878f, 0.706f, 0.361f, 1}, C_BANDBG{0.118f, 0.090f, 0.071f, 0.84f}, C_COLD{0.561f, 0.765f, 0.902f, 1}, C_HOT{0.91f, 0.58f, 0.35f, 1};
static const v4 C_CLOCK{0.659f, 0.596f, 0.471f, 1}, C_RED0{0.85f, 0.28f, 0.22f, 1};
#define C_RED (g_safeColours ? C_SAFE_BAD : C_RED0)
// 7x7 marks (one string per row, X = filled)
static const char* MARK_HEART[7] = {".XX.XX.", "XXXXXXX", "XXXXXXX", "XXXXXXX", ".XXXXX.", "..XXX..", "...X..."};
static const char* MARK_FOOD[7] = {"..XXX..", ".XXXXX.", "XXXXXXX", "XXXXXXX", "XXXXXXX", ".XXXXX.", "..XXX.."};
static const char* MARK_WATER[7] = {"...X...", "..XXX..", ".XXXXX.", "XXXXXXX", ".XXXXX.", "..XXX..", "...X..."};
static const char* MARK_REST[7] = {"..XXX..", ".XX....", "XX.....", "XX.....", "XX.....", ".XX....", "..XXX.."};
static const char* MARK_SALT[7] = {"...X...", "..X.X..", ".X...X.", "X.....X", ".X...X.", "..X.X..", "...X..."};
static const char* MARK_DIET[7] = {"..X.X..", ".XXXXX.", "XXX.XXX", ".XX.XX.", "XXX.XXX", ".XXXXX.", "..X.X.."};
static const char* MARK_AIR[7] = {".......", ".XX..X.", "X..XX.X", ".......", ".XX..X.", "X..XX.X", "......."};
static void mark(const char* const* m, float x, float y, float s, v4 c) {
    float p = s / 7;
    for (int j = 0; j < 7; j++)
        for (int i = 0; i < 7; i++)
            if (m[j][i] == 'X') rect(x + i * p, y + j * p, p + 0.2f, p + 0.2f, c);
}
static void triangle(float cx, float cy, float s, bool up, v4 c) {  // a small arrow of stacked bars
    for (int k = 0; k < 4; k++) {
        float w = s * (k + 1) / 4, yy = up ? cy - s / 2 + k * s / 4 : cy + s / 2 - (k + 1) * s / 4;
        rect(cx - w / 2, yy, w, s / 4 + 0.3f, c);
    }
}
static bool packHas(int item) { for (auto& s : PK.s) if (s.item == item) return true; return PK.cursor.item == item; }

static float statusBand(float W_, float H_, float dt) {
    (void)dt;
    const surv::State& S = g_surv;
    const float B = std::max(0.7f, H_ / 600.0f);  // the band's scale (the design is 960 x 540)
    const float bh = 34 * B, nW = 4 * B, nH = 10 * B, nG = 1 * B, ms = 10 * B, fs = 13 * B, pad = 6 * B;
    struct Item { int need; float v; v4 col; const char* const* mk; bool notches; bool low; bool vlow; };
    std::vector<Item> items;
    bool peace = S.diff == surv::PEACEFUL;
    auto shown = [&](int n) { return (S.shown >> n) & 1; };
    items.push_back({surv::N_HEALTH, PL.hp, C_HEALTH, MARK_HEART, true, PL.hp < 50, PL.hp < 25});
    if (!peace) {
        if (shown(surv::N_FOOD)) items.push_back({surv::N_FOOD, S.hunger, C_FOOD, MARK_FOOD, true, S.hunger < 50, S.hunger < 25});
        if (shown(surv::N_WATER)) items.push_back({surv::N_WATER, S.thirst, C_WATER, MARK_WATER, true, S.thirst < 50, S.thirst < 25});
        if (shown(surv::N_REST)) items.push_back({surv::N_REST, S.rest, C_REST, MARK_REST, true, S.rest < 50, S.rest < 25});
        if (shown(surv::N_SALT)) items.push_back({surv::N_SALT, S.salt, C_PARCH, MARK_SALT, false, S.salt < 30 || S.salt > 85, S.salt < 10});
        if (shown(surv::N_DIET)) { float v = surv::vitamins(S); items.push_back({surv::N_DIET, v, C_DIET, MARK_DIET, false, v < 25, v < 10}); }
        if (shown(surv::N_AIR)) items.push_back({surv::N_AIR, S.air, C_AIRC, MARK_AIR, true, S.air < 70, S.air < 40});
    }
    // widths
    auto itemW = [&](const Item& it) {
        float w = pad + ms + 5 * B + hudW(std::to_string((int)std::round(it.v)), fs) + pad;
        if (it.notches) w += 10 * (nW + nG) + 5 * B;
        if (it.need < surv::NEED_N && S.newTag[it.need] > 0) w += hudW("new", fs * 0.8f) + 4 * B;
        return w;
    };
    bool compass = packHas(IT_COMPASS), map = packHas(IT_MAP);
    float stripW = (compass || map) ? 220 * B : 0;
    char tbuf[64], cbuf[16];
    int mins = (int)(g_tod * 24 * 60);
    if (packHas(IT_WATCH)) snprintf(cbuf, sizeof cbuf, "%02d:%02d", mins / 60, mins % 60);  // (a watch: the exact time)
    else snprintf(cbuf, sizeof cbuf, "%s", g_sunT < 0.25f || g_sunT >= 0.75f ? "night" : g_sunT < 0.45f ? "morning" : g_sunT < 0.58f ? "noon" : "evening");
    float tempV = S.temp;
    if (packHas(IT_THERMOMETER)) snprintf(tbuf, sizeof tbuf, "%d\x7f %s", (int)std::round(tempV), surv::tempName(tempV));  // (a thermometer: the number)
    else snprintf(tbuf, sizeof tbuf, "%s", surv::tempName(tempV));
    bool showTemp = !peace;
    float total = 8 * B;
    for (auto& it : items) total += itemW(it) + 6 * B;
    if (stripW > 0) total += 13 * B + stripW;
    total += 13 * B;
    if (showTemp) total += hudW(tbuf, fs * 0.92f) + 8 * B + 12 * B;
    total += hudW(cbuf, fs * 0.92f) + 8 * B + 8 * B;
    float x = (W_ - total) / 2, y = 8 * B;
    rect(x, y, total, bh, C_BANDBG);
    rect(x, y + bh - 2 * B, total, 2 * B, {0.788f, 0.635f, 0.353f, 1});
    float cx = x + 8 * B, midY = y + (bh - 2 * B) / 2;
    for (auto& it : items) {
        float w = itemW(it);
        if (it.low) frame(cx, midY - 10 * B, w, 20 * B, C_GOLD, 1.0f * B);
        float ix = cx + pad;
        mark(it.mk, ix, midY - ms / 2, ms, it.vlow && it.need != surv::N_HEALTH ? C_RED : it.col);
        ix += ms + 5 * B;
        if (it.notches) {
            float f = clampf(it.v / 10.0f, 0, 10);
            v4 nc = it.vlow && it.need != surv::N_HEALTH ? C_RED : it.col;
            for (int k = 0; k < 10; k++) {
                float nx = ix + k * (nW + nG);
                rect(nx, midY - nH / 2, nW, nH, {0, 0, 0, 0.5f});
                float fill = clampf(f - k, 0, 1);
                if (fill > 0) rect(nx, midY - nH / 2, nW * fill, nH, nc);
            }
            ix += 10 * (nW + nG) + 5 * B;
        }
        std::string num = std::to_string((int)std::round(it.v));
        hudText(ix, midY - fs * 0.5f, fs, num, C_PARCH);
        ix += hudW(num, fs) + 4 * B;
        if (it.need < surv::NEED_N && S.newTag[it.need] > 0) hudText(ix, midY - fs * 0.45f, fs * 0.8f, "new", C_GOLD);
        cx += w + 6 * B;
    }
    // the compass strip: a heading tape (with a compass) and pins (with a map)
    if (stripW > 0) {
        rect(cx, midY - 7 * B, 1 * B, 14 * B, {0.42f, 0.35f, 0.27f, 1});
        cx += 7 * B;
        float sx = cx, sh = 26 * B, sy = midY - sh / 2;
        rect(sx, sy, stripW, sh, {0, 0, 0, 0.28f});
        float head = PL.yaw * 180.0f / PI;  // 0 north, 90 east
        auto relX = [&](float deg) { float r = std::remainder(deg - head, 360.0f); return std::fabs(r) <= 90 ? sx + stripW / 2 + r / 180.0f * stripW : -1.0f; };
        if (compass) {
            static const char* L[8] = {"N", "NE", "E", "SE", "S", "SW", "W", "NW"};
            for (int k = 0; k < 16; k++) {
                float px = relX(k * 22.5f);
                if (px < sx + 4 * B || px > sx + stripW - 4 * B) continue;
                if (k % 2 == 0) {
                    bool main = k % 4 == 0;
                    float ls = main ? 13 * B : 10 * B;
                    hudTextC(px, sy + 2 * B + (main ? 0 : 1.5f * B), ls, L[k / 2], k == 0 ? C_GOLD : C_PARCH);
                } else rect(px, sy + 7 * B, 1 * B, 5 * B, {0.66f, 0.6f, 0.47f, 1});
            }
            rect(sx + stripW / 2 - 1 * B, sy, 2 * B, sh, C_GOLD);
        } else hudTextC(sx + stripW / 2, sy + 2 * B, 10 * B, "no compass", C_DIM);
        if (map) {
            struct Pin { const char* name; dv3 p; v4 c; bool on; };
            dv3 sp = W.gen.spawnPoint();
            dv3 bp{g_bedPos[0] + 0.5, (double)g_bedPos[1], g_bedPos[2] + 0.5};
            Pin pins[3] = {{"start", sp, {0.62f, 0.75f, 0.47f, 1}, true}, {"your things", g_deathPos, C_HEALTH, g_hasDeathPos}, {"bed", bp, {0.85f, 0.7f, 0.45f, 1}, g_hasBed}};
            std::vector<Pin> all(pins, pins + 3);
            static const v4 PC[6] = {{0.94f, 0.45f, 0.4f, 1}, {0.5f, 0.65f, 0.95f, 1}, {0.55f, 0.85f, 0.5f, 1}, {0.8f, 0.6f, 0.85f, 1}, {0.95f, 0.75f, 0.35f, 1}, {0.8f, 0.8f, 0.8f, 1}};
            for (auto& up : g_pins) all.push_back({up.name, dv3{up.x + 0.5, 0, up.z + 0.5}, PC[up.colour % 6], true});
            for (auto& pn : all) {
                if (!pn.on) continue;
                double dx = pn.p.x - PL.pos.x, dz = pn.p.z - PL.pos.z;
                float dist = (float)std::sqrt(dx * dx + dz * dz);
                float brg = (float)std::atan2(dx, -dz) * 180.0f / PI;
                float r = std::remainder(brg - head, 360.0f);
                float px = sx + stripW / 2 + clampf(r, -88, 88) / 180.0f * stripW;
                rect(px - 3 * B, sy + sh - 9 * B, 6 * B, 6 * B, pn.c);
                char pb[48];
                snprintf(pb, sizeof pb, "%s %d m", pn.name, (int)dist);
                float lw = hudW(pb, 9 * B);
                float lx = clampf(px + 5 * B, sx + 2 * B, sx + stripW - lw - 2 * B);
                if (dist > 3) hudText(lx, sy + sh - 11 * B, 9 * B, pb, {0.94f, 0.63f, 0.54f, 1});
            }
        }
        cx += stripW + 6 * B;
    }
    rect(cx, midY - 7 * B, 1 * B, 14 * B, {0.42f, 0.35f, 0.27f, 1});
    cx += 7 * B;
    // body temperature: the number, how it feels, and which way it is going
    if (showTemp) {
        v4 tc = tempV < 35 ? C_COLD : tempV > 65 ? C_HOT : C_PARCH;
        hudText(cx + 4 * B, midY - fs * 0.46f, fs * 0.92f, tbuf, tc);
        cx += 4 * B + hudW(tbuf, fs * 0.92f) + 4 * B;
        float d = S.felt - S.temp;
        if (std::fabs(d) > 1.5f) triangle(cx + 4 * B, midY, 7 * B, d > 0, tc);
        cx += 12 * B;
    }
    hudText(cx + 4 * B, midY - fs * 0.46f, fs * 0.92f, cbuf, C_CLOCK);
    // the warnings hanging under the band: sicknesses (red) and other warnings (gold)
    float by = y + bh + 4 * B;
    std::vector<surv::Warning> ws;
    surv::warnings(S, ws);
    if (g_spectator) ws.insert(ws.begin(), {"Spectator: needs paused", false});
    if (!ws.empty()) {
        float ww = 0;
        for (auto& w : ws) ww += hudW(w.text, 12 * B) + 16 * B + 6 * B;
        float wx = (W_ - ww + 6 * B) / 2;
        for (auto& w : ws) {
            float tw = hudW(w.text, 12 * B) + 16 * B;
            rect(wx, by, tw, 20 * B, {0.118f, 0.090f, 0.071f, 0.82f});
            rect(wx, by, 3 * B, 20 * B, w.bad ? C_HEALTH : C_GOLD);
            hudText(wx + 9 * B, by + 3.5f * B, 12 * B, w.text, C_PARCH);
            wx += tw + 6 * B;
        }
        by += 24 * B;
    }
    return by;
}

// The view's warnings: dimming edges in bad air, an exhausted blink, the black of sleep.
static void bodyOverlays(float W_, float H_) {
    if (g_fx.dim > 0) {
        for (int k = 0; k < 8; k++) {
            float a = g_fx.dim * 0.11f, e = (k + 1) * std::min(W_, H_) * 0.025f;
            rect(0, 0, W_, e, {0, 0, 0, a}); rect(0, H_ - e, W_, e, {0, 0, 0, a});
            rect(0, e, e, H_ - 2 * e, {0, 0, 0, a}); rect(W_ - e, e, e, H_ - 2 * e, {0, 0, 0, a});
        }
    }
    if (g_fx.blink > 0) rect(0, 0, W_, H_, {0, 0, 0, std::min(1.0f, g_fx.blink)});
    if (g_snowGlare > 0.3f) {  // (v130: snow glare whitens the edges, then the whole view a little)
        float gl = clampf((g_snowGlare - 0.3f) / 0.7f, 0, 1);
        for (int k = 0; k < 8; k++) {
            float a = gl * 0.09f, e = (k + 1) * std::min(W_, H_) * 0.03f;
            v4 c{1, 0.98f, 0.95f, a};
            rect(0, 0, W_, e, c); rect(0, H_ - e, W_, e, c);
            rect(0, e, e, H_ - 2 * e, c); rect(W_ - e, e, e, H_ - 2 * e, c);
        }
        rect(0, 0, W_, H_, {1, 0.98f, 0.95f, gl * 0.22f});
    }
    if (g_sleepFade > 0) {
        float a = std::min(1.0f, g_sleepFade / 1.5f);
        rect(0, 0, W_, H_, {0, 0, 0, a});
        hudTextC(W_ / 2, H_ * 0.45f, 20 * U, g_sleepLine, A(C_PARCH, a));
    }
}

// The body, in the pack (E): every need with its number, the diet groups and salt.
static void bodyPanel(float x, float y, float w) {
    const surv::State& S = g_surv;
    hudText(x, y, 17 * U, TRF("Body  (%s)", TR(surv::diffName(S.diff))), C_BRASS);
    if (S.diff == surv::PEACEFUL) { hudText(x, y + 24 * U, 14 * U, "Peaceful: only health counts.", C_DIM); return; }
    struct Row { const char* name; float v; v4 c; const char* note; };
    char tn[32];
    snprintf(tn, sizeof tn, "%s", surv::tempName(S.temp));
    Row rows[] = {
        {"Food", S.hunger, C_FOOD, nullptr}, {"Water", S.thirst, C_WATER, nullptr}, {"Rest", S.rest, C_REST, nullptr},
        {"Warmth", S.temp, S.temp < 35 ? C_COLD : S.temp > 65 ? C_HOT : C_PARCH, tn},
        {"Salt", S.salt, C_PARCH, S.salt < 30 ? "low" : S.salt > 85 ? "too much" : "healthy 30-85"},
        {"Staples", S.staple, C_DIET, "roots, grain, beans"}, {"Protein", S.protein, C_DIET, "meat, fish, eggs"}, {"Produce", S.produce, C_DIET, "fruit, greens, mushrooms"},
    };
    float ry = y + 26 * U, bw = w * 0.38f;
    for (auto& r : rows) {  // (only the needs you've met so far: v101)
        if (!strcmp(r.name, "Rest") && !(S.shown & (1 << surv::N_REST))) continue;
        if (!strcmp(r.name, "Salt") && !(S.shown & (1 << surv::N_SALT))) continue;
        if (r.c.x == C_DIET.x && r.c.y == C_DIET.y && !(S.shown & (1 << surv::N_DIET))) continue;
        hudText(x, ry, 14 * U, r.name, C_PARCH);
        float bx = x + 70 * U;
        rect(bx, ry + 4 * U, bw, 8 * U, {0, 0, 0, 0.45f});
        rect(bx, ry + 4 * U, bw * clampf(r.v / 100, 0, 1), 8 * U, r.c);
        if (strcmp(r.name, "Warmth") || packHas(IT_THERMOMETER)) hudText(bx + bw + 8 * U, ry, 14 * U, std::to_string((int)std::round(r.v)), C_PARCH);
        if (r.note) hudText(bx + bw + 40 * U, ry, 12.5f * U, r.note, C_DIM);
        ry += 21 * U;
    }
}

static void hud(float W_, float H_, float dt) {
    // crosshair
    float cx = W_ / 2, cy = H_ / 2;
    rect(cx - 9 * U, cy - 1 * U, 18 * U, 2 * U, {1, 1, 1, 0.8f});
    rect(cx - 1 * U, cy - 9 * U, 2 * U, 18 * U, {1, 1, 1, 0.8f});
    if (g_breakProg > 0) {
        rect(cx - 30 * U, cy + 18 * U, 60 * U, 5 * U, {0, 0, 0, 0.5f});
        rect(cx - 30 * U, cy + 18 * U, 60 * U * std::min(1.0f, g_breakProg), 5 * U, C_BRASS);
    }
    if (g_bowDraw > 0) {  // the bow, drawn
        rect(cx - 30 * U, cy + 18 * U, 60 * U, 5 * U, {0, 0, 0, 0.5f});
        rect(cx - 30 * U, cy + 18 * U, 60 * U * g_bowDraw, 5 * U, g_bowDraw >= 1 ? C_GOLD : C_PARCH);
    }
    if (!g_hint.empty() && g_screen == SCR_NONE) hudTextC(cx, cy + 30 * U, 16 * U, g_hint, A(C_PARCH, 0.9f));
    // hotbar
    float s = 46 * U, gap = 4 * U, bw = HOTBAR * (s + gap) - gap, bx = (W_ - bw) / 2, by = H_ - s - 14 * U;
    rect(bx - 6 * U, by - 6 * U, bw + 12 * U, s + 12 * U, A(C_PANEL, 0.75f));
    for (int i = 0; i < HOTBAR; i++) {
        slotBox(bx + i * (s + gap), by, s, PK.s[i]);
        if (i == PL.sel) frame(bx + i * (s + gap) - 2, by - 2, s + 4, s + 4, C_BRASS, 2.5f);
    }
    int held = heldItem();
    if (held >= 0 && g_screen == SCR_NONE) hudTextC(W_ / 2, by - 32 * U, 17 * U, itemLabel(held), C_PARCH);
    // breath under water (its own fast meter, over the hotbar)
    if (PL.air < 10) {
        float hw = 180 * U;
        rect(bx + bw - hw, by - 14 * U, hw, 7 * U, {0, 0, 0, 0.5f});
        rect(bx + bw - hw, by - 14 * U, hw * std::max(0.0f, PL.air) / 10, 7 * U, {0.5f, 0.75f, 1, 1});
    }
    // eating or drinking: a bar under the crosshair
    if (g_useProg > 0) {
        rect(cx - 30 * U, cy + 18 * U, 60 * U, 5 * U, {0, 0, 0, 0.5f});
        rect(cx - 30 * U, cy + 18 * U, 60 * U * std::min(1.0f, g_useProg), 5 * U, C_MOSS);
    }
    float bandBottom = statusBand(W_, H_, dt);
    {   // first steps (tutorial.cpp): the goal, on the right
        std::string t, g, tip;
        int sDone = 0, sTotal = 0;
        if (g_screen == SCR_NONE && tutorialGoal(t, g, tip, sDone, sTotal)) {
            g = padWords(g); tip = padWords(tip);
            float pw = std::min(W_ * 0.28f, 380 * U), px = W_ - pw - 14 * U, py = H_ * 0.30f;
            size_t at = DL.hud.size();
            float M = g_textMul;  // (the Access tab's text size)
            hudText(px + 10 * U, py + 8 * U, 14 * U * M, t, C_BRASS);
            float y = py + 30 * U * M;
            if (!g.empty()) y += hudWrap(px + 10 * U, y, pw - 20 * U, 15 * U * M, g, C_PARCH) + 6 * U;
            if (sTotal > 0) {  // (onboarding) the 15 stages: done ones filled, the one under way light, the rest dark
                float gap = 3 * U, bw = (pw - 20 * U - gap * (sTotal - 1)) / sTotal, bh = 6 * U;
                for (int i = 0; i < sTotal; i++) {
                    float bx = px + 10 * U + i * (bw + gap);
                    rect(bx, y, bw, bh, i < sDone ? C_BRASS : i == sDone ? A(C_PARCH, 0.55f) : v4{0, 0, 0, 0.45f});
                }
                y += bh + 8 * U;
            }
            if (!tip.empty()) {  // (onboarding) a tip for what just happened: the first dusk, getting soaked, ...
                hudText(px + 10 * U, y, 13 * U * M, "Tip", C_EMBER);
                y += 18 * U * M;
                y += hudWrap(px + 10 * U, y, pw - 20 * U, 14 * U * M, tip, A(C_PARCH, 0.9f)) + 6 * U;
            }
            size_t n0 = DL.hud.size();
            rect(px, py, pw, y - py + 4 * U, A(C_PANEL, 0.72f));
            std::rotate(DL.hud.begin() + at, DL.hud.begin() + n0, DL.hud.end());  // (the panel goes under the text)
        }
    }
    // messages (top left, under the band's height)
    float my = std::max(14 * U, bandBottom + 8 * U);
    for (auto& m : g_msgs) {
        m.t -= dt;
        float a = std::min(1.0f, m.t);
        if (a <= 0) continue;
        my += hudWrap(14 * U, my, std::min(W_ * 0.3f, 460 * U) * g_textMul, 17 * U * g_textMul, padWords((g_safeColours && !m.good ? "! " : "") + TR(m.s)), A(m.good ? C_PARCH : C_EMBER, a)) + 4 * U;  // (TR: a message said in English is looked up whole)
    }
    g_msgs.erase(std::remove_if(g_msgs.begin(), g_msgs.end(), [](const Msg& m) { return m.t <= 0; }), g_msgs.end());
    // lines in the middle of the screen (a new need, ...)
    {
        float ny = H_ * 0.68f;
        for (auto& n : g_notes) {
            n.t -= dt;
            float a = std::min(1.0f, n.t);
            if (a <= 0) continue;
            hudTextC(W_ / 2, ny, 18 * U * g_textMul, TR(n.s), A(C_BRASS, a));
            ny += 26 * U * g_textMul;
        }
        g_notes.erase(std::remove_if(g_notes.begin(), g_notes.end(), [](const Msg& m) { return m.t <= 0; }), g_notes.end());
    }
    captionsDraw(W_, H_, U, dt);  // (Subtitles: what can be heard, bottom right)
    // season, weather and frame rate (the clock is on the band)
    char tb[96];
    extern float g_fps;
    static const char* seasonNow = "spring";
    static float seasonT = 0;
    if ((seasonT -= dt) <= 0) {  // the season where the player stands (it differs across the world: the tropics have wet and dry)
        seasonT = 1.0f;
        extern float g_yearT;
        float h = (float)W.gen.height((float)PL.pos.x, (float)PL.pos.z);
        seasonNow = Gen::seasonName(W.gen.seasonAt((float)PL.pos.x, (float)PL.pos.z, h, g_yearT).season);
    }
    extern const char* weatherLabel();
    snprintf(tb, sizeof tb, "%s%s   %d fps", TR(seasonNow), TR(weatherLabel()), (int)(g_fps + 0.5f));
    float tw = textW(tb, 15 * U);
    rect(W_ - tw - 22 * U, 9 * U, tw + 16 * U, 25 * U, {0.08f, 0.06f, 0.05f, 0.45f});  // readable over bright cloud
    text(W_ - tw - 14 * U, 14 * U, 15 * U, tb, A(C_PARCH, 0.95f));
    // position (the block the feet are in): exact with GPS, the chunk in range of a nav tower, otherwise nothing
    int ncx, ncz;
    bool gps = gpsOn(), nav = !gps && navChunk(ncx, ncz);
    if (gps || nav) {
        if (gps) snprintf(tb, sizeof tb, "X %d  Y %d  Z %d", (int)std::floor(PL.pos.x), (int)std::floor(PL.pos.y), (int)std::floor(PL.pos.z));
        else snprintf(tb, sizeof tb, TR("Chunk %d, %d (nav tower)"), ncx, ncz);
        tw = textW(tb, 15 * U);
        rect(W_ - tw - 22 * U, 38 * U, tw + 16 * U, 25 * U, {0.08f, 0.06f, 0.05f, 0.45f});
        text(W_ - tw - 14 * U, 43 * U, 15 * U, tb, A(C_PARCH, 0.95f));
    }
    genMapPanel(W_, H_);
    surveyPanel(W_, H_);
}

// ---------------- the workbench (build.cpp) ----------------
// Left: the pack. Right: the materials in the pack the bench can work; pick one, then what to cut from it.
// Click makes one, shift-click makes as many as you can (up to 16).
static int g_benchScroll = 0;
static void benchRow(float x, float ry, float w, float row, const BenchOpt& o) {
    const char* why = benchBlocked(o);
    bool on = over(x + 6 * U, ry, w - 12 * U, row - 4 * U);
    rect(x + 6 * U, ry, w - 12 * U, row - 4 * U, on ? v4{0.25f, 0.19f, 0.13f, 0.9f} : v4{0.16f, 0.12f, 0.09f, 0.9f});
    drawIcon(o.out, x + 10 * U, ry + 4 * U, 34 * U);
    std::string nm = TR(itemName(o.out));
    if (o.outN > 1) nm += " x" + std::to_string(o.outN);
    text(x + 52 * U, ry + 4 * U, 16 * U, nm, why ? C_DIM : C_PARCH);
    std::string in = std::to_string(o.inN) + " " + TR(itemName(o.inItem));
    if (o.in2 >= 0) in += ", " + std::to_string(o.in2N) + " " + TR(itemName(o.in2));
    if (o.tool == TOOL_SAW_ITEM) in += "  (saw)";
    else if (o.tool) in += o.tool == TOOL_AXE ? "  (axe)" : o.tool == TOOL_KNIFE ? "  (knife)" : o.tool == TOOL_HAMMER ? "  (hammer)" : "";
    text(x + 52 * U, ry + 23 * U, 13 * U, in, why && strcmp(why, "Missing materials") == 0 ? C_EMBER : C_DIM);
    if (on) g_tip = why ? std::string(TR(o.what)) + "  [" + TR(why) + "]" : std::string(TR(o.what)) + TR("  (shift-click: make many)");
    if (on && g_click && !why) {
        int n = g_shift ? 16 : 1;
        for (int i = 0; i < n && benchMake(o); i++) {}
    }
}

// ---------------- the crafting grid and the recipe book (v101) ----------------
Slot g_grid[9];
bool g_textFocus = false;  // (v102) the recipe book's search box has the keys
static int g_gridPick = 0, g_bookScroll = 0;
void craftGridReturn() {
    g_textFocus = false;
    for (auto& sl : g_grid) {
        if (sl.item < 0) continue;
        int left = addSlot(PK.s, PACK, sl);
        if (left > 0) giveOrDrop(sl.item, left, PL.pos);
        sl = Slot{};
    }
    g_gridPick = 0;
}
// A thin bar on the right of a list: where you are in it. Click the track to jump.
static void scrollBar(float x, float y, float h, int total, int visible, int& scroll) {
    if (total <= visible) return;
    float w = 6 * U;
    rect(x, y, w, h, {0, 0, 0, 0.45f});
    float th = std::max(18 * U, h * visible / total), ty = y + (h - th) * scroll / std::max(1, total - visible);
    rect(x, ty, w, th, over(x - 4 * U, y, w + 8 * U, h) ? C_PARCH : C_BRASS);
    if (g_click && over(x - 4 * U, y, w + 8 * U, h)) {
        scroll = std::max(0, std::min(total - visible, (int)std::round((g_mouseY - y - th / 2) / std::max(1.0f, h - th) * (total - visible))));
        g_click = false;
    }
}
static void recipeIcon(int out, float x, float y, float s) {
    drawIcon(out == ID_NEW_NOTEBOOK ? -1 : out, x, y, s);
    if (out == ID_NEW_NOTEBOOK) tilePixels(iconTile(ICON_NOTEBOOK), x, y, s, 1);
}
// Make the grid's recipe once: onto the cursor (click) or into the pack (toPack). False if it couldn't.
static bool gridMakeOnce(int i, bool toPack) {
    const Recipe& r = RECIPES[i];
    if (r.tool != TOOL_NONE && !packHasTool(PK, r.tool)) return false;
    if (gridTimes(g_grid, 9, r) < 1) return false;
    bool doc = r.out == ID_NEW_NOTEBOOK;
    if (toPack) { if (PK.room(doc ? ID_DOC : r.out) < r.outN) return false; }
    else if (doc ? PK.cursor.item >= 0 : !(PK.cursor.item < 0 || (PK.cursor.item == r.out && !PK.cursor.wear && PK.cursor.count + r.outN <= stackMax(r.out)))) return false;
    int out = r.out;
    if (doc) { out = pot::newDoc(g_pot.docs, pot::NOTEBOOK, "Field notebook"); if (out < 0) { say("Too many written documents in this world.", false); return false; } }
    gridTake(g_grid, 9, r);
    if (toPack) PK.add(out, r.outN);
    else if (PK.cursor.item < 0) PK.cursor = Slot{(int16_t)out, (int16_t)r.outN};
    else PK.cursor.count = (int16_t)(PK.cursor.count + r.outN);
    uiSnd(SND_CRAFT, 0.6f);
    return true;
}
// Fill the grid with one making of a recipe from the pack (what was in the grid goes back first).
static bool gridFill(const Recipe& r, bool bench) {
    craftGridReturn();
    for (auto& g : r.in) if (g.n > 0 && have(PK, g.item) < g.n) return false;
    static const int SMALL[4] = {0, 1, 3, 4}, BIG[9] = {0, 1, 2, 3, 4, 5, 6, 7, 8};
    const int* slots = bench ? BIG : SMALL;
    int nSlots = bench ? 9 : 4, used = 0;
    for (auto& g : r.in) {
        if (g.n <= 0) continue;
        int need = g.n;
        std::vector<int> kinds = g.item == ANY_LOG ? std::vector<int>{IT_LOG, IT_BIRCH_LOG, IT_PINE_LOG} : std::vector<int>{g.item};
        for (int it : kinds) {
            int k = std::min(need, PK.count(it));
            while (k > 0) {
                if (used >= nSlots) { craftGridReturn(); return false; }
                int put = std::min(k, stackMax(it));
                PK.remove(it, put);
                g_grid[slots[used++]] = Slot{(int16_t)it, (int16_t)put};
                k -= put; need -= put;
            }
        }
    }
    return true;
}
static int g_benchTab = 0;  // 0 make (stations, doors, ladders ...), 1 cut and dress (shapes and stone)
static void benchScreen(float x, float y, float w, float h) {  // (v102: the bench's cut and dress, beside the pack)
    text(x + 12 * U, y + 10 * U, 19 * U, "Cut and dress", C_BRASS);
    // the materials the bench can work, from the pack
    std::vector<int> mats;
    BenchOpt tmp[16];
    for (auto& sl : PK.s)
        if (sl.item >= 0 && std::find(mats.begin(), mats.end(), (int)sl.item) == mats.end() && benchOptions(sl.item, tmp, 16) > 0) mats.push_back(sl.item);
    if (g_benchInput >= 0 && std::find(mats.begin(), mats.end(), g_benchInput) == mats.end()) g_benchInput = -1;
    if (g_benchInput < 0 && !mats.empty()) g_benchInput = mats[0];
    float s = 34 * U, gx = x + 12 * U, gy = y + 44 * U;
    if (mats.empty()) wrapText(gx, gy, w - 24 * U, 13 * U, "Bring planks, cobblestone, a stone you have mined, thatch or daub: the bench cuts slabs, stairs, walls and fences from them, and dresses stone into bricks, smooth and chiseled blocks.", C_DIM);
    int perRow = std::max(1, (int)((w - 24 * U) / (s + 4 * U)));
    for (size_t i = 0; i < mats.size(); i++) {
        float sx = gx + (i % perRow) * (s + 4 * U), sy = gy + (i / perRow) * (s + 4 * U);
        bool on = over(sx, sy, s, s);
        rect(sx, sy, s, s, mats[i] == g_benchInput ? C_SLOT_HI : C_SLOT);
        if (mats[i] == g_benchInput) frame(sx, sy, s, s, C_BRASS, 2);
        drawIcon(mats[i], sx + 3 * U, sy + 3 * U, s - 6 * U);
        if (on) g_tip = TRF("%s: %d in your pack", TR(itemName(mats[i])), PK.count(mats[i]));
        if (on && g_click) { g_benchInput = mats[i]; g_benchScroll = 0; g_click = false; }
    }
    float top = gy + (mats.empty() ? 70 * U : ((mats.size() + perRow - 1) / perRow) * (s + 4 * U) + 10 * U);
    std::vector<BenchOpt> rows;
    if (g_benchInput >= 0) { int n = benchOptions(g_benchInput, tmp, 16); rows.assign(tmp, tmp + n); }
    float row = 46 * U;
    int visible = std::max(1, (int)((y + h - 10 * U - top) / row));
    g_benchScroll = std::max(0, std::min((int)rows.size() - visible, g_benchScroll - g_wheelMenu));
    for (int k = 0; k < visible && k + g_benchScroll < (int)rows.size(); k++) benchRow(x, top + k * row, w - 12 * U, row, rows[k + g_benchScroll]);
    scrollBar(x + w - 12 * U, top, visible * row - 4 * U, (int)rows.size(), visible, g_benchScroll);
}


// ---------------- the classic pack screen (v102): one panel with the figure, the grid and the pack; the recipe
// book opens beside it ----------------
static bool g_bookOpen = true, g_bookCanOnly = false;
static int g_bookTab = 0, g_bookPage = 0, g_ghost = -1;
static std::string g_bookSearch;
enum { CAT_ALL, CAT_TOOLS, CAT_WEAR, CAT_MATS, CAT_FIRE, CAT_CAMP, CAT_N };
static int recipeCat(int out) {
    if (isArmorItem(out)) return CAT_WEAR;
    if (toolKind(out) != TOOL_NONE || toolLife(out) > 0) return CAT_TOOLS;
    switch (out) {
    case IT_FISHING_ROD: case IT_SICKLE: case IT_LEAD: case IT_CROOK: case IT_BUG_NET: case IT_STONE_HOE: case IT_FLINT_SPEAR:
    case IT_BOW: case IT_ARROW: case IT_SKIN_EMPTY: case IT_COMPASS: case IT_MAP: return CAT_TOOLS;
    case IT_CORDAGE: case IT_PLANKS: case IT_STICK: case IT_PAPER: case IT_BONE: case IT_BEESWAX: case IT_WHALE_OIL: case ID_NEW_NOTEBOOK: return CAT_MATS;
    case IT_TORCH: return CAT_FIRE;
    }
    if (out == blockItem(B_CANDLE) || out == blockItem(B_CAMPFIRE) || out == blockItem(B_GLOW_JAR)) return CAT_FIRE;
    return CAT_CAMP;
}
static const char* CAT_NAME[CAT_N] = {"All", "Tools and weapons", "Things to wear", "Materials", "Fire and light", "Camp and building"};
static std::string lower(std::string t) { for (auto& c : t) c = (char)tolower((unsigned char)c); return t; }
static std::string recipeInputs(const Recipe& r) {
    std::string in;
    for (auto& g : r.in) {
        if (g.n <= 0) continue;
        if (!in.empty()) in += ", ";
        in += std::to_string(g.n) + " " + TR(g.item == ANY_LOG ? "log" : itemName(g.item));
    }
    if (r.tool) in += TRF(" (with %s)", toolName(r.tool));
    return in;
}
// A slot's worth of faded icon: what the chosen recipe needs, shown in the empty grid.
static void ghostIcon(int item, int n, float x, float y, float s) {
    drawIcon(item, x + s * 0.12f, y + s * 0.12f, s * 0.76f);
    rect(x, y, s, s, A(C_SLOT, 0.62f));
    if (n > 1) { std::string c = std::to_string(n); text(x + s - textW(c.c_str(), s * 0.34f) - 3, y + s - s * 0.34f - 1, s * 0.34f, c, C_DIM); }
}
// The grid (n x n), the arrow and what it makes, with its top-left at x,y. Returns the width used.
static void craftBox(float x, float y, float s, bool bench) {
    int n = bench ? 3 : 2;
    float gap = s * 0.1f;
    text(x, y, 15 * U, bench ? "Workbench" : "Crafting", C_PARCH);
    float gy = y + 22 * U;
    bool empty = true;
    for (auto& sl : g_grid) if (sl.item >= 0) empty = false;
    if (!empty) g_ghost = -1;
    // the ghost: the chosen recipe's things, laid out in order
    std::vector<std::pair<int, int>> ghost;
    if (g_ghost >= 0) for (auto& g : RECIPES[g_ghost].in) if (g.n > 0) ghost.push_back({g.item == ANY_LOG ? IT_LOG : g.item, g.n});
    static const int SMALL[4] = {0, 1, 3, 4};
    for (int k = 0; k < n * n; k++) {
        int idx = bench ? k : SMALL[k];
        Slot& sl = g_grid[idx];
        float sx = x + (k % n) * (s + gap), sy = gy + (k / n) * (s + gap);
        if (over(sx, sy, s, s) && g_shift && g_click && sl.item >= 0) {  // shift-click: back to the pack
            int left = addSlot(PK.s, PACK, sl);
            if (left < sl.count) { sl.count = (int16_t)left; if (!left) sl = Slot{}; }
            g_click = false;
        }
        slotUI(sx, sy, s, sl);
        if (sl.item < 0 && k < (int)ghost.size()) ghostIcon(ghost[k].first, ghost[k].second, sx, sy, s);
    }
    float gw = n * s + (n - 1) * gap, my = gy + gw / 2;
    float ax = x + gw + 12 * U;
    text(ax, my - 11 * U, 22 * U, "->", C_DIM);
    float os = s + 8 * U, ox = ax + 34 * U, oy = my - os / 2;
    int m[8];
    int k = gridMatches(g_grid, 9, bench, m, 8);
    if (g_gridPick >= k) g_gridPick = 0;
    bool o = over(ox, oy, os, os);
    rect(ox - 3 * U, oy - 3 * U, os + 6 * U, os + 6 * U, A(C_BRASS, k ? 0.6f : 0.2f));
    slotBox(ox, oy, os, Slot{}, o && k);
    float ly = gy + gw + 6 * U;  // the line under the grid
    if (!k) {
        if (g_ghost >= 0) {
            const Recipe& r = RECIPES[g_ghost];
            recipeIcon(r.out, ox + os * 0.12f, oy + os * 0.12f, os * 0.76f);
            rect(ox, oy, os, os, A(C_SLOT, 0.62f));
            text(x, ly, 13 * U, TRF("%s: you're missing some of it", TR(r.name)), C_EMBER);
        } else if (!empty) text(x, ly, 13 * U, "That doesn't make anything.", C_DIM);
        return;
    }
    const Recipe& r = RECIPES[m[g_gridPick]];
    recipeIcon(r.out, ox + os * 0.12f, oy + os * 0.12f, os * 0.76f);
    if (r.outN > 1) { std::string c = std::to_string(r.outN); text(ox + os - textW(c.c_str(), os * 0.34f) - 3, oy + os - os * 0.34f - 1, os * 0.34f, c, C_PARCH); }
    bool tool = r.tool == TOOL_NONE || packHasTool(PK, r.tool);
    std::string line = tool ? std::string(TR(r.name)) : TRF("%s: needs %s", TR(r.name), toolName(r.tool));
    text(x, ly, 13 * U, line, tool ? C_PARCH : C_EMBER);
    if (k > 1) {  // the same things make more than one recipe: choose
        float bw = 22 * U, bx = ox + os + 10 * U, by = my - 11 * U;
        if (button(bx, by - 13 * U, bw, 22 * U, "<")) g_gridPick = (g_gridPick + k - 1) % k;
        if (button(bx, by + 13 * U, bw, 22 * U, ">")) g_gridPick = (g_gridPick + 1) % k;
        text(bx + bw + 6 * U, by + 3 * U, 12 * U, std::to_string(g_gridPick + 1) + "/" + std::to_string(k), C_DIM);
    }
    int times = gridTimes(g_grid, 9, r);
    if (o) g_tip = std::string(TR(r.hint)) + (tool ? (times > 1 ? TRF("  (click: take one, shift-click: make all %d)", times) : std::string(TR("  (click: take it)"))) : "");
    if (o && g_click) {
        g_click = false;
        if (!tool) say(TRF("Needs %s.", toolName(r.tool)), false);
        else if (g_shift) {
            int made = 0;
            while (made < 64 && gridMakeOnce(m[g_gridPick], true)) made++;
            if (made) say(TRF("Made %d %s.", made * r.outN, TR(r.name)));
            else say("No room in your pack.", false);
        } else if (!gridMakeOnce(m[g_gridPick], false)) say("Put down what you're holding first.", false);
    }
}
// You: the armour slots and a figure (the pack screen's top left).
static void wornBox(float x, float y, float s) {
    float gap = s * 0.1f;
    static const char* PART[4] = {TRN("Head"), TRN("Body"), TRN("Legs"), TRN("Feet")};
    for (int i = 0; i < 4; i++) {
        float ay = y + i * (s + gap);
        Slot& a = g_armor[i];
        bool o = over(x, ay, s, s);
        slotBox(x, ay, s, a, o);
        if (a.item < 0) hudTextC(x + s / 2, ay + s * 0.36f, 10 * U, PART[i], C_DIM);
        if (o) g_tip = a.item >= 0 ? itemLabel(a.item) : TRF("%s: put armour for the %s here", TR(PART[i]), TR(PART[i]));
        if (o && g_click) {
            Slot& c = PK.cursor;
            if (c.item < 0 || (isArmorItem(c.item) && armorPart(c.item) == i && c.count == 1)) std::swap(a, c);
            else say("That isn't worn there.", false);
        }
    }
    float fx = x + s + 8 * U, fw = 2 * s + 16 * U, fh = 4 * s + 3 * gap;
    rect(fx, y, fw, fh, {0.08f, 0.06f, 0.045f, 1});
    frame(fx, y, fw, fh, {0.04f, 0.03f, 0.02f, 1}, 2);
    {   // a plain figure, in the armour's colours where worn
        float c = fx + fw / 2, u = fh / 150;
        v4 skin{0.42f, 0.33f, 0.20f, 1};
        auto part = [&](int i) { return g_armor[i].item >= 0 ? v4{0.62f, 0.47f, 0.31f, 1} : skin; };
        rect(c - 12 * u, y + 12 * u, 24 * u, 24 * u, part(0));
        rect(c - 14 * u, y + 38 * u, 28 * u, 44 * u, part(1));
        rect(c - 24 * u, y + 38 * u, 9 * u, 40 * u, part(1));
        rect(c + 15 * u, y + 38 * u, 9 * u, 40 * u, part(1));
        rect(c - 13 * u, y + 83 * u, 12 * u, 40 * u, part(2));
        rect(c + 1 * u, y + 83 * u, 12 * u, 40 * u, part(2));
        rect(c - 14 * u, y + 123 * u, 13 * u, 12 * u, part(3));
        rect(c + 1 * u, y + 123 * u, 13 * u, 12 * u, part(3));
    }
    if (over(fx, y, fw, fh)) {
        char cut[96];
        snprintf(cut, sizeof cut, "What you wear: -%d%% damage, +%d warmth", (int)std::round(armorCut() * 100), (int)std::round(armorWarmth()));
        g_tip = cut;
    }
}
static void benchScreen(float x, float y, float w, float h);
// The recipe book: tabs down its left edge, a search box, a filter, pages of tiles.
static void recipeBook(float x, float y, float w, float h, bool bench) {
    float tabW = 40 * U, bx = x + tabW, bw = w - tabW;
    // the tabs
    static const int TAB_ICON[CAT_N] = {-1, IT_AXE, armorItem(0, 1), IT_CORDAGE, IT_TORCH, IT_WORKBENCH};
    for (int t = 0; t < CAT_N; t++) {
        float ty = y + 10 * U + t * (tabW + 4 * U);
        bool on = g_bookTab == t, o = over(x, ty, tabW, tabW);
        rect(x + (on ? 0 : 4 * U), ty, tabW - (on ? 0 : 4 * U), tabW, on ? C_PANEL : (o ? C_SLOT_HI : C_SLOT));
        if (TAB_ICON[t] >= 0) drawIcon(TAB_ICON[t], x + 9 * U, ty + 7 * U, 26 * U);
        else textC(x + tabW / 2 + 2 * U, ty + 11 * U, 13 * U, "All", on ? C_PARCH : C_DIM);
        if (o) g_tip = CAT_NAME[t];
        if (o && g_click) { g_bookTab = t; g_bookPage = 0; g_click = false; }
    }
    panel(bx, y, bw, h);
    float pad = 12 * U, cx = bx + pad, cw = bw - 2 * pad, cy = y + pad;
    // search
    {
        float sh = 28 * U;
        bool o = over(cx, cy, cw, sh);
        if (g_click) { g_textFocus = o; if (o) g_click = false; }
        if (g_textFocus) {
            for (char c : g_typed) {
                if (c == '\b') { if (!g_bookSearch.empty()) g_bookSearch.pop_back(); }
                else if (c == '\r' || c == 27) g_textFocus = false;
                else if (c >= 32 && c < 127 && g_bookSearch.size() < 24) g_bookSearch += c;
            }
            g_bookPage = 0;
        }
        rect(cx, cy, cw, sh, g_textFocus ? v4{0.10f, 0.08f, 0.06f, 0.98f} : v4{0.16f, 0.12f, 0.09f, 0.97f});
        frame(cx, cy, cw, sh, g_textFocus ? C_BRASS : A(C_BRASS, 0.5f), g_textFocus ? 2.0f : 1.2f);
        bool blink = g_textFocus && std::fmod(g_time * 2, 2.0) < 1;
        if (g_bookSearch.empty() && !g_textFocus) text(cx + 8 * U, cy + 6 * U, 14 * U, "Search", C_DIM);
        else text(cx + 8 * U, cy + 6 * U, 14 * U, g_bookSearch + (blink ? "_" : ""), C_PARCH);
        cy += sh + 8 * U;
    }
    // the filter
    {
        float bs = 16 * U;
        bool o = over(cx, cy, cw, bs);
        rect(cx, cy, bs, bs, C_SLOT);
        frame(cx, cy, bs, bs, C_BRASS, 1.2f);
        if (g_bookCanOnly) rect(cx + 4 * U, cy + 4 * U, bs - 8 * U, bs - 8 * U, C_BRASS);
        text(cx + bs + 8 * U, cy, 13 * U, "Only what I can make", o ? C_PARCH : C_DIM);
        if (o && g_click) { g_bookCanOnly = !g_bookCanOnly; g_bookPage = 0; g_click = false; }
        cy += bs + 10 * U;
    }
    // what to list
    struct Entry { int recipe, fixed; bool can; int content = -1; int away = -1; int proc = -1; };  // away/proc (v132): made elsewhere, found by search
    std::vector<Entry> list;
    int hidden = 0;
    Pack t = PK;  // what you have: the pack and the grid
    for (auto& sl : g_grid) if (sl.item >= 0) addSlot(t.s, PACK, sl);
    std::string q = lower(g_bookSearch);
    for (int i = 0; i < RECIPE_COUNT; i++) {
        const Recipe& r = RECIPES[i];
        if (r.bench && !bench) continue;
        if (!recipeKnown(g_known, r)) { hidden++; continue; }
        if (g_bookTab != CAT_ALL && recipeCat(r.out) != g_bookTab) continue;
        if (!q.empty() && lower(r.name).find(q) == std::string::npos && lower(recipeInputs(r)).find(q) == std::string::npos) continue;
        bool ok = r.tool == TOOL_NONE || packHasTool(PK, r.tool);
        for (auto& g : r.in) if (g.n > 0 && have(t, g.item) < g.n) ok = false;
        if (g_bookCanOnly && !ok) continue;
        list.push_back({i, -1, ok});
    }
    {   // the tech tree's recipes (content.h): by hand, and at the bench too; made straight from the book
        std::vector<int> cl;
        contentRecipesAt(AT_HAND, cl);
        if (bench) contentRecipesAt(AT_BENCH, cl);
        for (int ci : cl) {
            const CRecipeR& r = contentRecipes()[ci];
            bool known = true;
            for (int k = 0; k < 6; k++) if (r.inN[k] > 0 && r.in[k] >= 0 && !g_known.has(r.in[k])) known = false;
            if (!known) { hidden++; continue; }
            if (g_bookTab != CAT_ALL && recipeCat(r.out) != g_bookTab) continue;
            if (!q.empty() && lower(r.src->name).find(q) == std::string::npos && lower(contentInputsText(ci)).find(q) == std::string::npos) continue;
            const char* why = contentCraftBlocked(t, ci);
            bool ok = !why || !strcmp(why, "No room in your pack");
            if (g_bookCanOnly && !ok) continue;
            list.push_back({-1, -1, ok, ci});
        }
    }
    if (q.size() >= 3) {  // (v132) a search also finds what is made elsewhere: at stations, the anvil, by processes
        auto& rs = contentRecipes();
        int shown = 0;
        for (int ci = 0; ci < (int)rs.size() && shown < 40; ci++) {
            const CRecipeR& r = rs[ci];
            if (r.at == AT_HAND || (r.at == AT_BENCH && bench)) continue;
            if (lower(TR(itemName(r.out))).find(q) == std::string::npos && lower(r.src->name).find(q) == std::string::npos) continue;
            list.push_back({-1, -1, false, -1, ci});
            shown++;
        }
        auto& ps = contentProcs();
        for (int pi = 0; pi < (int)ps.size() && shown < 40; pi++) {
            if (lower(TR(itemName(ps[pi].out))).find(q) == std::string::npos) continue;
            list.push_back({-1, -1, false, -1, -1, pi});
            shown++;
        }
    }
    BenchOpt fx[16];
    int nf = bench ? benchFixed(fx, 16) : 0;
    if (g_bookTab == CAT_ALL || g_bookTab == CAT_CAMP)
        for (int i = 0; i < nf; i++) {
            bool ok = !benchBlocked(fx[i]);
            if (!q.empty() && lower(itemName(fx[i].out)).find(q) == std::string::npos) continue;
            if (g_bookCanOnly && !ok) continue;
            list.push_back({-1, i, ok});
        }
    std::stable_sort(list.begin(), list.end(), [](const Entry& a, const Entry& b) { return a.can > b.can; });
    // the tiles, a page at a time
    float ts = 46 * U, tg = 5 * U, footer = 50 * U;
    int cols = std::max(1, (int)((cw + tg) / (ts + tg))), rows = std::max(1, (int)((y + h - footer - cy + tg) / (ts + tg)));
    int per = cols * rows, pages = std::max(1, ((int)list.size() + per - 1) / per);
    if (over(bx, y, bw, h)) g_bookPage -= g_wheelMenu;
    g_bookPage = std::max(0, std::min(pages - 1, g_bookPage));
    if (list.empty())
        wrapText(cx, cy, cw, 13 * U, hidden && !g_bookCanOnly && q.empty() && g_bookTab == CAT_ALL ? "Nothing yet. Pick up what lies about: tall grass gives fibre, and there are sticks, stones and flint on the ground." : "Nothing here.", C_DIM);
    for (int k = 0; k < per && g_bookPage * per + k < (int)list.size(); k++) {
        const Entry& e = list[g_bookPage * per + k];
        float tx = cx + (k % cols) * (ts + tg), ty = cy + (k / cols) * (ts + tg);
        bool o = over(tx, ty, ts, ts);
        int out = e.away >= 0 ? contentRecipes()[e.away].out : e.proc >= 0 ? contentProcs()[e.proc].out
                : e.content >= 0 ? contentRecipes()[e.content].out : e.recipe >= 0 ? RECIPES[e.recipe].out : fx[e.fixed].out;
        rect(tx, ty, ts, ts, o ? C_SLOT_HI : C_SLOT);
        recipeIcon(out, tx + ts * 0.14f, ty + ts * 0.14f, ts * 0.72f);
        if (!e.can) rect(tx, ty, ts, ts, {0.06f, 0.04f, 0.03f, 0.55f});
        bool chosen = e.recipe >= 0 && e.recipe == g_ghost;
        frame(tx, ty, ts, ts, chosen ? C_PARCH : e.can ? A(C_BRASS, 0.8f) : v4{0, 0, 0, 0.4f}, chosen ? 2.0f : 1.2f);
        if (e.away >= 0 || e.proc >= 0) {  // (v132: made elsewhere: where, and from what)
            auto whereAt = [](int at) -> std::string {
                return at == AT_HAND ? TR("by hand") : at == AT_BENCH ? TR("at the workbench") : at == AT_ANVIL ? TR("at the anvil")
                     : at == AT_CAMPFIRE ? TR("on a campfire") : at == AT_SMELTER ? TR("in a smelter") : TRF("at the %s", itemLabel(at).c_str());
            };
            frame(tx + 2, ty + 2, ts - 4, ts - 4, {0.5f, 0.7f, 0.9f, 0.6f}, 1);
            if (o) {
                if (e.away >= 0) g_tip = TRF("%s: made %s from %s", itemLabel(out).c_str(), whereAt(contentRecipes()[e.away].at).c_str(), contentInputsText(e.away).c_str());
                else {
                    const CProcR& p = contentProcs()[e.proc];
                    std::string in;
                    for (int k = 0; k < 2; k++) if (p.inN[k] > 0) in += (k ? ", " : "") + std::to_string(p.inN[k]) + " " + contentRefName(p.in[k]);
                    g_tip = TRF("%s: made %s from %s", itemLabel(out).c_str(), whereAt(p.at).c_str(), in.empty() ? TR("nothing (it makes it over time)") : in.c_str());
                }
            }
        } else if (e.content >= 0) {  // (made at once: click one, shift-click up to 16)
            const CRecipeR& r = contentRecipes()[e.content];
            if (r.outN > 1) { std::string c = std::to_string(r.outN); text(tx + ts - textW(c.c_str(), ts * 0.3f) - 3, ty + ts - ts * 0.3f - 1, ts * 0.3f, c, C_PARCH); }
            if (o) { const char* why = contentCraftBlocked(PK, e.content); g_tip = std::string(TR(r.src->name)) + ": " + contentInputsText(e.content) + (why ? std::string("  [") + TR(why) + "]" : std::string(TR("  (click: make one, shift-click: make many)"))); }
            if (o && g_click) {
                g_click = false;
                craftGridReturn();
                std::string msg;
                bool ok = false;
                for (int k = 0; k < (g_shift ? 16 : 1) && contentCraft(PK, e.content, msg); k++) ok = true;
                say(msg, ok);
                uiSnd(ok ? SND_CRAFT : SND_DENY, 0.6f);
            }
        } else if (e.recipe >= 0) {
            const Recipe& r = RECIPES[e.recipe];
            if (r.outN > 1) { std::string c = std::to_string(r.outN); text(tx + ts - textW(c.c_str(), ts * 0.3f) - 3, ty + ts - ts * 0.3f - 1, ts * 0.3f, c, C_PARCH); }
            if (o) g_tip = std::string(TR(r.name)) + ": " + recipeInputs(r) + (e.can ? "" : TR("  [missing something]"));
            if (o && g_click) {
                g_click = false;
                if (g_shift) { craftGridReturn(); pot::Result res = craft(PK, e.recipe, g_pot); say(res.msg, res.ok); uiSnd(res.ok ? SND_CRAFT : SND_DENY, 0.6f); }
                else if (gridFill(r, bench)) g_ghost = -1;
                else g_ghost = e.recipe;  // (missing something: show it faded in the grid)
            }
        } else {
            const BenchOpt& b = fx[e.fixed];
            if (b.outN > 1) { std::string c = std::to_string(b.outN); text(tx + ts - textW(c.c_str(), ts * 0.3f) - 3, ty + ts - ts * 0.3f - 1, ts * 0.3f, c, C_PARCH); }
            std::string in = std::to_string(b.inN) + " " + TR(itemName(b.inItem));
            if (b.in2 >= 0) in += ", " + std::to_string(b.in2N) + " " + TR(itemName(b.in2));
            if (o) { const char* why = benchBlocked(b); g_tip = std::string(TR(itemName(b.out))) + ": " + in + (why ? std::string("  [") + TR(why) + "]" : std::string(TR("  (shift-click: make many)"))); }
            if (o && g_click) { g_click = false; int n = g_shift ? 16 : 1; for (int i = 0; i < n && benchMake(b); i++) {} }
        }
    }
    // pages and what's left to find
    float py = y + h - footer + 6 * U;
    if (pages > 1) {
        float bwid = 26 * U, mid = bx + bw / 2;
        if (button(mid - 60 * U, py, bwid, 22 * U, "<", g_bookPage > 0)) g_bookPage--;
        textC(mid, py + 3 * U, 13 * U, std::to_string(g_bookPage + 1) + " / " + std::to_string(pages), C_DIM);
        if (button(mid + 60 * U - bwid, py, bwid, 22 * U, ">", g_bookPage < pages - 1)) g_bookPage++;
    }
    if (hidden) textC(bx + bw / 2, py + 26 * U, 12 * U, TRF("%d more to find", hidden), C_DIM);
}
static void classicScreen(float W_, float H_) {
    bool bench = g_screen == SCR_BENCH;
    float s = 44 * U, gap = s * 0.1f, pad = 14 * U;
    float gw = 9 * s + 8 * gap, iw = gw + 2 * pad;
    float top = 4 * s + 3 * gap + 6 * U;
    float ih = pad + top + 14 * U + 18 * U + 3 * s + 2 * gap + gap * 3 + s + pad;
    float bookW = 40 * U + 5 * (46 * U) + 4 * (5 * U) + 24 * U + 4 * U, sep = 10 * U;
    bool book = g_bookOpen || (bench && g_benchTab == 1);
    if (bench && g_benchTab == 1) bookW = 420 * U;
    float total = iw + (book ? bookW + sep : 0);
    float x0 = (W_ - total) / 2, y0 = std::max(10 * U, (H_ - ih - 50 * U) / 2);
    float ix = x0 + (book ? bookW + sep : 0);
    if (book) {
        if (bench && g_benchTab == 1) { panel(x0, y0, bookW, ih); benchScreen(x0, y0, bookW, ih); }
        else recipeBook(x0, y0, bookW, ih, bench);
    } else { g_textFocus = false; g_ghost = -1; }
    panel(ix, y0, iw, ih);
    // top: you (pack) or the bench's two modes, and the grid
    float ty = y0 + pad;
    if (!bench) wornBox(ix + pad, ty, s);
    else {
        float bw = 130 * U;
        if (button(ix + pad, ty + 22 * U, bw, 30 * U, g_benchTab == 0 ? "> Make" : "Make")) g_benchTab = 0;
        if (button(ix + pad, ty + 58 * U, bw, 30 * U, g_benchTab == 1 ? "> Cut and dress" : "Cut and dress")) { g_benchTab = 1; g_benchScroll = 0; }
        wrapText(ix + pad, ty + 98 * U, bw, 12 * U, g_benchTab == 0 ? "Everything you make by hand, and more." : "Shapes and dressed stone, on the left.", C_DIM);
    }
    int n = bench ? 3 : 2;
    float cw = n * s + (n - 1) * gap + 12 * U + 34 * U + s + 8 * U + 44 * U;
    craftBox(ix + iw - pad - cw, ty, s, bench);
    // the pack and the hotbar
    float py = y0 + pad + top + 14 * U;
    text(ix + pad, py, 15 * U, "Pack", C_PARCH);
    packGrid(ix + pad, py + 20 * U, s);
    // the book's button, under the panel
    if (!(bench && g_benchTab == 1)) {
        float by = y0 + ih + 8 * U, bs = 40 * U;
        bool o = over(ix, by, bs, bs);
        rect(ix, by, bs, bs, o ? C_SLOT_HI : C_SLOT);
        frame(ix, by, bs, bs, C_BRASS, 1.5f);
        tilePixels(iconTile(ICON_BOOK), ix + 7 * U, by + 7 * U, bs - 14 * U, 1);
        text(ix + bs + 10 * U, by + 12 * U, 13 * U, g_bookOpen ? "Close the recipe book" : "Recipe book", C_DIM);
        if (o && g_click) { g_bookOpen = !g_bookOpen; g_click = false; }
    }
    static int opens = 0, lastScreen = -1;  // (the how-to line only for the first few times)
    if (lastScreen != g_screen) opens++;
    lastScreen = g_screen;
    if (opens <= 3) textC(W_ / 2, y0 + ih + 60 * U, 13 * U, g_padActive && padConnected() ? "A picks up and puts down, X takes half or one, Y moves a stack across. The d-pad jumps between slots. B closes." : "Click to pick up and put down, right-click for half or one, shift-click to move a stack. E or Esc closes.", C_DIM);
}

void drawUI(float dt) {
    float W_ = (float)R.width, H_ = (float)R.height;
    U = std::max(0.7f, H_ / 720.0f) * g_uiMul;
    g_tip.clear();
    if (g_screen == SCR_NONE || g_screen == SCR_PAUSE) { bodyOverlays(W_, H_); hud(W_, H_, dt); }
    if (g_screen == SCR_PACK || g_screen == SCR_STATION || g_screen == SCR_BENCH) {
        rect(0, 0, W_, H_, {0, 0, 0, 0.35f});
        float s = 44 * U, gap = s * 0.1f, gw = 9 * s + 8 * gap;
        if (g_screen != SCR_STATION) classicScreen(W_, H_);
        else {
        float pw = 420 * U, ph = std::min(H_ - 40 * U, 600 * U);
        float total = gw + 32 * U + 20 * U + pw;
        float x0 = (W_ - total) / 2, y0 = (H_ - ph) / 2;
        panel(x0, y0, gw + 32 * U, ph);
        text(x0 + 16 * U, y0 + 10 * U, 19 * U, "Pack", C_BRASS);
        packGrid(x0 + 16 * U, y0 + ph - 4 * (s + gap) - 3 * gap - 16 * U, s);
        static int opens = 0, lastScreen = -1;  // (the how-to line only for the first few times: v101)
        if (lastScreen != g_screen) opens++;
        lastScreen = g_screen;
        if (opens <= 3)
            wrapText(x0 + 16 * U, y0 + 44 * U, gw, 13 * U,
                     g_padActive && padConnected() ? "A picks up and puts down, X takes half or one, Y moves a stack across. The d-pad jumps between slots. B closes." : "Click to pick up and put down, right-click for half or one, shift-click to move a stack across. Esc or E closes.", C_DIM);
        float gridTop = y0 + ph - 4 * (s + gap) - 3 * gap - 16 * U;
        float armY = gridTop - s - 14 * U;  // what you wear: head, body, legs, feet
        bool armorKnown = false;  // (the armour row once you've had a piece: v101)
        for (int a = IT_ARMOR0; a < IT_LAST_ARMOR && !armorKnown; a++) armorKnown = g_known.has(a);
        if (armorKnown) {
            static const char* PART[4] = {TRN("Head"), TRN("Body"), TRN("Legs"), TRN("Feet")};
            hudText(x0 + 16 * U, armY + s * 0.3f, 14 * U, "Wearing", C_PARCH);
            for (int i = 0; i < 4; i++) {
                float ax = x0 + 90 * U + i * (s + gap);
                Slot& a = g_armor[i];
                bool o = over(ax, armY, s, s);
                slotBox(ax, armY, s, a, o);
                if (a.item < 0) hudTextC(ax + s / 2, armY + s * 0.36f, 10 * U, PART[i], C_DIM);
                if (o) g_tip = a.item >= 0 ? itemLabel(a.item) : TRF("%s: put armour for the %s here", TR(PART[i]), TR(PART[i]));
                if (o && g_click) {
                    Slot& c = PK.cursor;
                    if (c.item < 0 || (((isArmorItem(c.item) && armorPart(c.item) == i) || contentWearPart(c.item) == i) && c.count == 1)) std::swap(a, c);
                    else say("That isn't worn there.", false);
                }
            }
            char cut[64];
            snprintf(cut, sizeof cut, "-%d%% damage, +%d warmth", (int)std::round(armorCut() * 100), (int)std::round(armorWarmth()));
            hudText(x0 + 100 * U + 4 * (s + gap), armY + s * 0.3f, 13 * U, cut, C_DIM);
        }
        if (!armorKnown) armY = gridTop;
        if (armY - (y0 + 84 * U) > 196 * U) bodyPanel(x0 + 16 * U, y0 + 84 * U, gw);
        float px = x0 + gw + 52 * U;
        {
            panel(px, y0, pw, ph);
            switch (g_openBlock) {
            case B_RACK: rackPanel(px, y0, pw, s); break;
            case B_KILN: kilnPanel(px, y0, pw, s); break;
            case B_POTBENCH: benchPanel(px, y0, pw); break;
            case B_STUDY: studyPanel(px, y0, pw, ph, s); break;
            case B_PILE: pilePanel(px, y0, pw, s); break;
            case B_CAMPFIRE: firePanel(px, y0, pw, s); break;
            case B_SMELTER: smelterPanel(px, y0, pw, s); break;
            case B_ANVIL: anvilPanel(px, y0, pw, ph); break;
            default:
                if (isContainer(g_openBlock)) storePanel(px, y0, pw, s);
                else if (isContentBlock(g_openBlock)) contentPanel(px, y0, pw, ph, s);
                break;
            }
        }
        }  // (stations)
        // the stack on the cursor follows the mouse
        if (PK.cursor.item >= 0) slotBox(g_mouseX - s / 2, g_mouseY - s / 2, s, PK.cursor);
        else if (!g_tip.empty()) {
            float ts = 15 * U * g_textMul;
            float tw = textW(g_tip.c_str(), ts) + 16 * U;
            float tx = std::max(4.0f, std::min(g_mouseX + 16 * U, W_ - tw - 4));
            rect(tx, g_mouseY + 16 * U, tw, ts + 11 * U, {0.05f, 0.04f, 0.03f, 0.95f});
            text(tx + 8 * U, g_mouseY + 20 * U, ts, g_tip, C_PARCH);
        }
    }
    if (g_screen == SCR_READ) reader(W_, H_);
    if (g_screen == SCR_ENDING) endingScreen(W_, H_);
    if (g_screen == SCR_VOYAGE) voyageScreen(W_, H_);
    if (g_screen == SCR_CODEX) codexScreen(W_, H_);
    if (g_screen == SCR_MAP) mapScreen(W_, H_);
    if (g_screen == SCR_CANVAS) canvasScreen(W_, H_);
    if (g_screen == SCR_PAUSE) drawPause(W_, H_);  // (menu.cpp)
    if (g_screen == SCR_TITLE) drawTitle(W_, H_);
    g_click = g_rclick = false;
    g_wheelMenu = 0;
    padNavFrame(W_, H_);  // (pad.cpp: the d-pad jumps between what was hovered-tested this frame)
}

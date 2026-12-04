// Content art (content.h): the generic item icons (one 16x16 shape each, tinted per item), the generic block
// patterns painted into atlas tiles CONTENT_TILE0 on, and the boxes the content block forms are made of. Headless.
#include "content.h"
#include "build.h"
#include <algorithm>
#include <cmath>
#include <cstring>

TexRef contentTileRef(int tile);

// Each icon: 16 rows of 16. '.' clear; tinted by the item's colour: 'o' outline, 'd' dark, 'a' the colour, 'b' light,
// 'c' the accent (color2); fixed: 'w' white, 'k' near black, 'y' wood, 'Y' dark wood, 'g' metal grey, 'f' flame, 'r' red.
static const char* const ICON_ART[IC_COUNT][16] = {
    {"................", "................", "................", "......oooo......", "....ooaaaboo....", "...oaaaabbbao...", "..oaaaaaaabbao..", "..oadaaaaaaaao..",
     "..oaddaaaaaaao..", "..oaddaaaaadao..", "...oddaaaaddo...", "....oddddddo....", ".....oooooo.....", "................", "................", "................"},  // lump
    {"................", "................", "................", "................", "......oooooooo..", ".....obbbbbbbo..", "....obbbbbbbao..", "...oaaaaaaaadoo.",
     "..oaaaaaaaadddo.", "..oaaaaaaaaddo..", "..oddddddddo....", "...ooooooooo....", "................", "................", "................", "................"},  // ingot
    {"................", "................", "................", "................", "................", ".oooooooooooooo.", ".obbbbbbbbbbbbo.", ".oaaaaaaaaaaaao.",
     ".oaaaaaaaaaaaao.", ".oddddddddddddo.", ".oooooooooooooo.", "................", "................", "................", "................", "................"},  // bar
    {"................", "................", "................", "................", "................", "................", ".......b........", "......bab.......",
     ".....aabaa......", "....aaaaada.....", "...aaabaaadda...", "..adaaaaaaaddd..", ".oddddddddddddo.", "..oooooooooooo..", "................", "................"},  // powder heap
    {"................", "................", ".....oooooo.....", ".....oyyyyo.....", "......oooo......", ".....o....o.....", "....o.wbbb.o....", "...o.wbbbbbb.o..",
     "...oaaaaaaaao...", "...oaaaaaaaao...", "...oaaaaaaado...", "...oaaaaaaado...", "...odaaaaaddo...", "....oddddddo....", ".....oooooo.....", "................"},  // jar
    {"................", "......oooo......", "......oyyo......", "......owwo......", "......o..o......", ".....o.ww.o.....", "....o.w....o....", "....ow.aaaao....",
     "....owaaaaao....", "....oaaaaaao....", "....oaaaaado....", "....oaaaaado....", "....odaaaddo....", "....oddddddo....", ".....oooooo.....", "................"},  // bottle
    {"................", "................", "................", "................", "................", ".oooooooooooooo.", ".obbbbbbbbbbbbo.", ".oaaadaaaaadaaao.",
     ".oaaaaaaadaaaao.", ".oadaaaaaaaaado.", ".oddddddddddddo.", ".oooooooooooooo.", "................", "................", "................", "................"},  // plank
    {"................", "................", "...oooooooooo...", "..obbbbbbbbbbo..", ".obbbbbbbbbbao..", ".oooooooooooaao.", ".oaaaaaaaaaoaao.", ".oaaaaaaaaaoaao.",
     ".oaaaaaaaaaoaao.", ".oaaaaaaaaaoaao.", ".oaaaaaaaaaoado.", ".oaaaaaaaaaodo..", ".oddddddddddo...", ".oooooooooooo...", "................", "................"},  // block
    {"................", "....oooooo......", "...oggggggoo....", "...oaaaaaaaao...", "....oooooyaao...", "........oyo.oo..", ".......oyo......", "......oyo.......",
     ".....oyo........", "....oyo.........", "...oYo..........", "..oYo...........", ".oYo............", ".oo.............", "................", "................"},  // tool (a pick)
    {"................", "................", ".oooooooooooooo.", ".obbbbbbbbbbbbo.", ".oaaaaaaaaaaaao.", ".oaokkkkkkkkoao.", ".oaokwwkccckoao.", ".oaokkkkkkkkoao.",
     ".oaaaaaaaaaaaao.", ".oaafaaaaagaaao.", ".oaaaaaaaaaaaao.", ".oddddddddddddo.", ".oooooooooooooo.", "..oo........oo..", "................", "................"},  // device
    {"................", "................", "................", "........o.......", ".......oco......", "......oooo......", "....oobbbaoo....", "...obbbaaaado...",
     "..obbaaaaaaado..", "..oaaaaaaaaddo..", "..oaaaaaaadddo..", "...oaaaadddoo...", "....oodddoo.....", "......ooo.......", "................", "................"},  // food (a round fruit)
    {"................", "................", "...ooooooooooo..", "..obbbbbbbbbbo..", "..oabababababo..", "..oaaaaaaaaaao..", "..oababababado..", "..oaaaaaaaaaao..",
     "..oababababado..", "..oaaaaaaaaaao..", "..oababababado..", "..odddddddddo...", "..oooooooooo....", "................", "................", "................"},  // cloth
    {"................", "................", "................", ".....oooooo.....", "....obwbbbbo....", "...obwbbbbaao...", "..oooooooooooo..", "..obbbaaaaaddo..",
     "...obbaaaaddo...", "....obaaaddo....", ".....obaddo.....", "......oado......", ".......oo.......", "................", "................", "................"},  // gem
    {"................", "...........oo...", "..........obo...", ".........obao...", "........obao....", ".......obao.....", "......obao......", ".....obao.......",
     "....obao........", "...obao.........", "..obao..........", "..odo...........", "..oo............", "................", "................", "................"},  // rod
    {"................", "................", "....oooooooo....", "...obbbbbbbbo...", "..obaoooooodbo..", "..oao......oao..", "..obaoooooodbo..", "..oao......oao..",
     "..obaoooooodbo..", "..oao......oao..", "..obaoooooodbo..", "...oddddddddo...", "....oooooooo....", "................", "................", "................"},  // coil
    {"................", "................", "................", "..ooooooooooooo.", "..obbbbbbbbbbbo.", "..obaaaaaaaaado.", ".oooooooooooodo.", ".obbbbbbbbbbbodo",
     ".obaaaaaaaaadodo", ".obaaaaaaaaadoo.", ".obaaaaaaaaado..", ".oddddddddddddo.", ".oooooooooooooo.", "................", "................", "................"},  // sheet
    {"................", "......oooo......", "..oo.obbbao.oo..", ".obboobaaaoobao.", ".obaaaaaaaaaado.", "..oaaaoooaaado..", ".ooaaao...oaadoo", ".obaao.....oaddo",
     ".obaao.....oaddo", ".ooaaao...oaddoo", "..oaaaoooaaddo..", ".obaaaaaaaaddao.", ".obdoodaadoodao.", "..oo.oddddo.oo..", "......oooo......", "................"},  // gear
    {"................", "................", "................", "................", "oooooooooooooooo", "obbbbbbbbbbbbbbo", "oaaaaaaaaaaaaaao", "oaaaaaaaaaaaaaao",
     "oaaaaaaaaaaaaaao", "oddddddddddddddo", "oooooooooooooooo", "................", "................", "................", "................", "................"},  // pipe
    {"................", "...oooooooo.....", "..obbaabbaao....", ".obao....obao...", ".oao......oao...", ".obao....obao...", "..obaaooaabo....", "...ooaabaoo.....",
     "....obaaoo......", "...obao.........", "...oao..........", "...obao.........", "....obaao.......", ".....oooo.......", "................", "................"},  // rope (a coil)
    {"................", "......oooo......", ".....oggggo.....", "....oggggggo....", "....okwwwwko....", "....owffffwo....", "....owfbbfwo....", "....owfbbfwo....",
     "....owffffwo....", "....okwwwwko....", "....oggggggo....", "...oaaaaaaaao...", "...oddddddddo...", "....oooooooo....", "................", "................"},  // lamp
    {"................", "................", "....oooooooo....", "....oddddddo....", "....oaaaaaao....", "...obaaaaaaao...", "..obaaaaaaaaao..", "..obaaaaaaaaao..",
     "..obaaaaaaaado..", "..oaaaaaaaaado..", "..oaaaaaaaaddo..", "...oaaaaaaddo...", "....oddddddo....", ".....oooooo.....", "................", "................"},  // pot
    {"................", "................", "................", "................", "................", "................", ".oooooooooooooo.", ".ocbcbcbcbcbcbo.",
     ".obaaaaaaaaaaao.", "..obaaaaaaaado..", "...oaaaaaaado...", "....oddddddo....", ".....oooooo.....", "................", "................", "................"},  // bowl
    {"................", "................", "...........oo...", ".........oobbo..", ".......oobbbao..", ".....oobbbaaao..", "....obbbaaaado..", "...obbaaaaado...",
     "...obaaaaddo....", "..obaaaddoo.....", "..obaddoo.......", "..odoo..........", ".oo.............", "................", "................", "................"},  // leaf
    {"................", "...oooooooooo...", "...owwwwwwwwwo..", "...owkkkkkwwwo..", "...owwwwwwwwwo..", "...owkkkkkkkwo..", "...owwwwwwwwwo..", "...owkkkkkkwwo..",
     "...owwwwwwwwwo..", "...owkkkkkkkwo..", "...owwwwwwwwwo..", "...owkkkkwwwwo..", "...owwwwwwwwwo..", "...ooooooooooo..", "................", "................"},  // paper
    {"................", "................", "................", "................", "...ooooooooooo..", "..obbbbbbbbbbo..", ".obbbbbbbbbbao..", ".oooooooooooaao.",
     ".oaaaaaaaaaoado.", ".oadaaaaadaoado.", ".oaaaaaaaaaodo..", ".oddddddddddo...", ".oooooooooooo...", "................", "................", "................"},  // brick
    {"................", "................", "..oo............", ".oaboo..........", ".oaaabo.........", "..oaaabooo......", "...oaaaabbo.....", "....oodaaabo....",
     "......oddaabo...", ".......ooddabo..", ".........oodao..", "...........oo...", "................", "................", "................", "................"},  // strips
    {"................", "................", "................", "....ooo...ooo...", "...ocbbo.ocbbo..", "...oaaao.oaaao..", "...oaado.oaado..", "....ooo...ooo...",
     ".......ooo......", "......ocbbo.....", "......oaaao.....", "......oaado.....", ".......ooo......", "................", "................", "................"},  // nuts
    {"................", "...........oo...", "..........obwo..", ".........obwao..", "........obwao...", ".......obwao....", "......obwao.....", ".....obwao......",
     "....ooooo.......", "...oyyo.........", "..oyyo..........", ".oYyo...........", ".oYo............", "..o.............", "................", "................"},  // blade
    {"................", "............oo..", "...........owo..", "..........owo...", ".........owo....", "........oao.....", ".......oao......", "......oao.......",
     ".....oao........", "....oao.........", "...odo..........", "..odo...........", "..oo............", "................", "................", "................"},  // needle
    {"................", "......oooo......", ".....okkkko.....", "......oaao......", "....ooaaaaoo....", "...obbaaaaaao...", "..obaaaaaaaado..", "..obaaaaaaaado..",
     "..oaaaaaaaaado..", "..oaaaaaaaaddo..", "..oaaaaaaaaddo..", "...oaaaaaaddo...", "....oddddddo....", ".....oooooo.....", "................", "................"},  // bag
    {"................", "....oooooo......", "....obbbbo......", "....oaaaao......", "....oaaaao......", "....oaaaao......", "....oaaaao......", "....oaaaaooooo..",
     "....obbbbbbbbo..", "....oaaaaaaaao..", "....oddddddddo..", "....oo.....oo...", "....oo.....oo...", "....oo.....oo...", "....oo.....oo...", "................"},  // chair
    {"................", "................", "................", "................", ".oooooooooooooo.", ".obbbbbbbbbbbbo.", ".oaaaaaaaaaaaao.", ".oddddddddddddo.",
     ".oooooooooooooo.", "..oao......oao..", "..oao......oao..", "..oao......oao..", "..oao......oao..", "..odo......odo..", "..ooo......ooo..", "................"},  // table
    {"................", "................", ".oooooooooooooo.", ".obbbbbbbbbbbbo.", ".oaaaaaaaaaaaao.", ".oddddddddddddo.", ".oooooooooooooo.", ".oaaaaakkaaaaao.",
     ".oaaaaaaaaaaaao.", ".oooooooooooooo.", ".oaaaaakkaaaaao.", ".oaaaaaaaaaaaao.", ".oddddddddddddo.", ".oooooooooooooo.", "................", "................"},  // box (drawers)
    {"................", "..oo............", "..oYoooooooooo..", "..oYobbbbbbbbbo.", "..oYoaaaaaaaaao.", "..oYoacccccaaao.", "..oYoaaaaaaaaao.", "..oYoaaaaaaaddo.",
     "..oYoddddddddo..", "..oYooooooooo...", "..oYo...........", "..oYo...........", "..oYo...........", "..oYo...........", "..ooo...........", "................"},  // flag
    {"................", "..........oo....", ".........oko....", "........oko.....", ".......oko......", "......ooo.......", ".....obbo.......", "...oobaaaoo.....",
     "..obaaokoaao....", "..oaaokkkoaao...", "..oaaaokoaado...", "...oaaaaaado....", "....oaaaddo.....", ".....ooooo......", "................", "................"},  // instrument (a lute)
    {"................", ".....oooooo.....", "...ooyyyyyyoo...", "..oyyoooooooyo..", "..oyo..oo..oyo..", ".oyo...oo...oyo.", ".oyo...oo...oyo.", ".oyoooooooooooo.",
     ".oyoooooooooyyo.", ".oyo...oo...oyo.", ".oyo...oo...oyo.", "..oyo..oo..oyo..", "..oyyoooooooyo..", "...ooyyyyyyoo...", ".....oooooo.....", "................"},  // wheel
    {"................", "..oooooooooooo..", "..oYYYYYYYYYYo..", "..oYooooooooYo..", "..oYobbbbbbaYo..", "..oYobaaaaaaYo..", "..oYobaacaaaYo..", "..oYoaaccaaaYo..",
     "..oYoaaaaaadYo..", "..oYoaaaaaddYo..", "..oYooooooooYo..", "..oYYYYYYYYYYo..", "..oooooooooooo..", "................", "................", "................"},  // frame (a picture)
    {"................", ".......f........", "......fwf.......", "......fwf.......", ".......f........", ".......k........", "......oooo......", "......obbo......",
     "......oaao......", "......oaao......", "......oaao......", "......oaao......", "....ooaadooo....", "...okkkkkkkko...", "....oooooooo....", "................"},  // candle
    {"................", "................", "................", "......oooo......", "....oobbbboo....", "...obbaobaaao...", "..obaaoaaoaado..", "..obaoaaoaaodo..",
     "..oaaoaaoaaddo..", "...oaoaoaoddo...", "....ooooooooo...", "................", "................", "................", "................", "................"},  // shell
    {"................", "................", "................", ".......o........", "......oao.......", "......oao.......", ".....obaao......", "....obbaaao.....",
     "...obbaaaaao....", "...obaaaaado....", "...oaaaaaado....", "....oaaaddo.....", ".....ooooo......", "................", "................", "................"},  // liquid (a drop)
};

static uint8_t c8(float v) { return (uint8_t)std::max(0.0f, std::min(255.0f, v)); }
static void rgbOf(uint32_t c, float& r, float& g, float& b) { r = (float)((c >> 16) & 255); g = (float)((c >> 8) & 255); b = (float)(c & 255); }

static void paintIcon(int icon, uint32_t color, uint32_t color2, uint8_t* out) {
    float r, g, b, r2, g2, b2;
    rgbOf(color, r, g, b);
    if (color2) rgbOf(color2, r2, g2, b2); else { r2 = r * 0.55f; g2 = g * 0.55f; b2 = b * 0.55f; }
    if (icon < 0 || icon >= IC_COUNT) icon = IC_LUMP;
    for (int j = 0; j < 16; j++)
        for (int i = 0; i < 16; i++) {
            char ch = ICON_ART[icon][j][i];
            uint8_t* p = out + (j * 16 + i) * 4;
            float m = 1, R = r, G = g, B = b;
            bool on = true;
            switch (ch) {
            case 'o': m = 0.42f; break;
            case 'd': m = 0.72f; break;
            case 'a': m = 1; break;
            case 'b': R = r * 1.2f + 30; G = g * 1.2f + 30; B = b * 1.2f + 30; break;
            case 'c': R = r2; G = g2; B = b2; break;
            case 'w': R = 238; G = 236; B = 226; break;
            case 'k': R = 40; G = 34; B = 30; break;
            case 'y': R = 156; G = 110; B = 64; break;
            case 'Y': R = 104; G = 70; B = 40; break;
            case 'g': R = 150; G = 150; B = 156; break;
            case 'f': R = 252; G = 184; B = 64; break;
            case 'r': R = 192; G = 52; B = 40; break;
            default: on = false; break;
            }
            if (!on) { p[0] = p[1] = p[2] = p[3] = 0; continue; }
            p[0] = c8(R * m); p[1] = c8(G * m); p[2] = c8(B * m); p[3] = 255;
        }
}

// ---------------- block patterns ----------------
static uint32_t hash3(int a, int b, int c) {
    uint32_t h = (uint32_t)a * 73856093u ^ (uint32_t)b * 19349663u ^ (uint32_t)c * 83492791u;
    h ^= h >> 13; h *= 0x5bd1e995u; h ^= h >> 15;
    return h;
}
static void paintPattern(int pat, uint32_t color, uint8_t* out) {
    float r, g, b;
    rgbOf(color, r, g, b);
    for (int y = 0; y < 16; y++)
        for (int x = 0; x < 16; x++) {
            float n = (hash3(x, y, pat * 31 + (int)(color & 255)) & 255) / 255.0f;  // 0..1 noise
            float m = 0.92f + 0.16f * n;
            float a = 255;
            switch (pat) {
            case CT_PLANKS: m = (y % 4 == 3) ? 0.62f : 0.9f + 0.12f * n + ((x + (y / 4) * 5) % 16 == 0 ? -0.25f : 0); break;
            case CT_BRICK: { bool mortar = y % 4 == 3 || (x + ((y / 4) % 2) * 4) % 8 == 7; m = mortar ? 0.0f : 0.85f + 0.2f * n; if (mortar) { r = r; } break; }
            case CT_SMOOTH: m = (x == 0 || y == 0) ? 1.12f : (x == 15 || y == 15) ? 0.75f : 0.97f + 0.05f * n; break;
            case CT_TILES: m = (x % 8 == 7 || y % 8 == 7) ? 0.55f : (x % 8 == 0 || y % 8 == 0) ? 1.15f : 0.95f + 0.08f * n; break;
            case CT_METAL: m = (x == 0 || y == 0) ? 1.25f : (x == 15 || y == 15) ? 0.6f : ((x == 3 || x == 12) && (y == 3 || y == 12)) ? 0.55f : 0.95f + 0.06f * n + 0.08f * ((x + y) % 7 == 0); break;
            case CT_CRATE: m = (x < 2 || x > 13 || y < 2 || y > 13) ? 0.72f : (x == y || x == 15 - y) ? 0.78f : (y % 4 == 3 ? 0.8f : 0.95f + 0.1f * n); break;
            case CT_WEAVE: m = (((x / 2) + (y / 2)) % 2 == 0) ? (x % 2 ? 0.85f : 1.05f) : (y % 2 ? 0.82f : 1.02f); m += 0.06f * n; break;
            case CT_GLASS: m = (x == 0 || y == 0 || x == 15 || y == 15) ? 0.7f : ((x - y == 3 || x - y == 4) && x < 12) ? 1.4f : 1.1f; a = (x == 0 || y == 0 || x == 15 || y == 15 || ((x - y == 3 || x - y == 4) && x < 12)) ? 255 : 0; break;
            case CT_MACHINE: m = (x == 0 || y == 0) ? 1.2f : (x == 15 || y == 15) ? 0.6f : (x > 3 && x < 12 && y > 3 && y < 12) ? ((x > 4 && x < 11 && y > 4 && y < 11) ? 0.35f : 0.7f) : 0.95f + 0.05f * n; break;
            case CT_LAMP: { float d = std::hypot(x - 7.5f, y - 7.5f); m = d < 4 ? 1.55f : d < 6 ? 1.25f : (x == 0 || y == 0 || x == 15 || y == 15) ? 0.5f : 0.9f; break; }
            case CT_CLOTH: m = 0.9f + 0.1f * n + ((x + y) % 4 == 0 ? 0.08f : 0) - ((x - y + 16) % 4 == 0 ? 0.06f : 0); break;
            case CT_ROUGH: m = 0.75f + 0.45f * n * n; break;
            case CT_LOGS: { float d = std::hypot((x % 8) - 3.5f, (y % 8) - 3.5f); m = d > 3.6f ? 0.45f : (int)(d * 1.5f) % 2 ? 0.85f : 1.05f; break; }
            case CT_SHELF: m = (y % 8 == 7 || y % 8 == 0) ? 0.95f : (x == 0 || x == 15) ? 0.7f : 0.0f; if (m == 0.0f) { float k = (float)(hash3(x / 3, y / 8, 7) & 3); r = 120 + 40 * k; g = 60 + 20 * k; b = 50 + 10 * k; m = (x % 3 == 2) ? 0.5f : 0.9f; } break;
            case CT_PANEL: m = (x == 0 || y == 0 || x == 15 || y == 15) ? 0.6f : (x == 1 || y == 1) ? 1.15f : 0.97f + 0.04f * n; break;
            case CT_GRID: m = (x % 4 == 0 || y % 4 == 0) ? 0.55f : 1.0f; a = (x % 4 == 0 || y % 4 == 0) ? 255 : 0; break;
            case CT_SPECKLE: m = (n > 0.85f) ? 0.55f : (n < 0.12f) ? 1.3f : 1.0f; break;
            default: break;
            }
            uint8_t* p = out + (y * 16 + x) * 4;
            if (pat == CT_BRICK && m == 0.0f) { p[0] = 170; p[1] = 164; p[2] = 150; p[3] = 255; continue; }
            p[0] = c8(r * m); p[1] = c8(g * m); p[2] = c8(b * m); p[3] = (uint8_t)a;
            if (pat == CT_SHELF) rgbOf(color, r, g, b);
        }
}
void contentTilePixels(int tile, uint8_t* out) {
    TexRef t = contentTileRef(tile);
    if (!t) { memset(out, 0, 16 * 16 * 4); return; }
    paintPattern((int)((t >> 24) & 0x7F), t & 0xFFFFFF, out);
}

void contentIconPixels(int item, uint8_t* out) {
    const CItem* c = contentItem(item);
    if (!c) { memset(out, 0, 16 * 16 * 4); return; }
    if (c->icon == IC_BLOCK && c->block >= 0) {
        const CBlock* b = contentBlockDef(c->block);
        if (b && b->side >= 0x10000) {  // a painted pattern: the tile itself, inset with an outline
            uint8_t t[16 * 16 * 4];
            paintPattern((int)((b->side >> 24) & 0x7F), b->side & 0xFFFFFF, t);
            for (int j = 0; j < 16; j++)
                for (int i = 0; i < 16; i++) {
                    uint8_t* p = out + (j * 16 + i) * 4;
                    if (i < 1 || i > 14 || j < 1 || j > 14) { p[0] = p[1] = p[2] = p[3] = 0; continue; }
                    bool edge = i == 1 || i == 14 || j == 1 || j == 14;
                    const uint8_t* q = t + (j * 16 + i) * 4;
                    p[0] = edge ? q[0] / 2 : q[0]; p[1] = edge ? q[1] / 2 : q[1]; p[2] = edge ? q[2] / 2 : q[2]; p[3] = 255;
                }
            return;
        }
        uint32_t col = c->color;
        if (b && c->color == 0x808080) col = b->form == CF_CUBE ? 0x9a8a70 : 0x9a7048;
        int ic = !b ? IC_BLOCK : b->form == CF_CHAIR ? IC_CHAIR : b->form == CF_TABLE ? IC_TABLE : (b->form == CF_BOX || b->form == CF_TALL) ? IC_BOX :
                 b->form == CF_PANEL ? IC_FRAME : b->form == CF_SMALL && b->emit ? IC_LAMP : b->form == CF_SMALL ? IC_POT : b->form == CF_CARPET ? IC_CLOTH : IC_BLOCK;
        paintIcon(ic, col, c->color2, out);
        return;
    }
    paintIcon(c->icon, c->color, c->color2, out);
}

// ---------------- boxes of the forms ----------------
int contentPartBoxes(BlockId b, bool collide, PBox* out) {
    const CBlock* d = contentBlockDef(b);
    if (!d) return 0;
    const BlockDef& bd = BLOCKS[b];
    int tt = bd.top, ts = bd.side;
    int n = 0;
    const float S = 1.0f / 16;
    auto put = [&](float x0, float y0, float z0, float x1, float y1, float z1) { out[n++] = PBox{x0 * S, y0 * S, z0 * S, x1 * S, y1 * S, z1 * S, tt, ts}; };
    switch (d->form) {
    case CF_SLAB: put(0, 0, 0, 16, 8, 16); break;
    case CF_CARPET: if (!collide) put(0, 0, 0, 16, 1, 16); break;
    case CF_TABLE:
        if (collide) { put(0, 0, 0, 16, 14, 16); break; }
        put(0, 13, 0, 16, 15, 16); put(1, 0, 1, 3, 13, 3); put(13, 0, 1, 15, 13, 3); put(1, 0, 13, 3, 13, 15); put(13, 0, 13, 15, 13, 15);
        break;
    case CF_CHAIR:
        if (collide) { put(2, 0, 2, 14, 9, 14); break; }
        put(2, 7, 2, 14, 9, 14); put(2, 9, 12, 14, 16, 14);
        put(3, 0, 3, 5, 7, 5); put(11, 0, 3, 13, 7, 5); put(3, 0, 11, 5, 7, 13); put(11, 0, 11, 13, 7, 13);
        break;
    case CF_BOX: put(1, 0, 1, 15, 14, 15); break;
    case CF_SMALL:
        if (collide) { put(4, 0, 4, 12, 10, 12); break; }
        put(5, 0, 5, 11, 2, 11); put(6, 2, 6, 10, 9, 10); put(5, 9, 5, 11, 10, 11);
        break;
    case CF_POST:
        put(6, 0, 6, 10, 16, 10);
        if (!collide) put(4, 0, 4, 12, 2, 12);
        break;
    case CF_PANEL: put(1, 0, 7, 15, 16, 9); break;
    case CF_STATION:
        if (collide) { put(0, 0, 0, 16, 16, 16); break; }
        put(1, 0, 1, 15, 12, 15); put(0, 12, 0, 16, 16, 16);
        break;
    case CF_TALL: put(0, 0, 1, 16, 16, 15); break;
    default: put(0, 0, 0, 16, 16, 16); break;
    }
    return n;
}

// The painted tiles into the atlas (atlas.cpp): px is 256 wide, rows tall, colours halved like the generated ones.
void contentPaintAtlas(uint8_t* px, int rows) {
    contentInit();
    uint8_t t[16 * 16 * 4];
    for (int k = 0; k < contentTilesUsed(); k++) {
        int tile = CONTENT_TILE0 + k;
        if ((tile / 16) * 16 + 16 > rows) break;
        contentTilePixels(tile, t);
        for (int j = 0; j < 16; j++)
            for (int i = 0; i < 16; i++) {
                const uint8_t* q = t + (j * 16 + i) * 4;
                uint8_t* p = px + ((size_t)((tile / 16) * 16 + j) * 256 + (tile % 16) * 16 + i) * 4;
                if (q[3] < 128) { p[0] = p[1] = p[2] = p[3] = 0; continue; }
                p[0] = q[0] / 2; p[1] = q[1] / 2; p[2] = q[2] / 2; p[3] = 255;
            }
    }
}

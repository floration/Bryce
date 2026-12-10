// Content art (content.h): the generic item icons (one 16x16 shape each, tinted per item), the generic block
// patterns painted into atlas tiles CONTENT_TILE0 on, and the boxes the content block forms are made of. Headless.
#include "content.h"
#include "build.h"
#include "content_patterns.h"
#include <algorithm>
#include <cmath>
#include <cstring>
#include <string>
#include <unordered_map>
#include <vector>

TexRef contentTileRef(int tile);
static_assert(sizeof(CT_ART) / sizeof(CT_ART[0]) == CT_COUNT, "tools/patterns16.py ORDER must match enum CTex");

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
// Each pattern is 16x16 art (tools/patterns16.py -> content_patterns.h): shade codes tinted with the block's colour.
static void tintCode(char ch, float r, float g, float b, uint8_t* p) {
    static const float MUL[5] = {0.62f, 0.78f, 0.90f, 1.0f, 1.12f};
    float R = r, G = g, B = b;
    p[3] = 255;
    switch (ch) {
    case '0': case '1': case '2': case '3': case '4': {
        float m = MUL[ch - '0'], lift = std::max(0.0f, m - 1) * 70;
        R = r * m + lift; G = g * m + lift; B = b * m + lift; break;
    }
    case 'k': R = r * 0.34f; G = g * 0.34f; B = b * 0.34f; break;
    case 'w': R = r * 1.15f + 60; G = g * 1.15f + 60; B = b * 1.15f + 60; break;
    case 'g': R = 255; G = 236; B = 170; break;
    case 'm': R = 172; G = 166; B = 152; break;
    case 'n': R = 150; G = 144; B = 132; break;
    case 'r': R = 150; G = 52; B = 42; break;
    case 'R': R = 112; G = 38; B = 32; break;
    case 'b': R = 52; G = 76; B = 140; break;
    case 'B': R = 38; G = 56; B = 104; break;
    case 'e': R = 56; G = 112; B = 66; break;
    case 'E': R = 40; G = 82; B = 48; break;
    case 'y': R = 184; G = 146; B = 64; break;
    case 'Y': R = 140; G = 108; B = 44; break;
    case 'p': R = 226; G = 216; B = 190; break;
    default: p[0] = p[1] = p[2] = p[3] = 0; return;
    }
    p[0] = c8(R); p[1] = c8(G); p[2] = c8(B);
}
static void paintPattern(int pat, uint32_t color, uint8_t* out) {
    float r, g, b;
    rgbOf(color, r, g, b);
    if (pat < 0 || pat >= CT_COUNT) pat = CT_PLAIN;
    for (int y = 0; y < 16; y++)
        for (int x = 0; x < 16; x++) tintCode(CT_ART[pat][y][x], r, g, b, out + (y * 16 + x) * 4);
}
void contentTilePixels(int tile, uint8_t* out) {
    TexRef t = contentTileRef(tile);
    if (!t) { memset(out, 0, 16 * 16 * 4); return; }
    paintPattern((int)((t >> 24) & 0x7F), t & 0xFFFFFF, out);
}

static void baseIconPixels(int item, uint8_t* out, int iconOver) {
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
        paintIcon(iconOver >= 0 ? iconOver : ic, col, c->color2, out);
        return;
    }
    paintIcon(iconOver >= 0 ? iconOver : c->icon, c->color, c->color2, out);
}


// ---------------- telling icons apart (v128) ----------------
// Many items share a shape and the default tint, so the recipe book showed rows of identical icons. Items whose
// icon would match another's get a shape their name suggests (a lamp, a wheel, a pipe ...); those still alike are
// recoloured, each a step round the colour wheel, and from the fourth on also marked with a small corner dot.
static bool drawnAsTile(const CItem* c) {  // (ui.cpp draws these from the block's own texture)
    if (!c || c->icon != IC_BLOCK) return false;
    const CBlock* b = contentBlockDef(c->block);
    return b && b->side < 0x10000 && (b->form == CF_CUBE || b->form == CF_SLAB);
}
static int iconFromName(const char* name) {
    std::string n = std::string(" ") + (name ? name : "") + " ";
    for (auto& ch : n) ch = (char)tolower((unsigned char)ch);
    static const struct { const char* words; int icon; } MAP[] = {
        {"candle", IC_CANDLE},
        {"lamp|lantern|light|sconce|brazier|chandelier|torch|beacon|bulb|neon|led ", IC_LAMP},
        {"pipe|gutter|cable|channel|headrace|aqueduct|sewer|duct|hose|chimney", IC_PIPE},
        {"wheel|loom|gin |winch|capstan|pulley|crane|car |bike|lorry|bus |cart|wagon|plane|copter|snowmobile|hovercraft|harvester|tractor|train|tram", IC_WHEEL},
        {"engine|motor|pump|lathe|turbine|generator|dynamo|gearbox|mill|press|hammer|drill|saw|mixer|crusher|trommel|excavator|elevator|escalator", IC_GEAR},
        {"chest|crate|bin |box|cabinet|drawers|wardrobe|case|locker|safe|bay |icebox|fridge|refrigerator|freezer", IC_BOX},
        {"barrel|sack|basket|bag|pouch|bale", IC_BAG},
        {"table|desk|bench|counter|workshop|tableware", IC_TABLE},
        {"chair|stool|seat|sofa|throne|swing", IC_CHAIR},
        {"rug|mat |carpet|blanket|hammock|tent|awning|curtain|scarf|tapestry", IC_CLOTH},
        {"flag|sign|banner|kite|poster", IC_FLAG},
        {"bell|chime|drum|flute|horn|organ|piano|harp|music|radio|telephone|whistle|speaker|gramophone", IC_INSTRUMENT},
        {"vase|jar|crock|urn|cauldron|kettle|pot |planter|still|bath|sink|tub|copper |boiler|tank|vat|cistern", IC_POT},
        {"bottle|flask|perfume|potion", IC_BOTTLE},
        {"road|path|highway|deck|paving|wall|brick|arch|tile|kiln|oven|furnace|forge|hearth|smelter|bloomery|converter|dam|levee|terrace|well|quarry", IC_BRICK},
        {"frame|rack|scaffold|trellis|fence|palisade|hurdle|cage|bars|grate|ladder|shelf|stand|bridge|pole|mast|tower|trap|net ", IC_FRAME},
        {"tree|hedge|garden|plant|flower|topiary|bed |pond|hatchery|greenhouse|seed|herb|compost|mushroom", IC_LEAF},
        {"clock|scale|barometer|compass|telescope|scope|meter|gauge|graph|thermostat|computer|display|projector|signal|network|beacon|wireless|radar|camera|screen", IC_DEVICE},
        {"bowl|tableware|plate", IC_BOWL},
        {"book|paper|map|chart|calendar|archive|press ", IC_PAPER},
        {"gem|crystal|jewel|pearl", IC_GEM},
    };
    for (auto& m : MAP) {
        std::string w = m.words;
        size_t p = 0;
        while (p <= w.size()) {
            size_t e = w.find('|', p);
            if (e == std::string::npos) e = w.size();
            std::string word = w.substr(p, e - p);
            if (!word.empty() && n.find(word) != std::string::npos) return m.icon;
            p = e + 1;
        }
    }
    return -1;
}
struct IconVar { int8_t icon = -1; int16_t step = 0; };
static IconVar s_var[CONTENT_ITEM_END - CONTENT_ITEM0];
static uint64_t pixHash(const uint8_t* px) {
    uint64_t h = 1469598103934665603ull;
    for (int i = 0; i < 16 * 16 * 4; i++) { h ^= px[i]; h *= 1099511628211ull; }
    return h;
}
static void varyColour(uint8_t* out, int step) {
    // hue turned by the golden angle per step (greys first given some colour), lightness stepping up and down
    float turn = std::fmod(step * 137.508f, 360.0f);
    float light = 1.0f + ((step % 3) - 1) * 0.12f;
    for (int i = 0; i < 256; i++) {
        uint8_t* p = out + i * 4;
        if (!p[3]) continue;
        float r = p[0] / 255.0f, g = p[1] / 255.0f, b = p[2] / 255.0f;
        float mx = std::max(r, std::max(g, b)), mn = std::min(r, std::min(g, b)), d = mx - mn;
        float h = 0, sat = mx > 0 ? d / mx : 0, v = mx;
        if (d > 1e-5f) h = mx == r ? 60 * std::fmod((g - b) / d, 6.0f) : mx == g ? 60 * ((b - r) / d + 2) : 60 * ((r - g) / d + 4);
        if (v < 0.22f || (v > 0.9f && sat < 0.08f)) continue;  // (outlines and white highlights stay)
        if (sat < 0.15f) { sat = 0.42f; h = turn; } else h = std::fmod(h + turn + 360.0f, 360.0f);
        v = std::min(1.0f, v * light);
        float c = v * sat, x = c * (1 - std::fabs(std::fmod(h / 60.0f, 2.0f) - 1)), m = v - c;
        float R, G, B;
        if (h < 60) { R = c; G = x; B = 0; } else if (h < 120) { R = x; G = c; B = 0; } else if (h < 180) { R = 0; G = c; B = x; }
        else if (h < 240) { R = 0; G = x; B = c; } else if (h < 300) { R = x; G = 0; B = c; } else { R = c; G = 0; B = x; }
        p[0] = c8((R + m) * 255); p[1] = c8((G + m) * 255); p[2] = c8((B + m) * 255);
    }
    if (step >= 3) {  // a dot in one of the corners, light ringed with dark
        int k = (step - 3) % 4, cx = (k & 1) ? 12 : 1, cy = (k & 2) ? 12 : 1;
        for (int j = 0; j < 3; j++)
            for (int i = 0; i < 3; i++) {
                uint8_t* p = out + ((cy + j) * 16 + cx + i) * 4;
                bool mid = i == 1 && j == 1;
                p[0] = mid ? 250 : 30; p[1] = mid ? 240 : 26; p[2] = mid ? 210 : 22; p[3] = 255;
            }
    }
}
static void buildIconVariants() {
    static bool done = false;
    if (done) return;
    done = true;
    std::vector<uint8_t> px(16 * 16 * 4);
    auto groups = [&](std::unordered_map<uint64_t, std::vector<int>>& g) {
        g.clear();
        for (int id = CONTENT_ITEM0; id < CONTENT_ITEM_END; id++) {
            const CItem* c = contentItem(id);
            if (!c || drawnAsTile(c)) continue;
            baseIconPixels(id, px.data(), s_var[id - CONTENT_ITEM0].icon);
            g[pixHash(px.data())].push_back(id);
        }
    };
    std::unordered_map<uint64_t, std::vector<int>> g;
    groups(g);
    for (auto& kv : g) {
        if (kv.second.size() < 2) continue;
        for (int id : kv.second) {
            int ic = iconFromName(contentItem(id)->name);
            if (ic >= 0 && ic != contentItem(id)->icon) s_var[id - CONTENT_ITEM0].icon = (int8_t)ic;
        }
    }
    groups(g);
    for (auto& kv : g) {
        std::vector<int>& v = kv.second;
        std::sort(v.begin(), v.end());
        for (size_t k = 1; k < v.size(); k++) s_var[v[k] - CONTENT_ITEM0].step = (int16_t)k;
    }
}
void contentIconPixels(int item, uint8_t* out) {
    buildIconVariants();
    const IconVar& v = isContentItem(item) ? s_var[item - CONTENT_ITEM0] : IconVar{};
    baseIconPixels(item, out, v.icon);
    if (v.step) varyColour(out, v.step);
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

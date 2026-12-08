// The characters both screen fonts carry (the Consolas one drawn at start-up, vkr.cpp, and the HUD font,
// hudfont_data.h), so text in other languages can be shown: ASCII, Latin-1 and Latin Extended-A (Western, Central
// and Eastern European letters), Cyrillic, and a few typographic marks. Text is UTF-8; a byte that isn't valid UTF-8
// is read as Latin-1. tools/hudfont.py writes the HUD font in this same order: change both together.
#pragma once
#include <cstdint>

// glyph index:   0..95   code points 32..127 (127 is the degree sign, as before)
//               96..319  U+00A0..U+017F
//              320..415  U+0400..U+045F
//              416..     GLYPH_EXTRA below
static const uint32_t GLYPH_EXTRA[] = {0x2018, 0x2019, 0x201C, 0x201D, 0x2013, 0x2014, 0x2026, 0x20AC, 0x2022};
constexpr int GLYPH_N = 416 + (int)(sizeof GLYPH_EXTRA / sizeof GLYPH_EXTRA[0]);

// The glyph for a code point ('?' when the fonts don't have it).
inline int glyphIndex(uint32_t cp) {
    if (cp >= 32 && cp <= 127) return (int)cp - 32;
    if (cp >= 0xA0 && cp <= 0x17F) return 96 + (int)(cp - 0xA0);
    if (cp >= 0x400 && cp <= 0x45F) return 320 + (int)(cp - 0x400);
    for (int i = 0; i < GLYPH_N - 416; i++) if (GLYPH_EXTRA[i] == cp) return 416 + i;
    return '?' - 32;
}
// The code point a glyph shows (for drawing the fonts).
inline uint32_t glyphCode(int i) {
    if (i < 96) return 32 + i;
    if (i < 320) return 0xA0 + (i - 96);
    if (i < 416) return 0x400 + (i - 320);
    return GLYPH_EXTRA[i - 416];
}
// Reads one code point from UTF-8 text and moves p past it (a stray byte counts as Latin-1).
inline uint32_t utf8Next(const char*& p) {
    const unsigned char* s = (const unsigned char*)p;
    uint32_t c = s[0];
    if (c < 0x80) { p++; return c; }
    int n = (c & 0xE0) == 0xC0 ? 1 : (c & 0xF0) == 0xE0 ? 2 : (c & 0xF8) == 0xF0 ? 3 : 0;
    if (n == 0) { p++; return c; }
    uint32_t v = c & (0x3F >> n);
    for (int k = 1; k <= n; k++) {
        if ((s[k] & 0xC0) != 0x80) { p++; return c; }
        v = (v << 6) | (s[k] & 0x3F);
    }
    p += n + 1;
    return v;
}
// How many characters (not bytes) a UTF-8 string holds.
inline int utf8Len(const char* p) { int n = 0; while (*p) { utf8Next(p); n++; } return n; }

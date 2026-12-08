# The tech tree's generic block patterns (src/content.h CT_*), drawn as 16x16 art under the base-set rules: soft
# clustered grain in five shades, lit top-left, no flat 3x3 patches, seamless. Each pattern is a map of shade codes
# that src/content_art.cpp tints with the block's colour at start-up, so one drawing serves every block that uses it.
# Run: python tools/patterns16.py [preview.png]  -> writes src/content_patterns.h
#
# Codes: '0'-'4' the block's colour, dark..light; 'k' near black of the colour (vents, deep gaps); 'w' a glint (the colour
# lifted toward white); 'g' lamp glow (bright, warm); '.' clear (glass, grates); 'm' 'n' mortar (light, dark);
# 'r' 'b' 'e' 'y' 'p' book spines (red, blue, green, ochre) and page edges (shelves).
import os, sys
import numpy as np
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from art16 import N, break_flat, shade_idx
from trees16 import anoise
import zlib

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
ORDER = ['PLAIN', 'PLANKS', 'BRICK', 'SMOOTH', 'TILES', 'METAL', 'CRATE', 'WEAVE', 'GLASS', 'MACHINE',
         'LAMP', 'CLOTH', 'ROUGH', 'LOGS', 'SHELF', 'PANEL', 'GRID', 'SPECKLE']


def R(name): return np.random.default_rng(zlib.crc32(('CT_' + name).encode()))
def grain(rng, specs=((4, 4, .5), (8, 8, .3), (16, 16, .2)), split=(.08, .24, .36, .23, .09)):
    return break_flat(shade_idx(anoise(rng, list(specs)), np.cumsum(split)), rng)
def soft(rng, specs=((4, 4, .5), (8, 8, .3), (16, 16, .2))):
    """Low-contrast grain: shades 1..3 with a little 0 and 4."""
    return grain(rng, specs, (.03, .22, .50, .22, .03))


def to_chars(I):
    return [''.join(str(v) if isinstance(v, (int, np.integer)) else v for v in row) for row in I]


def C(I):
    """int array -> list of lists of chars (so specials can be written in)."""
    return [[str(int(v)) for v in row] for row in I]


def plain():
    return C(soft(R('PLAIN')))


def planks():
    rng = R('PLANKS'); I = np.zeros((N, N), int)
    for b in range(4):
        g = grain(np.random.default_rng(100 + b), ((2, 8, .55), (4, 16, .3), (16, 16, .15)), (.04, .22, .46, .22, .06)).T
        I[b * 4:b * 4 + 4] = np.clip(g[b * 4:b * 4 + 4], 1, 3)
        I[b * 4] = np.maximum(I[b * 4], 3)
        I[b * 4 + 3] = 0
        j = (b * 7 + 3) % N
        I[b * 4:b * 4 + 3, j] = 1; I[b * 4:b * 4 + 3, (j + 1) % N] = np.maximum(I[b * 4:b * 4 + 3, (j + 1) % N], 3)
        I[b * 4 + 1, (j + 4) % N] = 1  # a knot
    return C(I)


def brick():
    rng = R('BRICK'); g = soft(rng); I = C(g)
    for row in range(4):
        tone = int(rng.integers(-1, 2, 2).sum() > 0)
        for x in range(N):
            for dy in range(4):
                y = row * 4 + dy
                xo = (x + (row % 2) * 4) % 8
                if dy == 3 or xo == 7:
                    I[y][x] = 'm' if (x * 3 + y) % 5 else 'n'
                    continue
                v = g[y, x] + tone * (1 if (x // 8 + row) % 2 else -1) * (rng.random() < .5)
                if dy == 0 or xo == 0: v += 1
                if dy == 2 or xo == 6: v -= 1
                I[y][x] = str(int(np.clip(v, 0, 4)))
    return I


def smooth():
    I = soft(R('SMOOTH'), ((8, 8, .5), (16, 16, .5)))
    I[0, :] = 4; I[:, 0] = np.maximum(I[:, 0], 3); I[N - 1, :] = 0; I[:, N - 1] = np.minimum(I[:, N - 1], 1)
    I[0, N - 1] = 2; I[N - 1, 0] = 1
    return C(I)


def tiles():
    rng = R('TILES'); g = soft(rng, ((8, 8, .5), (16, 16, .5)))
    I = g.copy()
    for ty in range(2):
        for tx in range(2):
            d = int(rng.integers(-1, 2))
            I[ty * 8:ty * 8 + 8, tx * 8:tx * 8 + 8] = np.clip(g[ty * 8:ty * 8 + 8, tx * 8:tx * 8 + 8] + d, 1, 3)
    for k in range(N):
        for a in (0, 8):
            I[a, k] = 4 if k % 8 not in (7,) else 2
            I[k, a] = 4 if k % 8 not in (7,) else 2
        for a in (7, 15):
            I[a, k] = 0; I[k, a] = 0
    return C(I)


def metal():
    rng = R('METAL')
    I = grain(rng, ((1, 8, .45), (2, 16, .35), (16, 16, .2)), (.0, .2, .55, .25, .0)).copy()  # brushed, horizontal
    I[0, :] = 4; I[:, 0] = 4; I[N - 1, :] = 0; I[:, N - 1] = 0; I[1, 1:N - 1] = np.maximum(I[1, 1:N - 1], 3)
    I[N - 2, 1:N - 1] = np.minimum(I[N - 2, 1:N - 1], 1)
    out = C(I)
    for x, y in ((2, 2), (12, 2), (2, 12), (12, 12)):  # rivets: lit top-left, shadow bottom-right
        out[y][x] = 'w'; out[y][x + 1] = '3'; out[y + 1][x] = '3'; out[y + 1][x + 1] = '1'
    out[0][0] = 'w'
    return out


def crate():
    rng = R('CRATE')
    g = grain(rng, ((2, 8, .55), (4, 16, .3), (16, 16, .15)), (.04, .22, .46, .22, .06)).T
    I = np.clip(g, 1, 3).copy()
    for b in range(2, 14, 4): I[b + 3 if b + 3 < 14 else 13, :] = 1  # board seams
    for k in range(N):  # frame
        for e in (0, 1, 14, 15):
            I[e, k] = I[k, e] = 2
    I[0, :] = 3; I[:, 0] = 3; I[1, 1:15] = 2; I[15, :] = 0; I[:, 15] = 0; I[14, 1:15] = 1; I[1:15, 14] = 1; I[1:15, 1] = 3
    for k in range(2, 14):  # diagonal brace, lit along its top
        I[k, k] = 3; I[k, k + 1 if k + 1 < 14 else k] = 2; I[(k + 1), k] = 1 if k + 1 < 14 else I[k + 1, k]
    out = C(I)
    for x, y in ((1, 1), (14, 1), (1, 14), (14, 14), (7, 1), (7, 14)): out[y][x] = 'k' if (x, y) != (1, 1) else '1'
    return out


def weave():
    rng = R('WEAVE'); n = soft(rng); I = np.zeros((N, N), int)
    for y in range(N):
        for x in range(N):
            cx, cy = x // 4, y // 4; u, v = x % 4, y % 4
            if (cx + cy) % 2 == 0:  # horizontal strands: two per cell
                s = v % 2; I[y, x] = 3 if s == 0 else 2
                if u == 3: I[y, x] = 1
                if u == 0: I[y, x] = I[y, x] + 1 if s == 0 else I[y, x]
            else:  # vertical strands
                s = u % 2; I[y, x] = 3 if s == 0 else 2
                if v == 3: I[y, x] = 1
                if v == 0 and s == 0: I[y, x] = 4
            I[y, x] = np.clip(I[y, x] + (1 if n[y, x] == 4 else -1 if n[y, x] == 0 else 0), 0, 4)
    return C(I)


def glass():
    out = [['.'] * N for _ in range(N)]
    for k in range(N):
        out[0][k] = '3'; out[k][0] = '3'; out[N - 1][k] = '1'; out[k][N - 1] = '1'
    out[0][0] = '4'; out[N - 1][N - 1] = '0'
    for k in range(3, 10):  # two glints
        out[k][13 - k] = 'w'
        if k < 8: out[k + 3][13 - k] = '4'
    return out


def machine():
    rng = R('MACHINE'); I = soft(rng, ((8, 8, .5), (16, 16, .5)))
    I[0, :] = 4; I[:, 0] = 4; I[N - 1, :] = 0; I[:, N - 1] = 0
    out = C(I)
    for y in range(4, 12):  # recessed vent: rim dark top-left (inset), lit bottom-right, slats inside
        for x in range(4, 12):
            if y == 4 or x == 4: out[y][x] = '0'
            elif y == 11 or x == 11: out[y][x] = '4'
            else: out[y][x] = 'k' if (y - 5) % 2 == 0 else ('1' if x > 5 else '2')
    for x, y in ((1, 1), (13, 1), (1, 13), (13, 13)):
        out[y][x] = 'w'; out[y][x + 1] = '2'; out[y + 1][x] = '2'; out[y + 1][x + 1] = '0'
    out[2][7] = out[2][8] = 'g'  # a small indicator
    return out


def lamp():
    out = [['2'] * N for _ in range(N)]
    for y in range(N):
        for x in range(N):
            d = np.hypot(x - 7.5, y - 7.5)
            out[y][x] = 'g' if d < 3.2 else 'w' if d < 4.6 else '4' if d < 5.8 else '3' if d < 6.8 else '2'
    for k in range(N):  # frame and the cross of the panes
        out[0][k] = '1'; out[k][0] = '1'; out[N - 1][k] = '0'; out[k][N - 1] = '0'
        if 1 <= k <= 14:
            out[1][k] = '3'; out[k][1] = '3'
    for k in range(2, 14):
        if out[k][7] != 'g': out[k][7] = '1'
        if out[7][k] != 'g': out[7][k] = '1'
    return out


def cloth():
    rng = R('CLOTH'); n = anoise(rng, [(4, 2, .5), (8, 4, .3), (16, 16, .2)])
    I = np.zeros((N, N), int)
    for y in range(N):
        for x in range(N):
            tw = (x + y) % 4  # twill diagonals
            v = 2 + (1 if tw == 0 else -1 if tw == 2 else 0)
            v += 1 if n[y, x] > .82 else -1 if n[y, x] < .14 else 0
            I[y, x] = np.clip(v, 0, 4)
    return C(I)


def rough():
    rng = R('ROUGH'); I = grain(rng, ((4, 4, .6), (8, 8, .4)), (.10, .24, .32, .22, .12))
    out = C(I)
    from art16 import _spaced
    for x, y in _spaced(rng, 6, 4.5):  # chisel pits
        out[y][x] = 'k'; out[(y + 1) % N][x] = '4'; out[y][(x + 1) % N] = '1'
    return out


def logs():
    rng = R('LOGS'); n = soft(rng)
    out = [['k'] * N for _ in range(N)]
    for cy in (0, 8):
        for cx in (0, 8):
            for y in range(8):
                for x in range(8):
                    d = np.hypot(x - 3.5, y - 3.5)
                    if d > 3.9: continue
                    if d > 3.0: v = 1 if (x + y) > 7 else 2  # bark rim, lit top-left
                    else: v = [3, 4, 3, 2][int(d * 1.3) % 4]
                    if d < .8: v = 2
                    if n[cy + y, cx + x] == 0: v = max(v - 1, 0)
                    out[cy + y][cx + x] = str(v)
    return out


def shelf():
    rng = R('SHELF'); out = [['2'] * N for _ in range(N)]
    for x in range(N):
        out[0][x] = '4'; out[1][x] = '2'; out[7][x] = '1'; out[8][x] = '4'; out[9][x] = '2'; out[15][x] = '0'
    for y in range(N):
        out[y][0] = '3' if out[y][0] not in '01' else out[y][0]; out[y][15] = '1'
    for s in (2, 10):  # two rows of books, 5 rows tall
        x = 1
        while x < 15:
            w = int(rng.integers(1, 3)); h = int(rng.integers(4, 6)); col = 'rbeyr'[int(rng.integers(0, 5))]
            for dx in range(w):
                if x + dx >= 15: break
                for dy in range(5):
                    yy = s + dy
                    if dy < 5 - h: out[yy][x + dx] = 'k'
                    else: out[yy][x + dx] = 'p' if (dy == 5 - h and dx == 0 and h == 4) else col.upper() if dx == w - 1 and w > 1 else col
            x += w
            if rng.random() < .2 and x < 15:
                for dy in range(5): out[s + dy][x] = 'k'
                x += 1
    return out


def panel():
    rng = R('PANEL'); I = soft(rng, ((2, 8, .5), (16, 16, .5)))
    for k in range(N):
        I[0, k] = 4; I[k, 0] = 4; I[N - 1, k] = 0; I[k, N - 1] = 0
        if 1 <= k <= 14: I[1, k] = 3; I[k, 1] = 3; I[14, k] = 1; I[k, 14] = 1
    for k in range(3, 13):  # the raised inner panel: rim dark top-left (step down), lit bottom-right
        I[3, k] = 1; I[k, 3] = 1; I[12, k] = 3; I[k, 12] = 3
    I[4:12, 4:12] = np.clip(I[4:12, 4:12] + 0, 2, 3)
    return C(I)


def grid():
    out = [['.'] * N for _ in range(N)]
    for k in range(N):
        for a in (0, 4, 8, 12):
            out[a][k] = '3'; out[k][a] = '3' if out[k][a] == '.' else out[k][a]
            out[(a + 1) % N][k] = '1' if out[(a + 1) % N][k] == '.' or out[(a + 1) % N][k] == '1' else out[(a + 1) % N][k]
    for a in (0, 4, 8, 12):
        for b in (0, 4, 8, 12): out[a][b] = '4'
    # bars are one pixel; a shade row under each horizontal bar
    for y in range(N):
        for x in range(N):
            if y % 4 == 1 and x % 4 != 0: out[y][x] = '.'
            if y % 4 == 0 and x % 4 == 3: out[y][x] = '2'
            if x % 4 == 0 and y % 4 == 3: out[y][x] = '1'
    return out


def speckle():
    rng = R('SPECKLE'); out = C(soft(rng))
    from art16 import _spaced
    for i, (x, y) in enumerate(_spaced(rng, 16, 3.0)):
        c = 'k' if i % 3 == 0 else 'w' if i % 3 == 1 else '0'
        out[y][x] = c
        if i % 4 == 0: out[y][(x + 1) % N] = '1' if c == 'k' else '4'
    return out


def build():
    f = {'PLAIN': plain, 'PLANKS': planks, 'BRICK': brick, 'SMOOTH': smooth, 'TILES': tiles, 'METAL': metal, 'CRATE': crate,
         'WEAVE': weave, 'GLASS': glass, 'MACHINE': machine, 'LAMP': lamp, 'CLOTH': cloth, 'ROUGH': rough, 'LOGS': logs,
         'SHELF': shelf, 'PANEL': panel, 'GRID': grid, 'SPECKLE': speckle}
    P = {}
    for n in ORDER:
        rows = [''.join(r) for r in f[n]()]
        assert len(rows) == N and all(len(r) == N for r in rows), n
        P[n] = rows
    return P


# --- the same tinting as src/content_art.cpp (for the preview) ---
MUL = [.62, .78, .90, 1.0, 1.12]
FIXED = {'m': (172, 166, 152), 'n': (150, 144, 132), 'r': (150, 52, 42), 'R': (112, 38, 32), 'b': (52, 76, 140), 'B': (38, 56, 104),
         'e': (56, 112, 66), 'E': (40, 82, 48), 'y': (184, 146, 64), 'Y': (140, 108, 44), 'p': (226, 216, 190)}
def tint(ch, c):
    r, g, b = c
    if ch in '01234':
        m = MUL[int(ch)]; lift = max(0, m - 1) * 70
        return tuple(min(255, int(v * m + lift)) for v in c)
    if ch == 'k': return (int(r * .34), int(g * .34), int(b * .34))
    if ch == 'w': return tuple(min(255, int(v * 1.15 + 60)) for v in c)
    if ch == 'g': return (255, 236, 170)
    if ch in FIXED: return FIXED[ch]
    return None


def main():
    P = build()
    out = ['// Generated by tools/patterns16.py: the tech tree\'s block patterns (CT_*), 16x16 shade codes tinted in content_art.cpp.',
           '#pragma once', 'static const char* const CT_ART[%d][16] = {' % len(ORDER)]
    for n in ORDER:
        out.append('    {' + ', '.join('"%s"' % r for r in P[n]) + '},  // ' + n)
    out.append('};')
    open(os.path.join(ROOT, 'src', 'content_patterns.h'), 'w').write('\n'.join(out) + '\n')
    print('wrote src/content_patterns.h')
    if len(sys.argv) > 1:
        from PIL import Image, ImageDraw
        cols = [(154, 112, 68), (150, 150, 156), (176, 80, 60), (90, 120, 160), (200, 190, 160)]
        S = 4; W = 48 * S
        im = Image.new('RGB', (len(ORDER) * (W + 8), len(cols) * (W + 8) + 16), (60, 60, 60)); d = ImageDraw.Draw(im)
        for i, n in enumerate(ORDER):
            d.text((i * (W + 8), 2), n, fill=(255, 255, 255))
            for j, c in enumerate(cols):
                t = Image.new('RGB', (16, 16), (90, 150, 210))
                for y in range(16):
                    for x in range(16):
                        v = tint(P[n][y][x], c)
                        if v: t.putpixel((x, y), v)
                big = Image.new('RGB', (48, 48))
                for a in range(3):
                    for b in range(3): big.paste(t, (a * 16, b * 16))
                im.paste(big.resize((W, W), Image.NEAREST), (i * (W + 8), 16 + j * (W + 8)))
        im.save(sys.argv[1])


if __name__ == '__main__':
    main()

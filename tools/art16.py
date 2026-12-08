# Final 16x16 art for the tiles that were provisional (recolors and scattered flecks), under the owner's base-set
# rules from assets/tex: five-shade palettes, soft clustered grain, no flat 3x3 patches, low contrast, seamless.
# Ores and gems follow the owner's final ore picks (assets/tex/*_ore.png): chunky nuggets with a dark underside,
# a lit top and one highlight pixel, sitting in a faint halo on the host rock. atlas.py calls art_pass(t, load)
# at the end of build_blocks() and every tile this returns replaces the provisional one.
import math, os, zlib
import numpy as np
from PIL import Image

N = 16
ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
TEX = os.path.join(ROOT, 'assets', 'tex')


def _arr(img): return np.array(img.convert('RGB')).astype(float)
def _img(a): return Image.fromarray(np.clip(np.rint(a), 0, 255).astype(np.uint8), 'RGB').convert('RGBA')
def _rng(name): return np.random.default_rng(zlib.crc32(name.encode()))
def lum(c): return 0.299 * c[..., 0] + 0.587 * c[..., 1] + 0.114 * c[..., 2]


def ramp5(cols):
    """Five shades dark..light from two to five colours (interpolated)."""
    cols = sorted([np.array(c, float) for c in cols], key=lambda c: lum(c))
    if len(cols) == 5: return cols
    out = []
    for i in range(5):
        f = i * (len(cols) - 1) / 4; a = int(f); b = min(a + 1, len(cols) - 1)
        out.append(cols[a] * (1 - (f - a)) + cols[b] * (f - a))
    return out


def noise(rng, periods=((4, .55), (8, .3), (16, .15))):
    """Seamless value noise, 0..1 ranked (so the palette split is the same for every tile)."""
    f = np.zeros((N, N))
    for p, w in periods:
        g = rng.random((p, p)); s = N / p
        ys = (np.arange(N) + .5) / s - .5; y0 = np.floor(ys).astype(int); fy = ys - y0
        xs = ys.copy(); x0 = y0.copy(); fx = fy.copy()
        a = g[np.ix_(y0 % p, x0 % p)]; b = g[np.ix_(y0 % p, (x0 + 1) % p)]
        c = g[np.ix_((y0 + 1) % p, x0 % p)]; d = g[np.ix_((y0 + 1) % p, (x0 + 1) % p)]
        fx2 = fx[None, :]; fy2 = fy[:, None]
        f += w * ((a * (1 - fx2) + b * fx2) * (1 - fy2) + (c * (1 - fx2) + d * fx2) * fy2)
    r = f.ravel().argsort().argsort().reshape(N, N)
    return r / (N * N - 1)


SPLIT = np.cumsum([.09, .24, .34, .23, .10])
def shade_idx(f, split=SPLIT): return np.searchsorted(split, np.clip(f, 0, .9999), side='right')
def paint(I, pal): return np.array(pal)[np.clip(I, 0, len(pal) - 1)]


def break_flat(I, rng, top=4):
    """Nudge pixels sitting in a one-shade 3x3 patch by one step (the base set never has flat patches)."""
    I = I.copy()
    for _ in range(2):
        flat = np.ones((N, N), bool)
        for dy in (-1, 0, 1):
            for dx in (-1, 0, 1): flat &= np.roll(np.roll(I, dy, 0), dx, 1) == I
        ys, xs = np.nonzero(flat)
        for k in rng.permutation(len(ys))[: (len(ys) + 1) // 2]:
            I[ys[k], xs[k]] = np.clip(I[ys[k], xs[k]] + rng.choice([-1, 1]), 0, top)
    return I


def grain(pal, rng, periods=((4, .5), (8, .3), (16, .2))):
    return paint(break_flat(shade_idx(noise(rng, periods)), rng), pal)


# ---------------- rock kinds ----------------
def rock(name, cols, speck=None, nspeck=7):
    """Fine massive rock (chalk, mudstone, caliche...): soft grain, a few one-or-two pixel specks."""
    rng = _rng(name); pal = ramp5(cols[:3]); t = grain(pal, rng)
    if speck is not None:
        for _ in range(nspeck):
            x, y = rng.integers(0, N, 2); t[y, x] = speck
            if rng.random() < .4: t[y, (x + 1) % N] = (np.array(speck) + pal[2]) / 2
    return t


def porph(name, cols):
    """Fine groundmass with pale blocky crystals (andesite, dacite, rhyolite)."""
    rng = _rng(name); pal = ramp5(cols[:3]); t = grain(pal, rng, ((8, .5), (16, .5)))
    xtal = np.array(cols[3], float); edge = (xtal * .55 + pal[1] * .45)
    pts = _spaced(rng, 8, 3.6)
    for x, y in pts:
        w, h = (2, 1) if rng.random() < .5 else (1, 2)
        if rng.random() < .3: w, h = 2, 2
        for dy in range(h):
            for dx in range(w): t[(y + dy) % N, (x + dx) % N] = xtal
        t[(y + h) % N, x % N] = edge  # shadow under the crystal
    return t


def _spaced(rng, n, mind):
    pts = []
    for _ in range(400):
        if len(pts) >= n: break
        x, y = rng.integers(0, N, 2)
        if all(min(abs(x - a), N - abs(x - a)) ** 2 + min(abs(y - b), N - abs(y - b)) ** 2 >= mind * mind for a, b in pts): pts.append((x, y))
    return pts


def _cells(rng, n):
    """Seamless Voronoi labels (n cells) and a mask of cell edges."""
    c = rng.random((n, 2)) * N
    yy, xx = np.mgrid[0:N, 0:N] + .5
    d = np.full((N, N, n), 99.0)
    for k in range(n):
        dx = np.abs(xx - c[k, 0]); dx = np.minimum(dx, N - dx)
        dy = np.abs(yy - c[k, 1]); dy = np.minimum(dy, N - dy)
        d[..., k] = np.hypot(dx, dy * 1.1)
    lab = d.argmin(-1)
    edge = (lab != np.roll(lab, -1, 0)) | (lab != np.roll(lab, -1, 1))
    return lab, edge


def grained(name, minerals, ncell=40):
    """Coarse interlocking crystals (granite, gabbro, diorite, pegmatite): each crystal one mineral, lit top-left."""
    rng = _rng(name); lab, edge = _cells(rng, ncell)
    cols = [np.array(c, float) for c, _w in minerals]; w = np.array([w for _c, w in minerals], float); w /= w.sum()
    pick = rng.choice(len(cols), lab.max() + 1, p=w)
    t = np.zeros((N, N, 3)); f = noise(rng, ((16, 1.0),))
    up = np.roll(lab, 1, 0) != lab; left = np.roll(lab, 1, 1) != lab
    for y in range(N):
        for x in range(N):
            c = cols[pick[lab[y, x]]]
            k = 1.0 + (f[y, x] - .5) * .10
            if up[y, x] or left[y, x]: k += .07
            if edge[y, x]: k -= .10
            t[y, x] = c * k
    return t


def beds(name, cols, thick=(2, 4), wave=.35, parting=True):
    """Horizontal beds (sandstone, shale, siltstone, slate): each bed its own shade, soft grain inside."""
    rng = _rng(name); pal = ramp5(cols)
    rows = []
    while len(rows) < N:
        h = int(rng.integers(thick[0], thick[1] + 1)); s = int(rng.choice([1, 2, 2, 3, 3]))
        rows += [(s, len(rows) and rows[-1][0] != s)] * h
    rows = rows[:N]
    f = noise(rng, ((8, .5), (16, .5))); ph = rng.random() * 6.28
    I = np.zeros((N, N), int)
    for y in range(N):
        for x in range(N):
            yy = int(round(y + wave * math.sin(x * 2 * math.pi / N + ph))) % N
            s = rows[yy][0] + (1 if f[y, x] > .82 else -1 if f[y, x] < .14 else 0)
            if parting and yy + 1 < N and rows[(yy + 1) % N][0] != rows[yy][0] and f[y, x] < .6: s -= 1
            I[y, x] = s
    return paint(break_flat(np.clip(I, 0, 4), rng), pal)


def foliated(name, cols, glint=None, turns=1, period=8):
    """Wavy slanted foliation (schist, gneiss, serpentinite), optional mica glints. period divides 16 and the
    bands climb `turns` periods across the tile, so the tile stays seamless."""
    rng = _rng(name); pal = ramp5(cols); f = noise(rng, ((8, .5), (16, .5))); ph = rng.random() * 6.28
    I = np.zeros((N, N), int)
    for y in range(N):
        for x in range(N):
            a = 2 * math.pi * (y / period + turns * x / N) + .9 * math.sin(2 * math.pi * 2 * x / N + ph)
            I[y, x] = int(np.clip(round(2 + 1.4 * math.sin(a) + (f[y, x] - .5) * 1.6), 0, 4))
    t = paint(break_flat(I, rng), pal)
    if glint is not None:
        for x, y in _spaced(rng, 7, 3.5): t[y, x] = glint
    return t


def veined(name, cols, vein, n=2):
    """Pale stone with thin wandering veins (marble)."""
    rng = _rng(name); pal = ramp5(cols); t = grain(pal, rng, ((8, .4), (16, .6)))
    vein = np.array(vein, float)
    for k in range(n):
        x0 = rng.random() * N; steps = rng.choice([-1, 1]) * .5 + (rng.random(N) - .5) * 1.2
        steps -= steps.mean(); steps += rng.choice([-1, 0, 1]) * N / N  # (closes the loop: seamless top to bottom)
        y = int(rng.integers(0, N)); x = x0
        for s in range(N):
            t[(y + s) % N, int(math.floor(x)) % N] = vein if k == 0 else (vein + pal[2]) / 2
            x += steps[s]
    return t


def vesicular(name, cols, holes=7, rim=None):
    """Fine dark rock with gas holes: a dark pit with a lit lower rim (basalt, scoria, pumice)."""
    rng = _rng(name); pal = ramp5(cols); t = grain(pal, rng, ((8, .5), (16, .5)))
    for x, y in _spaced(rng, holes, 3.4):
        t[y, x] = pal[0] * .8
        if rng.random() < .5: t[y, (x + 1) % N] = pal[0] * .85
        t[(y + 1) % N, x] = rim if rim is not None else pal[4]
    return t


def bedrock(name='BEDROCK'):
    """Bedrock: dark, coarse, unbreakable-looking slabs with deep cracks."""
    rng = _rng(name); lab, edge = _cells(rng, 9)
    pal = ramp5([(34, 34, 38), (48, 48, 52), (62, 62, 66), (78, 78, 82), (92, 92, 96)])
    f = noise(rng); I = shade_idx(f)
    sh = rng.integers(-1, 2, lab.max() + 1)
    I = np.clip(I + sh[lab], 1, 4); I[edge] = 0
    return paint(break_flat(I, rng), pal)


# ---------------- ores and gems: the owner's nugget layout ----------------
_TPL = None
def _template():
    """Roles of the owner's ore layout, from crystal_ore over stone: 0 rock, 1 halo, 2 dark, 3 shadow, 4 mid, 5 lit, 6 highlight."""
    global _TPL
    if _TPL is None:
        s = _arr(Image.open(os.path.join(TEX, 'stone.png'))); o = _arr(Image.open(os.path.join(TEX, 'crystal_ore.png')))
        role = np.zeros((N, N), int); halo = np.ones((N, N))
        mx = o.max(-1) / 255; mn = o.min(-1) / 255; l = (mx + mn) / 2
        sat = np.where(l > 0, (mx - mn) / np.maximum(1e-6, 1 - np.abs(2 * l - 1)), 0)
        for y in range(N):
            for x in range(N):
                if (o[y, x] == s[y, x]).all(): continue
                L = l[y, x] * 100
                if L > 90: role[y, x] = 6
                elif sat[y, x] > .15 and L > 60: role[y, x] = 5
                elif sat[y, x] > .15 and L < 28: role[y, x] = 2
                elif sat[y, x] > .15 and L < 38: role[y, x] = 3
                elif sat[y, x] > .15: role[y, x] = 4
                else: role[y, x] = 1; halo[y, x] = lum(o[y, x]) / max(1, lum(s[y, x]))
        _TPL = (role, halo)
    return _TPL


def _dihedral(a, k):
    a = np.rot90(a, k % 4)
    return a[:, ::-1] if k >= 4 else a


def ore(name, host, ramp, variant=None, tint=.22):
    """Nuggets of a mineral (ramp: dark, mid, lit, highlight) set in a host tile (an RGBA image or array)."""
    role, halo = _template()
    k = (zlib.crc32(name.encode()) % 8) if variant is None else variant
    role = _dihedral(role, k).copy(); halo = _dihedral(halo, k).copy()
    h = _arr(host) if isinstance(host, Image.Image) else np.array(host, float)
    D, M, L, H = [np.array(c, float) for c in ramp]
    chroma = M - lum(M)
    t = h.copy()
    for y in range(N):
        for x in range(N):
            r = role[y, x]
            if r == 1: t[y, x] = h[y, x] * halo[y, x] + chroma * tint
            elif r == 2: t[y, x] = D
            elif r == 3: t[y, x] = D * .55 + h[y, x] * .45
            elif r == 4: t[y, x] = M
            elif r == 5: t[y, x] = L
            elif r == 6: t[y, x] = H
    return t


def owner_ramp(file):
    """A mineral ramp read back off one of the owner's ore picks."""
    role, _ = _template(); o = _arr(Image.open(os.path.join(TEX, file + '.png')))
    out = []
    for r in (2, 4, 5, 6):
        out.append(tuple(o[role == r].mean(0)))
    return out


# ---------------- the art pass ----------------
def art_pass(t, load):
    """Final art for the provisional tiles; returns {tile name: RGBA image}. t holds the tiles built so far."""
    A = {}
    st = load('stone')
    # the named rocks (also the source of their bricks, smooth and chiseled blocks)
    A['GRANITE'] = grained('GRANITE', [((176, 150, 140), 4), ((198, 176, 166), 3), ((150, 146, 144), 3), ((64, 60, 62), 1)])
    A['LIMESTONE'] = beds('LIMESTONE', [(160, 156, 140), (172, 168, 152), (184, 180, 164), (194, 190, 174), (204, 200, 186)], (3, 5), .25)
    A['SANDSTONE'] = beds('SANDSTONE', [(166, 132, 90), (178, 144, 100), (190, 156, 110), (200, 168, 122), (210, 180, 134)], (2, 4), .45)
    A['SLATE'] = beds('SLATE', [(62, 68, 78), (70, 76, 86), (78, 84, 94), (86, 92, 102), (96, 102, 112)], (1, 3), .15)
    A['BASALT'] = vesicular('BASALT', [(44, 44, 48), (52, 52, 56), (60, 60, 64), (68, 68, 72), (78, 78, 82)], 6, (88, 88, 92))
    A['SCHIST'] = foliated('SCHIST', [(84, 88, 84), (98, 102, 96), (112, 116, 108), (128, 130, 120), (144, 146, 136)], (196, 198, 186), 1, 4)
    A['GNEISS'] = foliated('GNEISS', [(72, 68, 66), (98, 92, 88), (136, 128, 120), (170, 160, 150), (196, 186, 176)], None, 1, 8)
    A['MARBLE_VEINED'] = veined('MARBLE', [(206, 204, 198), (216, 214, 208), (224, 222, 218), (232, 230, 226), (240, 238, 234)], (150, 148, 150))
    A['GABBRO'] = grained('GABBRO', [((44, 46, 44), 4), ((62, 66, 60), 3), ((96, 100, 94), 2), ((130, 134, 126), 1)], 44)
    A['BEDROCK'] = bedrock()
    import plants as PL
    for n, _nm, kind, cols, _h, _tool in PL.GEO:
        cols = [tuple(c) for c in cols]
        if kind == 'porph': A[n] = porph(n, cols)
        elif kind == 'grain': A[n] = grained(n, [(cols[0], 3), (cols[1], 3), (cols[2], 2), (cols[3], 1)])
        elif kind == 'layer': A[n] = beds(n, [cols[3], cols[0], cols[1], cols[2]], (1, 3) if n in ('OIL_SHALE', 'BANDED_IRON') else (2, 4), .3)
        elif kind == 'rock' and n != 'JADE': A[n] = rock(n, cols, cols[3], 6)
    A['JADE'] = foliated('JADE', [(40, 120, 70), (52, 136, 80), (64, 150, 92), (86, 170, 110), (110, 188, 130)], None, 0, 16)
    A['SHALE'] = beds('SHALE', [(70, 70, 72), (80, 80, 82), (90, 90, 92), (100, 100, 102), (112, 112, 112)], (1, 2), .2)
    A['HORNFELS'] = rock('HORNFELS', [(60, 58, 62), (72, 70, 74), (84, 82, 86)], (110, 104, 100), 5)
    A['QUARTZITE'] = grained('QUARTZITE', [((214, 206, 196), 4), ((228, 222, 214), 3), ((196, 186, 176), 2), ((240, 236, 230), 1)], 30)
    A['DOLOSTONE'] = beds('DOLOSTONE', [(170, 160, 140), (182, 172, 152), (192, 182, 162), (202, 192, 174), (212, 204, 186)], (3, 5), .2)
    A['SERPENTINITE'] = foliated('SERPENTINITE', [(40, 70, 52), (52, 88, 64), (66, 104, 76), (84, 124, 92), (110, 146, 112)], (170, 190, 160), 2, 8)
    A['TUFF'] = rock('TUFF', [(176, 166, 146), (188, 178, 158), (198, 188, 170)], (120, 112, 100), 9)
    A['PUMICE'] = vesicular('PUMICE', [(186, 182, 172), (198, 194, 184), (208, 204, 196), (218, 214, 206), (228, 226, 218)], 10, (240, 238, 232))
    A['SCORIA'] = vesicular('SCORIA', [(52, 30, 26), (66, 38, 30), (82, 46, 34), (98, 56, 40), (112, 64, 44)], 9, (140, 74, 46))
    A['OBSIDIAN_VEINED'] = veined('OBSIDIAN', [(18, 14, 24), (24, 20, 32), (30, 26, 40), (38, 34, 50), (48, 44, 62)], (96, 86, 120), 2)
    # ores: the owner's picks as drawn, the rest on the same nugget layout in their own colours and host rock
    for n, f in (('COPPER_ORE', 'copper_ore'), ('IRON_ORE', 'iron_ore'), ('GOLD_ORE', 'gold_ore')):
        A[n] = _arr(load(f))
    R = lambda f: owner_ramp(f)
    lime, gran, bas, marb = A['LIMESTONE'], A['GRANITE'], A['BASALT'], _arr(t['MARBLE'])
    peg, sch, sand = A['PEGMATITE'], A['SCHIST'], A['SANDSTONE']
    O = {
        'COAL_ORE': (st, [(26, 26, 28), (40, 40, 44), (58, 58, 62), (110, 110, 118)]),
        'TIN_ORE': (st, [(70, 66, 62), (150, 146, 138), (190, 188, 180), (232, 232, 226)]),
        'NATIVE_COPPER': (bas, [(96, 46, 22), (176, 96, 48), (214, 132, 70), (250, 196, 150)]),
        'MALACHITE': (lime, [(16, 70, 46), (40, 128, 86), (74, 166, 116), (170, 230, 196)]),
        'MAGNETITE': (st, [(18, 18, 22), (40, 40, 46), (66, 66, 76), (150, 154, 170)]),
        'GALENA': (lime, [(46, 48, 56), (96, 100, 112), (138, 142, 154), (214, 218, 228)]),
        'SPHALERITE': (lime, [(60, 34, 16), (120, 74, 34), (156, 102, 46), (220, 172, 110)]),
        'SILVER_ORE': (st, [(70, 74, 82), (160, 164, 172), (200, 204, 212), (246, 248, 250)]),
        'PENTLANDITE': (A['GABBRO'], [(96, 72, 34), (170, 148, 84), (200, 180, 104), (240, 228, 170)]),
        'SCHEELITE': (gran, [(140, 120, 80), (214, 198, 150), (236, 222, 178), (255, 250, 230)]),
        'WOLFRAMITE': (gran, [(14, 12, 12), (36, 30, 28), (58, 50, 46), (130, 124, 120)]),
        'CHROMITE': (A['SERPENTINITE'], [(14, 12, 16), (32, 30, 34), (52, 48, 54), (130, 126, 134)]),
        'MANGANESE': (st, [(22, 16, 20), (48, 38, 46), (78, 62, 74), (150, 130, 146)]),
        'MOLYBDENITE': (gran, [(60, 64, 74), (126, 132, 146), (162, 168, 182), (220, 226, 238)]),
        'SPODUMENE': (peg, [(150, 100, 124), (206, 162, 184), (228, 190, 208), (252, 236, 244)]),
        'BASTNASITE': (t['CARBONATITE'], [(110, 60, 30), (180, 110, 60), (206, 136, 76), (240, 200, 150)]),
        'PYROCHLORE': (t['CARBONATITE'], [(60, 36, 20), (110, 70, 40), (146, 96, 54), (210, 170, 120)]),
        'RUTILE': (A['QUARTZITE'], [(80, 26, 12), (140, 60, 30), (176, 86, 44), (236, 160, 110)]),
        'URANINITE': (sand, [(26, 26, 22), (56, 54, 46), (82, 80, 66), (170, 186, 100)]),
        'GARNET': (A['SCHIST'], [(70, 12, 18), (140, 36, 40), (176, 58, 58), (244, 160, 156)]),
        'GRAPHITE': (sch, [(22, 24, 26), (50, 52, 56), (80, 82, 88), (160, 164, 172)]),
        'FLUORITE': (lime, [(70, 40, 100), (140, 90, 180), (176, 130, 210), (226, 210, 246)]),
        'STIBNITE': (st, [(46, 48, 56), (100, 104, 116), (150, 156, 170), (220, 226, 236)]),
        'COBALTITE': (st, [(90, 70, 90), (190, 180, 196), (220, 200, 220), (250, 220, 240)]),
        'PLATINUM': (A['PERIDOTITE'], [(80, 80, 86), (176, 176, 184), (210, 210, 218), (250, 250, 255)]),
        'BISMUTH': (st, [(80, 60, 100), (170, 130, 190), (120, 200, 196), (250, 230, 200)]),
        'BARITE': (lime, [(150, 136, 128), (214, 204, 196), (232, 226, 220), (255, 255, 252)]),
        'RUBY': (marb, R('ruby_ore')),
        'SAPPHIRE': (bas, [(14, 26, 96), (40, 70, 190), (90, 130, 236), (200, 220, 255)]),
        'EMERALD': (sch, [(8, 76, 40), (24, 150, 82), (80, 210, 136), (200, 250, 220)]),
        'AQUAMARINE': (peg, [(40, 120, 140), (96, 190, 210), (156, 228, 240), (236, 252, 255)]),
        'TOPAZ': (peg, [(140, 80, 20), (220, 150, 50), (246, 196, 104), (255, 240, 200)]),
        'TOURMALINE': (peg, [(26, 90, 50), (200, 60, 130), (236, 120, 170), (250, 220, 236)]),
        'AGATE': (bas, [(130, 60, 30), (200, 120, 70), (230, 190, 150), (250, 240, 230)]),
        'KIMBERLITE': (rock('KIMBERLITE_HOST', [(62, 84, 78), (72, 96, 88), (82, 106, 98)], (40, 56, 52), 8), R('crystal_ore')),
    }
    for n, (host, ramp) in O.items(): A[n] = ore(n, host, ramp)
    A.pop('MARBLE_VEINED'); A.pop('OBSIDIAN_VEINED')  # (the existing wavy marble and glassy obsidian read better)
    return {k: (v if isinstance(v, Image.Image) else _img(v)) for k, v in A.items()}


def smooth_stone():
    return Image.open(os.path.join(TEX, 'smooth_stone.png')).convert('RGBA')

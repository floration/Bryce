# Final 16x16 art for the tree species: bark and foliage drawn under the base-set rules (five-shade palettes, soft
# clustered grain, no flat 3x3 patches, light from the top left, seamless), in place of the recoloured oak and birch
# tiles. Each species gets a bark KIND (furrowed, stringy, plated, smooth with lenticels, peeling, ringed palm...) and a
# foliage KIND (broadleaf, small leaves, big leaves, needles, scale sprays, fronds, spikes, blossom...).
# atlas.py calls tree_pass(t) after art16's pass; every tile it returns replaces the provisional one.
import math
import numpy as np
from art16 import N, _rng, ramp5, _img, lum, break_flat, shade_idx, paint, _spaced

# ---------------- helpers ----------------
def anoise(rng, specs):
    """Seamless value noise with separate x and y periods, ranked 0..1. specs: (period x, period y, weight)."""
    f = np.zeros((N, N))
    for px, py, w in specs:
        g = rng.random((py, px))
        xs = (np.arange(N) + .5) * px / N - .5; x0 = np.floor(xs).astype(int); fx = xs - x0
        ys = (np.arange(N) + .5) * py / N - .5; y0 = np.floor(ys).astype(int); fy = ys - y0
        fx = fx * fx * (3 - 2 * fx); fy = fy * fy * (3 - 2 * fy)
        a = g[np.ix_(y0 % py, x0 % px)]; b = g[np.ix_(y0 % py, (x0 + 1) % px)]
        c = g[np.ix_((y0 + 1) % py, x0 % px)]; d = g[np.ix_((y0 + 1) % py, (x0 + 1) % px)]
        fx2 = fx[None, :]; fy2 = fy[:, None]
        f += w * ((a * (1 - fx2) + b * fx2) * (1 - fy2) + (c * (1 - fx2) + d * fx2) * fy2)
    r = f.ravel().argsort(kind='stable').argsort().reshape(N, N)
    return r / (N * N - 1)


def idx(f, split=None):
    return shade_idx(f) if split is None else shade_idx(f, np.cumsum(split))


def stamp(I, x, y, rows, over=None):
    """Write a small sprite of shade digits into I at (x, y), wrapping. '.' leaves the pixel; 'x' marks a gap."""
    for dy, row in enumerate(rows):
        for dx, ch in enumerate(row):
            if ch == '.': continue
            yy, xx = (y + dy) % N, (x + dx) % N
            if ch == 'x':
                if over is not None: over[yy, xx] = 1
                continue
            I[yy, xx] = int(ch)
            if over is not None: over[yy, xx] = 0


def finish(I, pal, gaps=None, gapk=.55, extra=None):
    t = paint(I, pal).astype(float)
    if gaps is not None: t[gaps == 1] = pal[0] * gapk
    if extra:
        for (yy, xx), c in extra.items(): t[yy % N, xx % N] = c
    return t


def wrapd(a, b):
    d = abs(a - b) % N
    return min(d, N - d)


# ---------------- bark ----------------
def b_furrow(name, pal, nf=4, wob=1.2, deep=True):
    """Ridged bark (oak, maple, walnut, elm...): long vertical ridges split by meandering dark furrows."""
    rng = _rng(name)
    I = idx(anoise(rng, [(8, 2, .45), (16, 4, .3), (16, 16, .25)]), [.06, .22, .38, .24, .10])
    I = break_flat(I, rng)
    xs = sorted(rng.choice(N, nf, replace=False)) if nf else []
    for k, x0 in enumerate(xs):
        ph = rng.random() * 6.28; m = int(rng.integers(1, 3)); a = wob * (.6 + .6 * rng.random())
        gap0 = int(rng.integers(0, N)); glen = int(rng.integers(0, 5))
        for y in range(N):
            if (y - gap0) % N < glen: continue
            x = int(round(x0 + a * math.sin(2 * math.pi * m * y / N + ph))) % N
            I[y, x] = 0
            if deep: I[y, (x + 1) % N] = min(I[y, (x + 1) % N], 1)
            I[y, (x - 1) % N] = max(I[y, (x - 1) % N], 3) if rng.random() < .6 else I[y, (x - 1) % N]
    return paint(I, pal)


def b_stringy(name, pal, nl=9):
    """Fibrous bark that peels in long strips (cedar, redwood, juniper, cypress)."""
    rng = _rng(name)
    I = idx(anoise(rng, [(16, 1, .5), (8, 2, .3), (16, 8, .2)]), [.05, .2, .4, .25, .10])
    I = break_flat(I, rng)
    for _ in range(nl):
        x = int(rng.integers(0, N)); y = int(rng.integers(0, N)); L = int(rng.integers(5, 13))
        dark = rng.random() < .6; drift = rng.choice([-1, 0, 0, 1])
        for i in range(L):
            xx = (x + (drift if i > L // 2 else 0)) % N
            I[(y + i) % N, xx] = 0 if dark else 4
            if not dark: I[(y + i) % N, (xx + 1) % N] = min(I[(y + i) % N, (xx + 1) % N], 2)
    return paint(I, pal)


def b_plates(name, pal, n=9, sy=1.6, rim=True):
    """Scaly plates split by dark cracks (pine, cork, bristlecone, mahogany)."""
    rng = _rng(name)
    c = rng.random((n, 2)) * N
    yy, xx = np.mgrid[0:N, 0:N] + .5
    d = np.full((N, N, n), 99.0)
    for k in range(n):
        dx = np.abs(xx - c[k, 0]); dx = np.minimum(dx, N - dx)
        dy = np.abs(yy - c[k, 1]); dy = np.minimum(dy, N - dy)
        d[..., k] = np.hypot(dx, dy / sy)
    ds = np.sort(d, -1); lab = d.argmin(-1)
    edge = (ds[..., 1] - ds[..., 0]) < .75
    tone = rng.integers(2, 4, n)
    g = anoise(rng, [(4, 4, .6), (8, 8, .4)])
    I = np.clip(tone[lab] + np.where(g > .78, 1, 0) - np.where(g < .2, 1, 0), 1, 4)
    up = np.roll(lab, 1, 0) != lab; lf = np.roll(lab, 1, 1) != lab
    dn = np.roll(lab, -1, 0) != lab
    if rim:
        I[(up | lf) & ~edge] = np.minimum(I[(up | lf) & ~edge] + 1, 4)
        I[dn & ~edge] = np.maximum(I[dn & ~edge] - 1, 1)
    I[edge] = 0
    return paint(I, pal)


def b_smooth(name, pal, marks='lenticel', nmark=7, mark=None, contrast=(.04, .26, .42, .22, .06)):
    """Smooth bark (cherry, beech, aspen, poplar...): low-contrast grain with lenticels, eyes or soft mottles."""
    rng = _rng(name)
    I = idx(anoise(rng, [(4, 8, .5), (8, 8, .3), (16, 16, .2)]), list(contrast))
    I = break_flat(I, rng)
    dark = np.array(mark, float) if mark is not None else pal[0] * .8
    ex = {}
    pts = _spaced(rng, nmark, 4.0)
    for x, y in pts:
        if marks == 'lenticel':
            L = int(rng.integers(2, 5))
            for i in range(L): ex[(y, x + i)] = dark if i % 3 != 2 else (dark + pal[1]) / 2
            I[(y + 1) % N, (x + 1) % N] = 4
        elif marks == 'eyes':  # aspen and poplar: dark diamond scars where branches fell
            for dx, dy in ((0, 1), (1, 0), (2, 0), (1, 1), (2, 1), (3, 1)): ex[(y + dy, x + dx)] = (dark + pal[1]) / 2 if dx in (0, 3) else dark
            I[(y + 2) % N, (x + 1) % N] = 4; I[(y + 2) % N, (x + 2) % N] = 4
        elif marks == 'mottle':  # beech: soft lighter and darker patches, a rare scar
            for dy in range(3):
                for dx in range(3 - (dy == 2)):
                    I[(y + dy) % N, (x + dx) % N] = np.clip(I[(y + dy) % N, (x + dx) % N] + (1 if (x + y) % 2 else -1), 1, 4)
            if rng.random() < .35: ex[(y + 4, x)] = dark; ex[(y + 4, x + 1)] = dark
        elif marks == 'spines':  # kapok and silk-cotton: small conical thorns, lit top
            ex[(y, x)] = pal[4]; ex[(y + 1, x)] = pal[3]; ex[(y + 1, x + 1)] = pal[0]; ex[(y + 2, x)] = pal[0]
        elif marks == 'rings':  # cherry-like horizontal bands
            for i in range(N):
                if rng.random() < .8: ex[(y, i)] = dark if rng.random() < .7 else pal[1]
            break
    t = paint(I, pal).astype(float)
    for (yy, xx), c in ex.items(): t[yy % N, xx % N] = c
    return t


def b_peel(name, cols, n=7):
    """Patchy peeling bark (eucalyptus, plane, baobab): large patches of different colour, a lit rim on each."""
    rng = _rng(name)
    c = rng.random((n, 2)) * N
    yy, xx = np.mgrid[0:N, 0:N] + .5
    d = np.full((N, N, n), 99.0)
    for k in range(n):
        dx = np.abs(xx - c[k, 0]); dx = np.minimum(dx, N - dx)
        dy = np.abs(yy - c[k, 1]); dy = np.minimum(dy, N - dy)
        d[..., k] = np.hypot(dx, dy / 1.5) + 1.3 * math.sin(k)  # (skewed: patches of different sizes)
    lab = d.argmin(-1)
    pick = rng.integers(0, len(cols), n)
    g = anoise(rng, [(8, 8, .6), (16, 16, .4)])
    t = np.zeros((N, N, 3))
    up = np.roll(lab, 1, 0) != lab; lf = np.roll(lab, 1, 1) != lab; dn = np.roll(lab, -1, 0) != lab
    for y in range(N):
        for x in range(N):
            col = np.array(cols[pick[lab[y, x]]], float)
            k = 1 + (g[y, x] - .5) * .12
            if up[y, x] or lf[y, x]: k += .08
            if dn[y, x]: k -= .14
            t[y, x] = col * k
    return t


def b_ringed(name, pal):
    """Palm trunks: horizontal leaf-scar rings over vertical fibres."""
    rng = _rng(name)
    I = idx(anoise(rng, [(8, 1, .5), (16, 4, .3), (16, 16, .2)]), [.04, .22, .42, .24, .08])
    I = break_flat(I, rng)
    y = 0
    rows = []
    while y < N:
        rows.append(y); y += int(rng.integers(3, 5))
    if N - rows[-1] < 3: rows[-1] = N - 3 if len(rows) > 1 else rows[-1]
    for r in rows:
        ph = rng.random() * 6.28
        for x in range(N):
            yy = (r + (1 if math.sin(2 * math.pi * x / N + ph) > .6 else 0)) % N
            I[yy, x] = 0
            I[(yy + 1) % N, x] = max(I[(yy + 1) % N, x], 3)
            I[(yy - 1) % N, x] = min(I[(yy - 1) % N, x], 2)
    return paint(I, pal)


def b_diamond(name, pal):
    """Date palm: staggered rows of old leaf bases."""
    rng = _rng(name)
    I = idx(anoise(rng, [(8, 8, .6), (16, 16, .4)]), [.04, .2, .42, .26, .08])
    base = ["2333.", "34443", "12332", ".011."]
    for r in range(4):
        for c in range(4):
            x = c * 4 + (2 if r % 2 else 0) - 1; y = r * 4
            rows = [s[:4] for s in base]
            stamp(I, x, y, rows)
    return paint(I, pal)


def b_sheath(name, pal, dry):
    """Banana: overlapping green sheaths in long vertical stripes, with dry brown strips."""
    rng = _rng(name)
    I = idx(anoise(rng, [(16, 1, .55), (8, 2, .25), (16, 16, .2)]), [.05, .2, .4, .25, .10])
    I = break_flat(I, rng)
    t = paint(I, pal).astype(float)
    for x in (int(rng.integers(0, 4)), int(rng.integers(8, 12))):
        for y in range(N):
            t[y, x] = pal[0]
    for _ in range(3):
        x = int(rng.integers(0, N)); y0 = int(rng.integers(0, N)); L = int(rng.integers(4, 9))
        for i in range(L):
            t[(y0 + i) % N, x] = np.array(dry[i % len(dry)], float)
            t[(y0 + i) % N, (x + 1) % N] = np.array(dry[(i + 1) % len(dry)], float) * .9
    return t


def b_fluted(name, pal, nflute=3, roots=0):
    """Buttressed and fluted trunks (banyan, baobab, kapok, rubber): broad vertical folds, optional aerial roots."""
    rng = _rng(name)
    g = anoise(rng, [(8, 4, .5), (16, 16, .5)])
    ph = rng.random() * 6.28
    f = np.zeros((N, N))
    for y in range(N):
        for x in range(N):
            f[y, x] = .55 * math.sin(2 * math.pi * nflute * x / N + ph + .35 * math.sin(2 * math.pi * y / N)) + g[y, x]
    r = f.ravel().argsort(kind='stable').argsort().reshape(N, N) / (N * N - 1)
    I = break_flat(idx(r, [.06, .22, .38, .24, .10]), rng)
    for _ in range(roots):
        x0 = int(rng.integers(0, N)); ph2 = rng.random() * 6.28
        for y in range(N):
            x = int(round(x0 + .8 * math.sin(2 * math.pi * y / N + ph2))) % N
            I[y, x] = 4; I[y, (x + 1) % N] = 1
    return paint(I, pal)


def b_shaggy(name, pal):
    """Joshua tree: a shag of dead downward-pointing leaves."""
    rng = _rng(name)
    I = idx(anoise(rng, [(8, 8, .6), (16, 16, .4)]), [.10, .26, .34, .22, .08])
    for r in range(0, N, 3):
        off = int(rng.integers(0, 3))
        for c in range(off, N, 3):
            stamp(I, c, r, ["4..", "32.", ".10"])
    return paint(I, pal)


# ---------------- foliage ----------------
BROAD = [[".43.", "4332", ".221"], [".4..", "433.", "3321", ".2.."], ["..4.", ".433", "4321", ".21."], ["43.", "332", ".21"]]
SMALL = [["4..", ".3.", "..2"], ["..4", ".3.", "2.."], ["4.", "3.", ".2"], [".4", ".3", "2."]]
LARGE = [[".443.", "44332", "43322", ".2221", "..1.."], ["..44.", ".4433", "44332", "33221", ".221."], [".44..", "4433.", "33332", ".3221", "..11."]]
FAN = [["4334", "3332", ".22.", ".1.."], ["4443", "3322", ".21.", "..1."]]
SCALE = [[".4.4.", "33333", ".2.2."], ["4.4.", "3333", ".2.2"], [".4", "33", ".2", "33", ".2"]]


def leaves(name, pal, kind='broad', n=11, gaps=8, spread=3.2, flecks=None, nfleck=0, gapk=.55):
    """Foliage: a soft grain with leaf shapes lit top-left and dark gaps through the canopy."""
    rng = _rng(name)
    I = break_flat(idx(anoise(rng, [(4, 4, .5), (8, 8, .3), (16, 16, .2)]), [.08, .26, .34, .23, .09]), rng)
    G = np.zeros((N, N), int)
    sprites = {'broad': BROAD, 'small': SMALL, 'large': LARGE, 'fan': FAN, 'scale': SCALE}.get(kind)
    ex = {}
    if sprites:
        for x, y in _spaced(rng, n, spread):
            stamp(I, x, y, sprites[int(rng.integers(0, len(sprites)))], G)
    elif kind == 'needle':
        for _ in range(n):
            x, y = rng.integers(0, N, 2); s = 1 if rng.random() < .7 else -1
            L = int(rng.integers(3, 5))
            for i in range(L): I[(y + i) % N, (x + s * i) % N] = 4 if i == 0 else 3
            I[(y + L) % N, (x + s * L) % N] = 1
    elif kind == 'spray':  # cedar, cypress, juniper: flat sprays of scale leaves, branching
        for x, y in _spaced(rng, n, 3.6):
            L = int(rng.integers(4, 7)); s = 1 if rng.random() < .5 else -1
            for i in range(L):
                xx = (x + s * i) % N; yy = (y + i // 2) % N
                I[yy, xx] = 3 if i % 2 else 4
                if i % 2 == 0 and i: I[(yy - 1) % N, xx] = 3; I[(yy + 1) % N, xx] = 2
            I[(y + L // 2 + 1) % N, (x + s * L) % N] = 1
    elif kind == 'frond':  # palms and tree ferns: long diagonal midribs with leaflets
        for k in range(n):
            x0 = int(rng.integers(0, N)); y0 = int(rng.integers(0, N)); s = 1 if k % 2 else -1
            L = int(rng.integers(9, 15))
            for i in range(L):
                xx = (x0 + s * i) % N; yy = (y0 + (i * 2) // 3) % N
                I[yy, xx] = 4
                if i % 2 == 0:
                    I[(yy + 1) % N, xx] = 3; I[(yy + 2) % N, xx] = 2
                    I[(yy - 1) % N, (xx + s) % N] = 3
    elif kind == 'spike':  # joshua and dragon trees: stiff radiating blades
        for x, y in _spaced(rng, n, 5.0):
            for a in np.linspace(-2.6, -.5, 4) + rng.random() * .3:
                L = int(rng.integers(4, 7))
                for i in range(1, L + 1):
                    xx = int(round(x + math.cos(a) * i)) % N; yy = int(round(y + math.sin(a) * i)) % N
                    I[yy, xx] = 4 if i == L else 3 if i > L // 2 else 2
            I[y % N, x % N] = 0
    elif kind == 'scales':  # monkey puzzle: overlapping stiff triangular scales
        for r in range(0, N, 4):
            for c in range(0, N, 4):
                stamp(I, c + (2 if (r // 4) % 2 else 0), r, ["4...", "43..", "332.", "2211"])
    elif kind == 'blossom':  # cherry: pink flower clusters on a little green and twig
        pass
    for _ in range(gaps):
        x, y = rng.integers(0, N, 2); G[y, x] = 1
    if flecks:
        for x, y in _spaced(rng, nfleck, 3.0):
            ex[(y, x)] = np.array(flecks[int(rng.integers(0, len(flecks)))], float)
    return finish(I, pal, G, gapk, ex)


def blossom(name, petal, leaf, twig):
    """Cherry blossom: five-petal flowers in clusters, bits of young leaf and twig showing between."""
    rng = _rng(name)
    pp = ramp5(petal); lp = ramp5(leaf)
    I = break_flat(idx(anoise(rng, [(4, 4, .5), (8, 8, .3), (16, 16, .2)]), [.08, .26, .34, .23, .09]), rng)
    t = paint(I, pp).astype(float)
    g = anoise(rng, [(4, 4, .7), (16, 16, .3)])
    for y in range(N):
        for x in range(N):
            if g[y, x] < .14: t[y, x] = lp[1 + int(g[y, x] * 20) % 3]
            elif g[y, x] < .18: t[y, x] = np.array(twig, float)
    for x, y in _spaced(rng, 12, 3.2):
        for dx, dy, k in ((0, -1, 4), (-1, 0, 4), (1, 0, 3), (0, 1, 3), (0, 0, 1)):
            t[(y + dy) % N, (x + dx) % N] = pp[k] if k != 1 else np.array((236, 200, 90), float)
    for _ in range(6):
        x, y = rng.integers(0, N, 2); t[y, x] = lp[0] * .55
    return t


# ---------------- the species ----------------
def P(*c): return ramp5(c)


def tree_pass(t):
    import plants as PL
    A = {}
    bark = {b[0]: b[3] for b in PL.BARK + PL.BARK2}
    leaf = {l[0]: l[3] for l in PL.LEAF + PL.LEAF2}
    BK = lambda n: ramp5(bark[n])
    # bark by kind
    furrow = {'MAPLE': (4, 1.0), 'OLIVE': (3, 1.8), 'MANGROVE': (3, 1.0), 'TEAK': (4, .8), 'ALDER': (2, .6), 'APPLE': (3, 1.4),
              'ELM': (5, 1.0), 'LINDEN': (4, .9), 'CHESTNUT': (4, 1.6), 'WALNUT': (5, 1.3), 'HEMLOCK': (4, 1.1), 'GINKGO': (3, .9),
              'EBONY': (4, .7), 'SPRUCE': (3, .8)}
    for n, (k, w) in furrow.items(): A[n + '_BARK'] = b_furrow(n + '_BARK', BK(n), k, w)
    for n in ('CEDAR', 'REDWOOD', 'CYPRESS', 'JUNIPER', 'YEW'): A[n + '_BARK'] = b_stringy(n + '_BARK', BK(n), 10 if n != 'YEW' else 6)
    A['CORK_BARK'] = b_plates('CORK_BARK', BK('CORK'), 6, 1.0)
    A['MAHOGANY_BARK'] = b_plates('MAHOGANY_BARK', BK('MAHOGANY'), 12, 1.8)
    A['BRISTLECONE_BARK'] = b_stringy('BRISTLECONE_BARK', BK('BRISTLECONE'), 7)
    A['MONKEY_PUZZLE_BARK'] = b_ringed('MONKEY_PUZZLE_BARK', BK('MONKEY_PUZZLE'))
    A['CHERRY_BARK'] = b_smooth('CHERRY_BARK', BK('CHERRY'), 'lenticel', 8, (150, 110, 96))
    A['BEECH_BARK'] = b_smooth('BEECH_BARK', BK('BEECH'), 'mottle', 6)
    A['ASPEN_BARK'] = b_smooth('ASPEN_BARK', BK('ASPEN'), 'eyes', 5, (70, 66, 60))
    A['POPLAR_BARK'] = b_furrow('POPLAR_BARK', BK('POPLAR'), 3, .6, deep=False)
    A['HAZEL_BARK'] = b_smooth('HAZEL_BARK', BK('HAZEL'), 'lenticel', 9, (196, 172, 140))
    A['ASH_BARK'] = b_furrow('ASH_BARK', BK('ASH'), 5, 1.6, deep=False)
    A['KAPOK_BARK'] = b_smooth('KAPOK_BARK', BK('KAPOK'), 'spines', 6)
    A['RUBBER_BARK'] = b_fluted('RUBBER_BARK', BK('RUBBER'), 2)
    A['BANYAN_BARK'] = b_fluted('BANYAN_BARK', BK('BANYAN'), 3, roots=3)
    A['BAOBAB_BARK'] = b_fluted('BAOBAB_BARK', BK('BAOBAB'), 2)
    A['DRAGON_BARK'] = b_ringed('DRAGON_BARK', BK('DRAGON'))
    A['EUCALYPTUS_BARK'] = b_peel('EUCALYPTUS_BARK', [(222, 216, 200), (198, 190, 170), (176, 186, 170), (210, 184, 150), (232, 228, 214)])
    A['JOSHUA_BARK'] = b_shaggy('JOSHUA_BARK', BK('JOSHUA'))
    A['BANANA_BARK'] = b_sheath('BANANA_BARK', BK('BANANA'), [(112, 110, 66), (128, 124, 76), (100, 96, 58)])
    A['DATE_PALM_BARK'] = b_diamond('DATE_PALM_BARK', BK('DATE_PALM'))
    # foliage by kind
    LV = lambda n: ramp5(leaf[n])
    for n in ('SPRUCE_NEEDLES', 'FIR_NEEDLES', 'REDWOOD_NEEDLES', 'YEW_NEEDLES', 'HEMLOCK_NEEDLES', 'BRISTLECONE_NEEDLES'):
        A[n] = leaves(n, LV(n), 'needle', 16 if n != 'BRISTLECONE_NEEDLES' else 12, 7)
    A['LARCH_NEEDLES'] = leaves('LARCH_NEEDLES', LV('LARCH_NEEDLES'), 'needle', 20, 10, gapk=.7)
    for n in ('CEDAR_LEAVES', 'CYPRESS_LEAVES', 'JUNIPER_LEAVES'):
        A[n] = leaves(n, LV(n), 'spray', 9, 8, flecks=[(110, 130, 170), (90, 110, 150)] if n == 'JUNIPER_LEAVES' else None, nfleck=6)
    for n in ('MAPLE_LEAVES', 'BEECH_LEAVES', 'ASPEN_LEAVES', 'ASH_LEAVES', 'ELM_LEAVES', 'LINDEN_LEAVES', 'WALNUT_LEAVES', 'MANGROVE_LEAVES', 'EBONY_LEAVES'):
        A[n] = leaves(n, LV(n), 'broad', 12, 8)
    A['CHESTNUT_LEAVES'] = leaves('CHESTNUT_LEAVES', LV('CHESTNUT_LEAVES'), 'broad', 11, 8, flecks=[(176, 170, 92), (150, 160, 80)], nfleck=5)
    for n in ('OLIVE_LEAVES', 'EUCALYPTUS_LEAVES'):
        A[n] = leaves(n, LV(n), 'small', 16, 9, 2.8)
    for n in ('RUBBER_LEAVES', 'TEAK_LEAVES', 'BANYAN_LEAVES'):
        A[n] = leaves(n, LV(n), 'large', 6, 6, 5.0)
    A['GINKGO_LEAVES'] = leaves('GINKGO_LEAVES', LV('GINKGO_LEAVES'), 'fan', 10, 7, 3.6)
    for n in ('TREE_FERN_FRONDS', 'DATE_PALM_FRONDS'):
        A[n] = leaves(n, LV(n), 'frond', 4, 10)
    for n in ('JOSHUA_LEAVES', 'DRAGON_LEAVES'):
        A[n] = leaves(n, LV(n), 'spike', 5, 6)
    A['MONKEY_PUZZLE_LEAVES'] = leaves('MONKEY_PUZZLE_LEAVES', LV('MONKEY_PUZZLE_LEAVES'), 'scales', 0, 4)
    A['CHERRY_BLOSSOM'] = blossom('CHERRY_BLOSSOM', leaf['CHERRY_BLOSSOM'], [(70, 120, 50), (90, 140, 60), (110, 160, 74)], (100, 64, 56))
    # the first-generation trees in the base atlas
    A['PINE_SIDE'] = b_plates('PINE_SIDE', P((54, 34, 24), (70, 46, 32), (86, 58, 40), (102, 70, 48), (118, 84, 58)), 10, 1.9)
    A['BIRCH_LEAVES'] = leaves('BIRCH_LEAVES', P((62, 98, 30), (78, 118, 38), (96, 136, 48), (116, 156, 60), (136, 174, 74)), 'small', 16, 8, 2.8)
    A['ACACIA_SIDE'] = b_furrow('ACACIA_SIDE', P((84, 74, 66), (102, 90, 78), (120, 106, 92), (136, 120, 104), (152, 136, 118)), 5, 1.2)
    A['ACACIA_LEAVES'] = leaves('ACACIA_LEAVES', P((64, 84, 28), (84, 108, 38), (104, 128, 48), (124, 146, 60), (146, 162, 76)), 'small', 18, 10, 2.6)
    A['JUNGLE_SIDE'] = b_fluted('JUNGLE_SIDE', P((56, 42, 24), (72, 56, 32), (90, 70, 40), (106, 84, 50), (122, 98, 60)), 3, roots=1)
    A['JUNGLE_LEAVES'] = leaves('JUNGLE_LEAVES', P((18, 64, 18), (28, 86, 26), (38, 106, 34), (50, 124, 44), (66, 142, 54)), 'large', 6, 5, 5.0)
    A['WILLOW_LEAVES'] = leaves('WILLOW_LEAVES', P((84, 112, 46), (104, 134, 58), (126, 154, 72), (148, 174, 88), (168, 192, 108)), 'small', 18, 7, 2.6)
    A['PALM_SIDE'] = b_ringed('PALM_SIDE', P((118, 94, 60), (140, 114, 76), (162, 134, 92), (182, 156, 112), (202, 176, 130)))
    A['PALM_LEAVES'] = leaves('PALM_LEAVES', P((36, 100, 28), (50, 124, 38), (66, 144, 48), (86, 164, 60), (106, 182, 74)), 'frond', 4, 9)
    A['AUTUMN_LEAVES'] = leaves('AUTUMN_LEAVES', P((112, 40, 20), (140, 58, 24), (170, 82, 30), (196, 110, 40), (220, 140, 56)), 'broad', 12, 8,
                                flecks=[(196, 150, 50), (150, 50, 30)], nfleck=6)
    A['GOLD_LEAVES'] = leaves('GOLD_LEAVES', P((124, 90, 20), (156, 118, 28), (188, 150, 38), (214, 178, 56), (234, 204, 86)), 'broad', 12, 8,
                              flecks=[(160, 140, 40), (226, 140, 40)], nfleck=5)
    return {k: _img(v) for k, v in A.items()}

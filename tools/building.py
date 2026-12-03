# Building blocks (phase 7): the stones that get brick, smooth and chiseled versions, and the textures of the
# built blocks (drawn from each stone's own tile so a granite brick looks like granite).
# atlas.py calls tiles(atlas, tex_index) to paste them from BUILD_TILE0 on, and writes src/build_data.h.
import os, random
from PIL import Image

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
BUILD_TILE0 = 1024

# (block enum name without B_, display name). The base texture is TX_<same name>.
STONES = [
    ('STONE', 'Stone'), ('GRANITE', 'Granite'), ('LIMESTONE', 'Limestone'), ('SANDSTONE', 'Sandstone'),
    ('SLATE', 'Slate'), ('BASALT', 'Basalt'), ('SCHIST', 'Schist'), ('GNEISS', 'Gneiss'), ('MARBLE', 'Marble'),
    ('GABBRO', 'Gabbro'), ('RED_SANDSTONE', 'Red sandstone'), ('HORNFELS', 'Hornfels'), ('SHALE', 'Shale'),
    ('CONGLOMERATE', 'Conglomerate'), ('QUARTZITE', 'Quartzite'), ('ANDESITE', 'Andesite'), ('DACITE', 'Dacite'),
    ('RHYOLITE', 'Rhyolite'), ('DIORITE', 'Diorite'), ('PERIDOTITE', 'Peridotite'), ('PEGMATITE', 'Pegmatite'),
    ('CHALK', 'Chalk'), ('CHERT', 'Chert'), ('MUDSTONE', 'Mudstone'), ('SILTSTONE', 'Siltstone'), ('MARL', 'Marl'),
    ('COQUINA', 'Coquina'), ('BANDED_IRON', 'Banded iron'), ('TRAVERTINE', 'Travertine'), ('TUFF', 'Tuff'),
    ('DOLOSTONE', 'Dolostone'), ('SERPENTINITE', 'Serpentinite'),
]
VARIANTS = ['bricks', 'smooth', 'chiseled']
# Other built tiles, after the stone variants
OTHER = ['THATCH', 'DAUB', 'DOOR_LOW', 'DOOR_TOP', 'BENCH_TOP', 'TORCH']


def tex_indices():
    """Tex enum values from src/blocks.h (name without TX_ -> index)."""
    src = open(os.path.join(ROOT, 'src', 'blocks.h')).read()
    body = src[src.index('enum Tex'):]
    body = body[body.index('{') + 1:body.index('};')]
    out, n = {}, 0
    for line in body.split('\n'):
        line = line.split('//')[0]
        for tok in line.split(','):
            tok = tok.strip()
            if not tok.startswith('TX_'): continue
            if '=' in tok:
                name, v = [t.strip() for t in tok.split('=')]
                if not v.isdigit():
                    continue  # (TX_NONE = 0xFFFF)
                n = int(v)
            else:
                name = tok
            out[name[3:]] = n
            n += 1
    return out


def _lum(c): return 0.3 * c[0] + 0.59 * c[1] + 0.11 * c[2]
def _mix(a, b, t): return tuple(int(round(a[i] * (1 - t) + b[i] * t)) for i in range(3))
def _scale(c, k): return tuple(max(0, min(255, int(round(v * k)))) for v in c)


def _base(img):
    px = img.load()
    cols = [px[x, y][:3] for y in range(16) for x in range(16)]
    mean = tuple(sum(c[i] for c in cols) // len(cols) for i in range(3))
    s = sorted(cols, key=_lum)
    return px, mean, s[len(s) // 8], s[len(s) * 7 // 8]


def bricks(img, seed):
    px, mean, dark, light = _base(img)
    mortar = _mix(_scale(dark, 0.7), (92, 80, 66), 0.35)  # warm mortar
    out = Image.new('RGBA', (16, 16)); o = out.load()
    r = random.Random(seed)
    tint = {}
    for y in range(16):
        row = y // 4; off = 4 if row % 2 else 0
        for x in range(16):
            bx = (x + off) % 16
            if y % 4 == 3 or bx % 8 == 7:
                o[x, y] = mortar + (255,)
                continue
            key = (row, (x + off) // 8)
            if key not in tint: tint[key] = 0.92 + r.random() * 0.14
            c = _mix(px[x, y][:3], mean, 0.45)
            c = _scale(c, tint[key])
            if y % 4 == 0: c = _scale(c, 1.08)          # light top edge of each brick
            elif y % 4 == 2: c = _scale(c, 0.94)        # shade under it
            o[x, y] = c + (255,)
    return out


def smooth(img, seed):
    px, mean, dark, light = _base(img)
    out = Image.new('RGBA', (16, 16)); o = out.load()
    for y in range(16):
        for x in range(16):
            c = _mix(px[x, y][:3], mean, 0.7)
            if x == 0 or y == 0: c = _scale(c, 1.1)
            elif x == 15 or y == 15: c = _scale(c, 0.82)
            o[x, y] = c + (255,)
    return out


def chiseled(img, seed):
    s = smooth(img, seed); o = s.load()
    _, mean, dark, light = _base(img)
    groove, hi = _scale(_mix(dark, mean, 0.3), 0.8), _scale(_mix(light, mean, 0.3), 1.12)
    for i in range(2, 14):  # carved frame
        o[i, 2] = groove + (255,); o[2, i] = groove + (255,)
        o[i, 13] = hi + (255,); o[13, i] = hi + (255,)
        o[i, 3] = hi + (255,) if 3 <= i <= 12 else o[i, 3]
    for y in range(16):  # a carved diamond in the middle
        for x in range(16):
            d = abs(x - 7.5) + abs(y - 7.5)
            if 3.0 <= d < 4.0: o[x, y] = (groove if y < 8 else hi) + (255,)
            elif d < 1.5: o[x, y] = groove + (255,)
    return s


def thatch():
    r = random.Random(41)
    ramp = [(120, 92, 44), (152, 118, 58), (182, 148, 78), (204, 172, 98)]
    out = Image.new('RGBA', (16, 16)); o = out.load()
    for x in range(16):
        base = r.randrange(4)
        for y in range(16):
            k = max(0, min(3, base + (1 if (y + x * 3) % 7 == 0 else 0) - (1 if (y // 4) % 2 and x % 3 == 0 else 0)))
            o[x, y] = ramp[k] + (255,)
    for x in range(16):  # tie lines across
        for y in (5, 11): o[x, y] = (100, 74, 36, 255)
    return out


def daub():
    r = random.Random(43)
    out = Image.new('RGBA', (16, 16)); o = out.load()
    for y in range(16):
        for x in range(16):
            v = r.random()
            c = (196, 172, 132) if v < 0.6 else (182, 156, 116) if v < 0.9 else (210, 190, 152)
            o[x, y] = c + (255,)
    for x in range(16):  # timber frame
        for y in (0, 15): o[x, y] = (86, 60, 38, 255)
    for y in range(16):
        o[0, y] = (86, 60, 38, 255); o[15, y] = (86, 60, 38, 255)
        xx = int(round(y * 15 / 15)); o[xx, y] = (98, 70, 44, 255)  # a diagonal brace
    return out


def door(upper):
    out = Image.new('RGBA', (16, 16)); o = out.load()
    wood = [(98, 70, 44), (122, 90, 56), (140, 106, 66)]
    for y in range(16):
        for x in range(16):
            c = wood[1] if (x // 4) % 2 else wood[2]
            if x % 4 == 0: c = wood[0]
            o[x, y] = c + (255,)
    for x in range(16):  # frame and a cross plank
        o[x, 0 if upper else 15] = (78, 56, 34, 255)
    for y in range(16):
        o[0, y] = (78, 56, 34, 255); o[15, y] = (78, 56, 34, 255)
    yb = 9 if upper else 6
    for x in range(1, 15): o[x, yb] = (84, 60, 36, 255); o[x, yb + 1] = (110, 80, 48, 255)
    if not upper:
        o[12, 2] = (201, 162, 90, 255); o[12, 3] = (160, 126, 66, 255)  # brass handle
    else:
        for y in range(3, 7):  # a small window slot
            for x in range(5, 11): o[x, y] = (46, 36, 28, 255)
    return out


def bench_top():
    out = Image.new('RGBA', (16, 16)); o = out.load()
    for y in range(16):
        for x in range(16):
            c = (150, 114, 70) if (y // 4) % 2 else (136, 102, 62)
            if y % 4 == 0: c = (104, 76, 46)
            o[x, y] = c + (255,)
    for i in range(3, 10): o[i, 12 - i // 2] = (70, 70, 74, 255)  # a saw on the board
    for i in range(10, 14): o[i, 7] = (120, 84, 50, 255)
    return out


def torch_head():
    out = Image.new('RGBA', (16, 16)); o = out.load()
    for y in range(16):
        for x in range(16):
            d = ((x - 7.5) ** 2 + (y - 9) ** 2) ** 0.5
            c = (255, 240, 170) if d < 3 else (250, 180, 70) if d < 5.5 else (200, 90, 40) if d < 8 else (120, 50, 30)
            o[x, y] = c + (255,)
    return out


def tiles(atlas, tex):
    """Built tiles in order (index i goes at BUILD_TILE0 + i), cut from the finished atlas."""
    def tile(name):
        i = tex[name]
        return atlas.crop(((i % 16) * 16, (i // 16) * 16, (i % 16) * 16 + 16, (i // 16) * 16 + 16)).convert('RGBA')
    out = []
    for k, (n, _) in enumerate(STONES):
        t = tile(n)
        out += [bricks(t, 100 + k), smooth(t, 200 + k), chiseled(t, 300 + k)]
    out += [thatch(), daub(), door(False), door(True), bench_top(), torch_head()]
    return out


def write_header():
    lines = ['// Generated by tools/building.py: the stones that get built versions, and the built tiles. Do not edit by hand.',
             '#pragma once', '#include "blocks.h"',
             'constexpr int BUILD_TILE0 = %d;  // stone k, variant v (0 bricks, 1 smooth, 2 chiseled): BUILD_TILE0 + 3k + v' % BUILD_TILE0,
             'constexpr int BUILD_STONES = %d;' % len(STONES),
             'static const BlockId BUILD_STONE_BLOCK[BUILD_STONES] = {' + ', '.join('B_' + n for n, _ in STONES) + '};',
             'static const char* const BUILD_STONE_NAME[BUILD_STONES] = {' + ', '.join('"%s"' % d for _, d in STONES) + '};']
    t = BUILD_TILE0 + 3 * len(STONES)
    lines.append('enum BuildTile { ' + ', '.join('BT_%s = %d' % (n, t + i) for i, n in enumerate(OTHER)) + ', BT_END };')
    with open(os.path.join(ROOT, 'src', 'build_data.h'), 'w') as f:
        f.write('\n'.join(lines) + '\n')


def count():
    return 3 * len(STONES) + len(OTHER)

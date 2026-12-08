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
OTHER = ['THATCH', 'DAUB', 'DOOR_LOW', 'DOOR_TOP', 'BENCH_TOP', 'TORCH',
         'GLASS', 'LANTERN', 'CHEST_TOP', 'CHEST_SIDE', 'BASKET', 'JAR', 'TRAPDOOR',
         'FARMLAND', 'FARMLAND_WET', 'SPROUT', 'SEEDLING', 'QUERN_TOP', 'QUERN_SIDE', 'FLOUR', 'BREAD',
         'HOE_STONE', 'HOE_COPPER', 'HOE_BRONZE', 'HOE_IRON',
         'SHEARS', 'ROD', 'CHISEL', 'SAW', 'SICKLE', 'CAST_NET', 'BUG_NET', 'SWARM', 'SKEP', 'SKEP_FULL',
         'LEAD', 'CROOK', 'BUCKET', 'BUCKET_WATER',
         'COMPOST', 'SCARECROW', 'COMPOST_BIN', 'APPLE', 'CHERRIES', 'OLIVES', 'NUTS', 'DATES', 'COCONUT', 'BANANA', 'HABITAT']
# Crops that can be planted (phase 8), in Block enum order from B_WILD_WHEAT: each gets a half-grown tile from its plant.
CROPS = ['WILD_WHEAT', 'WILD_BARLEY', 'FLAX', 'WILD_COTTON', 'WILD_POTATO', 'WILD_CARROT', 'WILD_BEANS', 'WILD_RICE',
         'WILD_MAIZE', 'WILD_SQUASH', 'SUGAR_CANE', 'COFFEE_BUSH', 'CACAO', 'WILD_GRAPES', 'HOPS']
# Woods that get their own planks (oak keeps the plain planks); found by the log's name in src/blocks.cpp.
SKIP_LOGS = ('Oak log', 'Mossy log', 'Hollow log', 'Charred log')


# The colour of each wood's boards (heartwood), by the log's name; a wood not listed is coloured from its bark.
WOOD_COLOUR = {
    'Birch log': (214, 192, 146), 'Pine log': (206, 170, 112), 'Acacia log': (184, 96, 52), 'Jungle log': (160, 110, 72),
    'Palm log': (176, 140, 96), 'Spruce log': (196, 160, 108), 'Cedar log': (176, 98, 62), 'Redwood log': (156, 70, 48),
    'Cypress log': (196, 164, 116), 'Maple log': (220, 190, 140), 'Beech log': (210, 166, 120), 'Cherry log': (170, 88, 60),
    'Olive log': (190, 160, 104), 'Cork oak log': (170, 132, 92), 'Eucalyptus log': (168, 92, 70), 'Baobab log': (200, 180, 148),
    'Mangrove log': (140, 62, 48), 'Joshua tree log': (190, 176, 140), 'Dragon tree log': (176, 120, 96),
    'Mahogany log': (128, 56, 40), 'Aspen log': (226, 210, 172), 'Juniper log': (182, 112, 82), 'Rubber tree log': (214, 196, 160),
    'Teak log': (170, 120, 64), 'Kapok log': (220, 200, 164), 'Poplar log': (216, 204, 160), 'Alder log': (196, 120, 80),
    'Apple log': (190, 136, 100), 'Hazel log': (204, 170, 128), 'Ash log': (220, 200, 158), 'Elm log': (168, 120, 82),
    'Linden log': (224, 204, 164), 'Chestnut log': (160, 110, 66), 'Walnut log': (98, 66, 46), 'Yew log': (190, 104, 60),
    'Hemlock log': (198, 168, 122), 'Ginkgo log': (222, 202, 150), 'Monkey puzzle log': (204, 176, 132),
    'Banyan log': (184, 152, 116), 'Date palm log': (164, 128, 88), 'Bristlecone pine log': (196, 150, 96),
    'Ebony log': (52, 40, 36),
}


def woods():
    """(log block name, top tile name) for each wood with its own planks, in blocks.cpp order."""
    import re
    src = open(os.path.join(ROOT, 'src', 'blocks.cpp')).read()
    out = []
    for m in re.finditer(r'\{"([^"]* log)", SH_CUBE, TX_(\w+), TX_(\w+)', src):
        if m.group(1) not in SKIP_LOGS and m.group(1) not in [w for w, _ in out]: out.append((m.group(1), m.group(3)))
    return out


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


def glass():
    out = Image.new('RGBA', (16, 16), (0, 0, 0, 0)); o = out.load()
    for i in range(16):
        for (x, y) in ((i, 0), (i, 15), (0, i), (15, i)): o[x, y] = (200, 222, 228, 255)
    for (x, y) in ((3, 4), (4, 3), (5, 2), (3, 5), (10, 12), (11, 11), (12, 10)): o[x, y] = (236, 246, 250, 255)  # glints
    return out


def lantern():
    out = Image.new('RGBA', (16, 16)); o = out.load()
    for y in range(16):
        for x in range(16):
            d = ((x - 7.5) ** 2 + (y - 8.5) ** 2) ** 0.5
            o[x, y] = ((255, 236, 160) if d < 3.5 else (246, 196, 96) if d < 6 else (214, 150, 70)) + (255,)
    for i in range(16):
        for (x, y) in ((i, 0), (i, 15), (0, i), (15, i), (7, i), (8, i)): o[x, y] = (70, 52, 34, 255)
    return out


def chest(top):
    out = Image.new('RGBA', (16, 16)); o = out.load()
    for y in range(16):
        for x in range(16):
            k = y if not top else x
            c = (146, 104, 58) if (k // 4) % 2 else (130, 92, 52)
            if k % 4 == 0: c = (96, 66, 38)
            o[x, y] = c + (255,)
    for i in range(16):
        for (x, y) in ((i, 0), (i, 15), (0, i), (15, i)): o[x, y] = (72, 48, 28, 255)
    if not top:
        for x in range(16): o[x, 6] = (72, 48, 28, 255)  # the lid's edge
        for (x, y) in ((7, 6), (8, 6), (7, 7), (8, 7), (7, 8), (8, 8)): o[x, y] = (186, 160, 110, 255)  # a bone toggle
    return out


def basket():
    out = Image.new('RGBA', (16, 16)); o = out.load()
    for y in range(16):
        for x in range(16):
            over = ((x // 2) + (y // 2)) % 2
            c = (196, 160, 92) if over else (160, 124, 66)
            if (x % 2 == 1 and not over) or (y % 2 == 1 and over): c = _scale(c, 0.82)
            o[x, y] = c + (255,)
    return out


def jar():
    r = random.Random(47)
    out = Image.new('RGBA', (16, 16)); o = out.load()
    for y in range(16):
        for x in range(16):
            v = r.random()
            c = (176, 98, 58) if v < 0.7 else (160, 86, 50) if v < 0.92 else (190, 112, 68)
            if y in (3, 12): c = (120, 64, 38)
            o[x, y] = c + (255,)
    return out


def trapdoor():
    out = door(False); o = out.load()
    for y in range(16):
        for x in range(16):
            if 4 <= x <= 11 and 4 <= y <= 11 and (x in (4, 11) or y in (4, 11)): o[x, y] = (84, 60, 36, 255)
    return out


def planks_for(plank, name, bark):
    """The plain plank tile coloured like the wood (WOOD_COLOUR, or the bark lightened)."""
    p, t = plank.load(), bark.load()
    if name in WOOD_COLOUR: want = WOOD_COLOUR[name]
    else:
        tc = [t[x, y] for x in range(16) for y in range(16)]
        want = _mix(tuple(sum(c[i] for c in tc) / len(tc) for i in range(3)), (220, 190, 140), 0.5)
    pc = [p[x, y] for x in range(16) for y in range(16)]
    have = sum(_lum(c) for c in pc) / len(pc)
    out = Image.new('RGBA', (16, 16)); o = out.load()
    for y in range(16):
        for x in range(16):
            k = _lum(p[x, y]) / max(1, have)
            o[x, y] = _scale(want, k) + (255,)
    return out


def farmland(dirt, wet):
    o = dirt.copy(); p = o.load()
    for y in range(16):
        for x in range(16):
            c = p[x, y][:3]
            c = _scale(c, 0.62 if wet else 0.85)
            if y % 4 == 0 or y % 4 == 3: c = _scale(c, 0.8)  # furrows
            p[x, y] = c + (255,)
    return o


def sprout(n):
    out = Image.new('RGBA', (16, 16), (0, 0, 0, 0)); o = out.load()
    r = random.Random(60 + n)
    stems = 3 if n == 0 else 6
    for i in range(stems):
        x = 3 + (i * 10) // max(1, stems - 1) if stems > 1 else 8
        h = (3 if n == 0 else 6) + r.randrange(2)
        for y in range(16 - h, 16): o[x, y] = (96, 156, 60, 255)
        o[x - 1 if x > 0 else x, 16 - h] = (124, 184, 72, 255)
        if n: o[min(15, x + 1), 16 - h + 2] = (110, 170, 66, 255)
    return out


def young(plant):
    """A crop half grown: its plant tile shrunk to the lower 60%, greener."""
    small = plant.resize((10, 10), Image.NEAREST)
    out = Image.new('RGBA', (16, 16), (0, 0, 0, 0))
    out.paste(small, (3, 6))
    p = out.load()
    for y in range(16):
        for x in range(16):
            c = p[x, y]
            if c[3] > 0: p[x, y] = _mix(c[:3], (90, 150, 60), 0.45) + (c[3],)
    return out


def quern(top):
    r = random.Random(71)
    out = Image.new('RGBA', (16, 16)); o = out.load()
    for y in range(16):
        for x in range(16):
            v = r.random()
            c = (148, 144, 136) if v < 0.7 else (128, 124, 118) if v < 0.9 else (168, 164, 156)
            if top:
                d = ((x - 7.5) ** 2 + (y - 7.5) ** 2) ** 0.5
                if d < 1.6: c = (60, 56, 52)
                elif abs(d - 5) < 0.5: c = _scale(c, 0.8)
                if 7 <= y <= 8 and 10 <= x <= 14: c = (120, 88, 52)  # the handle
            elif y in (7, 8): c = (100, 96, 90)  # the gap between the stones
            o[x, y] = c + (255,)
    return out


def flour():
    out = Image.new('RGBA', (16, 16), (0, 0, 0, 0)); o = out.load()
    for y in range(4, 15):
        for x in range(2, 14):
            if ((x - 7.5) / 6) ** 2 + ((y - 10) / 5) ** 2 < 1:
                o[x, y] = (222, 210, 180, 255) if y > 6 else (240, 232, 210, 255)
    for x in range(2, 14): o[x, 14] = (168, 132, 84, 255)  # the cloth it lies on
    return out


def bread():
    out = Image.new('RGBA', (16, 16), (0, 0, 0, 0)); o = out.load()
    for y in range(4, 14):
        for x in range(1, 15):
            if ((x - 7.5) / 7) ** 2 + ((y - 9) / 4.5) ** 2 < 1:
                c = (196, 132, 66) if y > 6 else (214, 156, 82)
                if (x + y) % 5 == 0 and y < 9: c = (236, 196, 132)  # the scored top
                o[x, y] = c + (255,)
    return out


def hoe(blade):
    """A hoe: a handle from lower left to upper right and a blade across its top."""
    out = Image.new('RGBA', (16, 16), (0, 0, 0, 0)); o = out.load()
    for i in range(2, 13):  # the handle
        o[i, 15 - i] = (122, 86, 50, 255); o[i + 1, 15 - i] = (96, 66, 38, 255)
    dark = _scale(blade, 0.7)
    for y in range(2, 8):  # the blade, hanging from the handle's top
        for x in range(9, 12):
            o[x, y] = (blade if x < 11 else dark) + (255,)
    for x in range(8, 13): o[x, 2] = dark + (255,)
    return out


def _sprite():
    out = Image.new('RGBA', (16, 16), (0, 0, 0, 0))
    return out, out.load()


def _line(o, x0, y0, x1, y1, c):
    n = max(abs(x1 - x0), abs(y1 - y0), 1)
    for i in range(n + 1):
        o[int(round(x0 + (x1 - x0) * i / n)), int(round(y0 + (y1 - y0) * i / n))] = c + (255,)


WOOD, WOOD_D, COPPER, METAL, CORD = (122, 86, 50), (90, 62, 36), (196, 120, 70), (160, 164, 172), (196, 176, 126)


def shears():
    out, o = _sprite()
    _line(o, 3, 2, 10, 11, COPPER); _line(o, 12, 2, 5, 11, _scale(COPPER, 0.8))
    for (cx, cy) in ((4, 13), (11, 13)):
        for a in range(-1, 2):
            o[cx + a, cy - 1] = WOOD + (255,); o[cx + a, cy + 1] = WOOD + (255,); o[cx - 1, cy + a] = WOOD + (255,); o[cx + 1, cy + a] = WOOD + (255,)
    return out


def rod():
    out, o = _sprite()
    _line(o, 1, 15, 13, 1, WOOD)
    _line(o, 13, 1, 14, 12, (220, 220, 210))
    o[14, 13] = (200, 60, 50, 255); o[14, 12] = (240, 240, 240, 255)  # the float
    return out


def chisel():
    out, o = _sprite()
    _line(o, 3, 13, 8, 8, WOOD); _line(o, 4, 13, 9, 8, WOOD_D)
    _line(o, 9, 7, 13, 3, COPPER); _line(o, 10, 7, 13, 4, _scale(COPPER, 0.8))
    return out


def saw():
    out, o = _sprite()
    for x in range(4, 15):
        for y in range(6, 10 if x < 13 else 8): o[x, y] = METAL + (255,)
    for x in range(4, 15, 2): o[x, 10 if x < 13 else 8] = _scale(METAL, 0.7) + (255,)
    for y in range(5, 12):
        for x in range(1, 4): o[x, y] = WOOD + (255,)
    o[2, 8] = (0, 0, 0, 0)
    return out


def sickle():
    out, o = _sprite()
    _line(o, 3, 14, 6, 10, WOOD)
    import math
    for i in range(18):
        a = math.pi * (0.75 + i / 14)
        x, y = 9 + 5 * math.cos(a), 7 + 5 * math.sin(a)
        if 0 <= x < 16 and 0 <= y < 16: o[int(x), int(y)] = (120, 118, 112, 255)
    return out


def cast_net():
    out, o = _sprite()
    for y in range(3, 15):
        w = (y - 2) // 2 + 1
        for x in range(8 - w, 8 + w):
            if (x + y) % 3 == 0 or (x - y) % 3 == 0: o[x, y] = CORD + (255,)
    for x in range(3, 14, 2): o[x, 14] = (110, 110, 110, 255)  # weights
    return out


def bug_net():
    out, o = _sprite()
    _line(o, 2, 15, 8, 9, WOOD)
    for y in range(2, 10):
        for x in range(8, 15):
            if ((x - 11) / 3.5) ** 2 + ((y - 5.5) / 4) ** 2 < 1:
                edge = ((x - 11) / 3.5) ** 2 + ((y - 5.5) / 4) ** 2 > 0.6
                o[x, y] = (230, 230, 220, 255) if edge or (x + y) % 2 == 0 else (0, 0, 0, 0)
    return out


def swarm():
    out, o = _sprite()
    r = random.Random(81)
    for i in range(14):
        x, y = 4 + r.randrange(9), 4 + r.randrange(9)
        o[x, y] = (230, 180, 40, 255); o[min(15, x + 1), y] = (40, 30, 20, 255)
    return out


def skep(full):
    out = Image.new('RGBA', (16, 16)); o = out.load()
    for y in range(16):
        for x in range(16):
            c = (200, 168, 104) if (y // 2) % 2 else (176, 144, 84)
            if (x + (y // 2) * 3) % 6 == 0: c = _scale(c, 0.85)
            o[x, y] = c + (255,)
    for y in range(11, 15):  # the entrance
        for x in range(6, 10):
            if y > 12 or 7 <= x <= 8: o[x, y] = (40, 30, 20, 255)
    if full:
        for (x, y) in ((5, 10), (10, 9), (9, 11), (4, 12), (11, 12)): o[x, y] = (230, 180, 40, 255)
    return out


def lead():
    out, o = _sprite()
    import math
    for i in range(40):
        a = i / 40 * 2 * math.pi
        x, y = 8 + 5 * math.cos(a), 7 + 4 * math.sin(a)
        o[int(x), int(y)] = CORD + (255,)
    _line(o, 8, 11, 6, 15, CORD)
    return out


def crook():
    out, o = _sprite()
    _line(o, 4, 15, 9, 4, WOOD)
    import math
    for i in range(14):
        a = math.pi * (1.0 + i / 13)
        o[int(11 + 2.5 * math.cos(a) + 0.5), int(4 + 2.5 * math.sin(a) + 0.5)] = WOOD + (255,)
    o[13, 5] = WOOD + (255,); o[13, 6] = WOOD + (255,)
    return out


def bucket(full):
    out, o = _sprite()
    for y in range(5, 15):
        w = 5 - (y - 5) // 4
        for x in range(8 - w, 8 + w):
            c = WOOD if (x % 3) else WOOD_D
            if y in (7, 12): c = (90, 90, 96)
            o[x, y] = c + (255,)
    if full:
        for x in range(4, 12): o[x, 5] = (70, 120, 200, 255)
    import math
    for i in range(16):
        a = math.pi * (1.0 + i / 15)
        o[int(8 + 4.5 * math.cos(a) + 0.5), int(5 + 4 * math.sin(a) + 0.5)] = (90, 90, 96, 255)
    return out


def compost():
    r = random.Random(91)
    out, o = _sprite()
    for y in range(6, 15):
        for x in range(2, 14):
            if ((x - 7.5) / 6) ** 2 + ((y - 11) / 4.5) ** 2 < 1:
                v = r.random()
                o[x, y] = ((70, 50, 32) if v < 0.6 else (90, 66, 40) if v < 0.85 else (100, 120, 50)) + (255,)
    return out


def scarecrow():
    out, o = _sprite()
    _line(o, 8, 4, 8, 15, WOOD); _line(o, 2, 7, 14, 7, WOOD)
    for y in range(1, 5):
        for x in range(6, 11): o[x, y] = (210, 180, 110, 255)  # a sack head
    o[7, 2] = (40, 30, 20, 255); o[9, 2] = (40, 30, 20, 255)
    for x in range(4, 14): o[x, 1] = (170, 130, 60, 255)  # straw hat brim
    for y in range(8, 12):
        for x in range(5, 12): o[x, y] = (120, 60, 50, 255)  # a coat
    return out


def habitat_board():  # a board with a carved animal track (and the post below it, for the icon)
    out, o = _sprite()
    _line(o, 8, 8, 8, 15, WOOD_D)
    for y in range(1, 9):
        for x in range(1, 15):
            o[x, y] = (WOOD_D if x in (1, 14) or y in (1, 8) else WOOD) + (255,)
    for (x, y) in ((5, 4), (7, 3), (9, 3), (11, 4), (6, 6), (7, 6), (8, 6), (9, 6), (10, 6), (7, 5), (8, 5), (9, 5)):
        o[x, y] = (60, 44, 28, 255)  # a paw print
    return out


def bin_side():
    out = Image.new('RGBA', (16, 16)); o = out.load()
    for y in range(16):
        for x in range(16):
            c = WOOD if (y // 4) % 2 else _scale(WOOD, 0.85)
            if y % 4 == 3: c = (60, 44, 28)  # gaps between the slats
            if x in (0, 15): c = WOOD_D
            o[x, y] = c + (255,)
    return out


def fruit(col, n, r0, leaf=True):
    out, o = _sprite()
    import math
    spots = [(8, 9)] if n == 1 else [(5, 9), (10, 8), (8, 12)][:n]
    for (cx, cy) in spots:
        for y in range(16):
            for x in range(16):
                d = math.hypot(x - cx, y - cy)
                if d < r0: o[x, y] = (_scale(col, 1.15) if x < cx and y < cy else col) + (255,)
    if leaf:
        cx, cy = spots[0]
        o[cx, cy - r0] = (90, 60, 30, 255); o[cx + 1, cy - r0 - 1] = (80, 150, 60, 255); o[cx + 2, cy - r0 - 1] = (80, 150, 60, 255)
    return out


def banana():
    out, o = _sprite()
    import math
    for i in range(3):
        for t in range(12):
            a = math.pi * (0.15 + t / 16)
            x, y = 8 + 6 * math.cos(a) - i, 4 + 8 * math.sin(a) - i
            o[int(x), int(y)] = (236, 210, 70, 255); o[int(x), int(y) + 1] = (210, 180, 50, 255)
    return out


def tiles(atlas, tex):
    """Built tiles in order (index i goes at BUILD_TILE0 + i), cut from the finished atlas."""
    def tile(name):
        i = tex[name]
        return atlas.crop(((i % 16) * 16, (i // 16) * 16, (i % 16) * 16 + 16, (i // 16) * 16 + 16)).convert('RGBA')
    out = []
    for k, (n, _) in enumerate(STONES):
        t = tile(n)
        sm = Image.open(os.path.join(ROOT, 'assets', 'tex', 'smooth_stone.png')).convert('RGBA') if n == 'STONE' else smooth(t, 200 + k)
        out += [bricks(t, 100 + k), sm, chiseled(t, 300 + k)]  # (plain smooth stone: the owner's own tile)
    out += [thatch(), daub(), door(False), door(True), bench_top(), torch_head(),
            glass(), lantern(), chest(True), chest(False), basket(), jar(), trapdoor(),
            farmland(tile('DIRT'), False), farmland(tile('DIRT'), True), sprout(0), sprout(1), quern(True), quern(False), flour(), bread(),
            hoe((150, 146, 140)), hoe((196, 120, 70)), hoe((190, 150, 80)), hoe((150, 154, 164)),
            shears(), rod(), chisel(), saw(), sickle(), cast_net(), bug_net(), swarm(), skep(False), skep(True),
            lead(), crook(), bucket(False), bucket(True),
            compost(), scarecrow(), bin_side(), fruit((200, 40, 40), 1, 4), fruit((170, 20, 40), 2, 2.5), fruit((90, 110, 50), 3, 2, False),
            fruit((150, 100, 60), 3, 2.2, False), fruit((120, 70, 40), 3, 2, False), fruit((110, 80, 50), 1, 5, False), banana(), habitat_board()]
    plank = tile('PLANKS')
    for name, bark in woods():
        out.append(planks_for(plank, name, tile(bark)))
    for c in CROPS:
        out.append(young(tile(c)))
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
    w = woods()
    lines.append('constexpr int BUILD_WOODS = %d;  // woods with their own planks: tile BT_WOOD0 + i' % len(w))
    lines.append('constexpr int BT_WOOD0 = BT_END;')
    lines.append('constexpr int BT_CROPY0 = BT_WOOD0 + BUILD_WOODS;  // crop c half grown (CROPS order from B_WILD_WHEAT)')
    lines.append('constexpr int FARM_CROPS = %d;' % len(CROPS))
    lines.append('static const char* const BUILD_WOOD_LOG[BUILD_WOODS] = {' + ', '.join('"%s"' % n for n, _ in w) + '};')
    with open(os.path.join(ROOT, 'src', 'build_data.h'), 'w') as f:
        f.write('\n'.join(lines) + '\n')


def count():
    return 3 * len(STONES) + len(OTHER) + len(woods()) + len(CROPS)

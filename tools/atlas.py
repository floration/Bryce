# Block atlas and item icons for the rebuilt game.
# Run: python tools/atlas.py [preview.png]   -> writes src/atlas_data.h (and an optional 8x preview)
#
# Block tiles come from the owner's final 16x16 set in assets/tex/. Tiles that set doesn't have yet
# (bedrock, pine bark, birch leaves, ground cover) are drawn here in the same flat 3-tone style and are
# provisional. Item icons are 16x16 pixel sprites below; they go in atlas rows 8-15.
import os, sys, random
from PIL import Image

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
TEX = os.path.join(ROOT, 'assets', 'tex')

def load(name):
    return Image.open(os.path.join(TEX, name + '.png')).convert('RGBA')

def blank():
    return Image.new('RGBA', (16, 16), (0, 0, 0, 0))

def recolor(img, ramp):
    # map the image's distinct shades (dark -> light) onto a new ramp
    px = img.load()
    shades = sorted({px[x, y][:3] for y in range(16) for x in range(16)}, key=lambda c: sum(c))
    out = blank()
    o = out.load()
    for y in range(16):
        for x in range(16):
            i = shades.index(px[x, y][:3])
            j = round(i * (len(ramp) - 1) / max(1, len(shades) - 1))
            o[x, y] = ramp[j] + (255,)
    return out

def noise_tile(ramp, seed, weights):
    r = random.Random(seed)
    img = blank()
    p = img.load()
    for y in range(16):
        for x in range(16):
            p[x, y] = r.choices(ramp, weights)[0] + (255,)
    return img

def bedrock():
    r = random.Random(17)
    ramp = [(42, 42, 46), (60, 60, 64), (82, 82, 86)]
    img = noise_tile(ramp, 17, [3, 4, 2])
    p = img.load()
    for _ in range(9):  # flat dark clusters
        cx, cy = r.randrange(16), r.randrange(16)
        for dy in range(-1, 2):
            for dx in range(-1, 2):
                if r.random() < 0.7: p[(cx + dx) % 16, (cy + dy) % 16] = ramp[0] + (255,)
    return img

def water():
    img = blank()
    p = img.load()
    for y in range(16):
        for x in range(16):
            v = (x * 3 + y * 5 + (x * y) % 7) % 11
            p[x, y] = ((52, 98, 160) if v < 6 else (62, 112, 176) if v < 9 else (84, 136, 196)) + (255,)
    return img

def sprite(rows, pal):
    img = blank()
    p = img.load()
    rows = [r for r in rows.strip('\n').split('\n')]
    for y, row in enumerate(rows[:16]):
        for x, ch in enumerate(row[:16]):
            if ch in pal: p[x, y] = pal[ch] + (255,)
    return img

GRASS = {'1': (60, 110, 32), '2': (82, 140, 44), '3': (108, 168, 58)}
TALLGRASS = sprite("""
................
................
.......3........
...3...2...3....
...2..32...2..3.
.3.2..2.2..2..2.
.2.21.2.2.32..2.
.2..2.2.2.2..12.
..2.2.2.2.2..2..
..2.212.212.2...
..12.2..2.2.2...
...2.2..2.212...
...212..2.2.2...
....2.2.212.2...
....2.2.2.2.2...
....2.2.2.2.2...""", GRASS)

REEDS = sprite("""
....b......b....
....B..b...B....
....B..B...B..b.
....B..B...B..B.
....b..B...b..B.
....2..b...2..b.
....2..2...2..2.
...12..2...2..2.
...2...2..12..2.
...2...21.2...2.
...2..12..2..12.
..12..2...2..2..
..2...2...21.2..
..2...2....2.2..
..2...2....2.2..
..2...2....2.2..""", dict(GRASS, b=(92, 62, 36), B=(120, 84, 50)))

STONE = {'o': (70, 70, 72), '1': (98, 98, 100), '2': (122, 122, 124), '3': (150, 150, 152)}
LOOSE = sprite("""
................
................
..o11o..........
.o1223o.........
.o1222o....oo...
..oooo....o12o..
..........o23o..
.....oo....oo...
....o122o.......
....o2233o......
.....oooo.......
...........o1o..
..oo......o122o.
.o12o......ooo..
..oo............
................""", STONE)

FLINT = {'o': (24, 24, 30), '1': (44, 44, 54), '2': (66, 68, 82), '3': (120, 124, 140), 'c': (200, 196, 180)}
FLINTS = sprite("""
................
...ccc..........
..c112c.........
..c1223c....cc..
...c113c...c12c.
....ccc....c13c.
............cc..
......ccc.......
.....c1123c.....
.....c1233c.....
......cc3c......
..cc.........c..
.c12c.......c1c.
.c13c......c123c
..cc........ccc.
................""", FLINT)

WOOD = {'o': (54, 36, 22), '1': (80, 56, 34), '2': (106, 76, 46), '3': (138, 102, 64)}
STICKS = sprite("""
................
................
..o.............
..o2o...........
...o23o......o..
....o23o....o3o.
.....o23o..o32o.
......o23oo32o..
.......o2332o...
.......o3322o...
......o23oo23o..
.....o32o..o23o.
....o32o....o2o.
...o32o......o..
...oo...........
................""", WOOD)

MUSH = {'r': (150, 64, 50), 'R': (168, 80, 62), 'w': (200, 186, 166), 's': (186, 176, 154), 'b': (120, 92, 66)}
MUSHROOMS = sprite("""
................
................
................
................
................
................
.........bb.....
........bbbb....
..rRr....ss.....
.rRwRr...ss.....
.rrrrr...ss.....
...s.....ss.....
...s....bbb.....
...s.....s......
...s.....s......
...s.....s......""", MUSH)
SHELF = sprite("""
................
................
................
....bbbbbbb.....
..bbbbbbbbbbb...
.bbbsbbbbbsbbb..
.bbbbbbbbbbbbb..
bbbbbbsbbbbbbbb.
bbbbbbbbbbbbbbb.
bbsbbbbbbbbsbbb.
bbbbbbbbbbbbbbb.
................
................
................
................
................""", {'b': (128, 100, 70), 's': (150, 122, 88)})

def flecks(base, cols, seed, n):
    # ore and mineral grains: small 1-3 pixel clusters in muted colours, spread evenly (no clumps)
    r = random.Random(seed)
    img = base.copy()
    p = img.load()
    for i in range(n):
        cx = (i % 4) * 4 + r.randrange(4); cy = (i // 4) * 4 % 16 + r.randrange(4)
        cells = [(0, 0)] + r.sample([(1, 0), (0, 1), (-1, 0), (0, -1), (1, 1)], r.randrange(0, 3))
        for dx, dy in cells:
            p[(cx + dx) % 16, (cy + dy) % 16] = r.choice(cols) + (255,)
    return img

def regreen(img, ramp):
    # green pixels onto another green ramp by brightness (soil left as it is)
    px = img.load()
    greens = sorted({px[x, y][:3] for y in range(16) for x in range(16) if px[x, y][1] > px[x, y][0] + 10}, key=sum)
    out = img.copy(); o = out.load()
    for y in range(16):
        for x in range(16):
            c = px[x, y][:3]
            if c in greens:
                j = round(greens.index(c) * (len(ramp) - 1) / max(1, len(greens) - 1))
                o[x, y] = ramp[j] + (255,)
    return out

def speckle_with(img, other, share, seed):
    # some pixels taken from another tile (sand showing through thin grass)
    import random
    r = random.Random(seed); out = img.copy(); o = out.load(); q = other.load()
    for y in range(16):
        for x in range(16):
            if r.random() < share: o[x, y] = q[x, y]
    return out

def soil_to(img, other):
    # the soil (non-green) pixels of a grass side swapped for another tile's
    px = img.load(); q = other.load(); out = img.copy(); o = out.load()
    for y in range(16):
        for x in range(16):
            c = px[x, y]
            if not (c[1] > c[0] + 10): o[x, y] = q[x, y]
    return out

def dry(img):
    # grass turned dry: green pixels onto a straw ramp by brightness, soil left as it is
    ramp = [(132, 124, 70), (150, 140, 80), (166, 156, 92), (180, 170, 104)]
    px = img.load()
    greens = sorted({px[x, y][:3] for y in range(16) for x in range(16) if px[x, y][1] > px[x, y][0] + 10}, key=sum)
    out = img.copy(); o = out.load()
    for y in range(16):
        for x in range(16):
            c = px[x, y][:3]
            if c in greens:
                j = round(greens.index(c) * (len(ramp) - 1) / max(1, len(greens) - 1))
                o[x, y] = ramp[j] + (255,)
    return out

def build_blocks():
    t = {}
    t['GRASS_TOP'] = load('grass_top'); t['GRASS_SIDE'] = load('grass_side'); t['DIRT'] = load('dirt')
    t['STONE'] = load('stone'); t['SAND'] = load('sand'); t['GRAVEL'] = load('gravel'); t['CLAY'] = load('clay')
    t['COBBLE'] = load('cobble'); t['LOG_SIDE'] = load('log_side'); t['LOG_TOP'] = load('log_top')
    t['BIRCH_SIDE'] = load('birch_side')
    t['PINE_SIDE'] = recolor(load('log_side'), [(58, 36, 26), (78, 50, 34), (98, 64, 44)])
    t['LEAVES'] = load('leaves')
    t['BIRCH_LEAVES'] = recolor(load('leaves'), [(70, 104, 34), (88, 124, 42), (110, 146, 54), (134, 168, 70)])
    t['NEEDLES'] = load('needles'); t['PLANKS'] = load('planks')
    t['BEDROCK'] = bedrock(); t['WATER'] = water()
    t['TALLGRASS'] = TALLGRASS; t['REEDS'] = REEDS; t['LOOSE_STONES'] = LOOSE; t['FLINT_PEBBLES'] = FLINTS
    t['STICKS'] = STICKS; t['SNOW'] = load('snow')
    # named rock: the stone texture on each rock's own low-contrast ramp
    stone = load('stone')
    t['GRANITE'] = flecks(recolor(stone, [(130, 114, 110), (146, 130, 125), (160, 144, 138)]),
                          [(108, 96, 94), (174, 158, 148), (120, 104, 102)], 31, 14)
    t['LIMESTONE'] = recolor(stone, [(166, 162, 146), (180, 176, 160), (194, 190, 174)])
    t['SANDSTONE'] = recolor(stone, [(174, 142, 98), (188, 156, 110), (200, 168, 122)])
    t['SLATE'] = recolor(stone, [(72, 78, 88), (83, 89, 99), (94, 100, 110)])
    t['BASALT'] = recolor(stone, [(54, 54, 58), (65, 65, 69), (76, 76, 80)])
    t['COAL_ORE'] = flecks(stone, [(58, 58, 60), (70, 70, 72)], 41, 12)
    t['COPPER_ORE'] = flecks(stone, [(98, 124, 110), (112, 136, 120), (146, 110, 86)], 43, 11)
    t['TIN_ORE'] = flecks(stone, [(162, 160, 152), (176, 174, 166)], 47, 11)
    t['IRON_ORE'] = flecks(stone, [(138, 100, 86), (152, 112, 94)], 53, 12)
    # the ore view's tiles: each ore in a bright colour of its own, so they're told apart at a glance
    t['XRAY_COAL'] = recolor(stone, [(96, 84, 128), (112, 100, 146), (128, 116, 164)])  # (violet: black is lost on the night sky)
    t['XRAY_COPPER'] = recolor(stone, [(200, 104, 46), (222, 128, 60), (240, 152, 80)])
    t['XRAY_TIN'] = recolor(stone, [(196, 204, 216), (218, 224, 236), (238, 242, 250)])
    t['XRAY_IRON'] = recolor(stone, [(150, 56, 42), (172, 72, 54), (194, 92, 68)])
    # the caves view: open air underground as pale stone, water below the sea as deep blue
    t['XRAY_CAVE'] = recolor(stone, [(170, 166, 156), (188, 184, 174), (204, 200, 190)])
    t['XRAY_WATER'] = recolor(stone, [(40, 84, 160), (50, 98, 178), (62, 112, 194)])
    t['AUTUMN_LEAVES'] = recolor(load('leaves'), [(120, 46, 22), (150, 64, 26), (182, 88, 34), (206, 116, 44)])
    t['GOLD_LEAVES'] = recolor(load('leaves'), [(130, 96, 22), (164, 126, 30), (196, 156, 40), (220, 184, 62)])
    # giant mushrooms (muted, low contrast like the rest), small floor mushrooms and bracket fungus
    t['MUSH_STEM'] = recolor(load('birch_side'), [(170, 160, 138), (184, 174, 152), (196, 188, 166), (206, 198, 178)])
    t['MUSH_CAP_RED'] = flecks(recolor(load('sand'), [(126, 50, 40), (138, 58, 46), (150, 66, 52), (160, 74, 58)]),
                               [(196, 178, 160), (184, 166, 148)], 61, 10)
    t['MUSH_CAP_BROWN'] = recolor(load('sand'), [(104, 80, 58), (114, 88, 64), (124, 96, 70), (134, 104, 76)])
    t['MUSHROOMS'] = MUSHROOMS
    t['SHELF_FUNGUS'] = SHELF
    # volcanic ground: glowing lava, glassy obsidian, black sand
    t['LAVA'] = flecks(recolor(stone, [(196, 70, 18), (220, 104, 24), (238, 140, 34), (250, 180, 60)]),
                       [(255, 222, 120), (150, 40, 14)], 71, 14)
    # deeper lava: hotter (brighter, whiter) the deeper
    t['LAVA2'] = flecks(recolor(stone, [(214, 96, 20), (236, 130, 30), (248, 166, 46), (255, 204, 84)]), [(255, 240, 160), (170, 60, 16)], 72, 14)
    t['LAVA3'] = flecks(recolor(stone, [(240, 160, 40), (250, 196, 70), (255, 226, 120), (255, 244, 180)]), [(255, 255, 230), (200, 100, 24)], 73, 14)
    t['LAVA4'] = flecks(recolor(stone, [(250, 220, 150), (255, 238, 196), (248, 248, 236), (230, 240, 255)]), [(255, 255, 255), (180, 200, 255)], 74, 16)
    t['OBSIDIAN'] = flecks(recolor(stone, [(22, 16, 30), (30, 22, 40), (38, 28, 52)]), [(70, 56, 96)], 73, 8)
    t['BLACK_SAND'] = recolor(load('sand'), [(46, 44, 44), (54, 52, 52), (62, 60, 60), (70, 68, 68), (78, 76, 76), (86, 84, 84)])
    t['MUD'] = recolor(load('dirt'), [(62, 50, 40), (68, 55, 44), (74, 60, 48), (80, 65, 52), (86, 70, 57), (92, 76, 62), (98, 82, 67)])
    t['DRY_GRASS_TOP'] = dry(load('grass_top'))
    t['DRY_GRASS_SIDE'] = dry(load('grass_side'))
    # ice: pale blue-white sea ice with faint cracks; deeper blue glacier (packed) ice
    t['ICE'] = flecks(recolor(load('snow'), [(170, 204, 232), (182, 214, 238), (194, 222, 242), (206, 230, 246)]), [(232, 244, 252), (150, 186, 220)], 75, 6)
    t['PACKED_ICE'] = flecks(recolor(stone, [(92, 138, 196), (106, 152, 206), (120, 166, 216)]), [(170, 204, 236)], 77, 6)
    # salt crust: bright white-grey with cracks of pale tan (dry salt flats)
    t['SALT'] = flecks(recolor(load('sand'), [(214, 212, 204), (224, 222, 214), (232, 230, 224), (240, 238, 232), (246, 244, 240), (250, 249, 246)]), [(196, 184, 160), (255, 255, 255)], 79, 7)
    # soils: rich loam under lush deep-green grass; sandy soil with thin grass and sand showing; dark peat
    t['LUSH_GRASS_TOP'] = regreen(load('grass_top'), [(46, 112, 40), (54, 126, 44), (62, 140, 50), (72, 152, 56)])
    t['LUSH_GRASS_SIDE'] = regreen(load('grass_side'), [(46, 112, 40), (54, 126, 44), (62, 140, 50), (72, 152, 56)])
    t['SANDY_GRASS_TOP'] = speckle_with(regreen(load('grass_top'), [(104, 140, 66), (118, 152, 74), (132, 162, 84), (146, 172, 94)]), load('sand'), 0.45, 81)
    t['SANDY_GRASS_SIDE'] = soil_to(regreen(load('grass_side'), [(104, 140, 66), (118, 152, 74), (132, 162, 84), (146, 172, 94)]), load('sand'))
    t['PEAT'] = flecks(recolor(load('dirt'), [(34, 24, 18), (40, 29, 22), (46, 34, 26), (52, 39, 30), (58, 44, 34), (64, 49, 38), (70, 54, 42)]), [(84, 70, 44), (28, 20, 14)], 83, 10)
    # hot ground: banded cream travertine (spring terraces, geyser sinter); bright sulfur crust; a vent's dark mouth
    trav = recolor(stone, [(196, 184, 156), (208, 196, 168), (220, 208, 182), (230, 220, 196)])
    tp = trav.load()
    for y in range(16):
        if y % 5 == 2:
            for x in range(16): r, g, b, a = tp[x, y]; tp[x, y] = (r - 26, g - 30, b - 34, a)
    t['TRAVERTINE'] = trav
    t['SULFUR'] = flecks(recolor(load('sand'), [(196, 170, 40), (212, 186, 48), (226, 200, 60), (236, 214, 80), (244, 226, 110), (250, 236, 140)]), [(150, 120, 30), (255, 248, 190)], 85, 10)
    g = trav.copy(); gp = g.load()
    for y in range(16):
        for x in range(16):
            d = ((x - 7.5) ** 2 + (y - 7.5) ** 2) ** 0.5
            if d < 3.2: gp[x, y] = (34, 44, 52, 255) if d < 2.2 else (120, 150, 156, 255)
            elif d < 5.2: r, gg, b, a = gp[x, y]; gp[x, y] = (min(255, r + 14), min(255, gg + 18), min(255, b + 24), a)
    t['GEYSER'] = g
    # volcanic: rusty black cinders full of holes; pale grey-buff tuff; soft grey ash
    t['SCORIA'] = flecks(recolor(load('gravel'), [(52, 30, 26), (66, 38, 30), (82, 46, 34), (98, 56, 40), (112, 64, 44)]), [(24, 16, 16), (140, 74, 46)], 87, 14)
    t['TUFF'] = flecks(recolor(stone, [(168, 160, 144), (178, 170, 154), (188, 180, 164), (198, 190, 174)]), [(140, 128, 112), (120, 110, 100)], 89, 9)
    # rusty gossan soil (iron-stained, over ore); glossy black tar with a faint sheen
    t['GOSSAN'] = flecks(recolor(load('dirt'), [(112, 52, 26), (128, 62, 30), (144, 74, 34), (158, 86, 40), (172, 98, 46), (184, 112, 54), (196, 128, 64)]), [(214, 150, 70), (90, 40, 22)], 91, 10)
    t['TAR'] = flecks(recolor(stone, [(14, 12, 12), (18, 16, 16), (22, 20, 20), (28, 26, 26)]), [(70, 66, 76), (46, 44, 52)], 93, 6)
    t['ASH'] = recolor(load('sand'), [(92, 90, 90), (100, 98, 98), (108, 106, 106), (116, 114, 112), (124, 122, 120), (132, 130, 128)])
    # named deposits: each told apart by colour and pattern in the host (saturated colour is kept for ores)
    basalt = t['BASALT']; lime = t['LIMESTONE']; gran = t['GRANITE']
    t['NATIVE_COPPER'] = flecks(flecks(basalt, [(196, 112, 58), (222, 140, 74)], 101, 9), [(150, 80, 44)], 102, 5)
    t['MALACHITE'] = flecks(recolor(stone, [(46, 120, 84), (58, 140, 98), (72, 158, 112)]), [(40, 92, 150), (120, 196, 150), (30, 84, 60)], 103, 12)
    t['TIN_GRAVEL'] = flecks(recolor(load('gravel'), [(62, 58, 56), (78, 74, 70), (96, 90, 86), (114, 108, 102), (130, 124, 118)]), [(34, 30, 30), (150, 140, 120)], 104, 12)
    t['BOG_IRON'] = flecks(recolor(load('dirt'), [(98, 58, 28), (112, 66, 30), (126, 76, 34), (140, 86, 38), (152, 96, 44), (164, 106, 50), (176, 118, 58)]), [(70, 40, 22), (196, 132, 64)], 105, 14)
    t['MAGNETITE'] = flecks(recolor(stone, [(40, 40, 46), (50, 50, 56), (60, 60, 66)]), [(110, 114, 126), (24, 24, 28)], 106, 12)
    t['FIRECLAY'] = recolor(load('clay'), [(176, 168, 150), (188, 180, 162), (198, 190, 172), (208, 200, 184)])
    t['FLINT_BAND'] = flecks(lime, [(44, 46, 54), (60, 62, 70), (30, 32, 38)], 107, 9)
    t['QUARTZ'] = flecks(recolor(stone, [(214, 212, 206), (226, 224, 220), (238, 236, 232)]), [(196, 190, 184), (250, 250, 250)], 108, 8)
    t['GALENA'] = flecks(lime, [(96, 100, 112), (124, 128, 140), (150, 154, 166)], 109, 12)
    t['SPHALERITE'] = flecks(lime, [(120, 74, 34), (92, 56, 26), (150, 98, 44)], 110, 12)
    t['XRAY_PBZN'] = recolor(stone, [(70, 140, 170), (90, 162, 190), (112, 184, 210)])
    t['XRAY_MINERAL'] = recolor(stone, [(150, 190, 110), (170, 208, 128), (190, 224, 148)])
    # the rest of the catalog
    gravel = load('gravel'); sand = load('sand'); dirt = load('dirt'); clay = load('clay'); slate = t['SLATE']
    def rc(img, ramp): return recolor(img, ramp)
    t['GOLD_GRAVEL'] = flecks(gravel, [(214, 176, 60), (236, 200, 84)], 121, 7)
    t['GOLD_ORE'] = flecks(t['QUARTZ'], [(222, 182, 60), (240, 206, 90), (190, 150, 50)], 122, 9)
    t['SILVER_ORE'] = flecks(stone, [(176, 180, 188), (204, 208, 214), (80, 84, 92)], 123, 12)
    t['PENTLANDITE'] = flecks(rc(stone, [(84, 92, 80), (96, 104, 92), (108, 116, 104)]), [(176, 156, 90), (196, 176, 104), (120, 90, 50)], 124, 12)
    t['LATERITE'] = flecks(rc(dirt, [(132, 54, 34), (146, 62, 38), (160, 72, 42), (172, 82, 48), (184, 92, 54), (196, 104, 60), (206, 116, 68)]), [(110, 120, 70), (90, 40, 26)], 125, 10)
    t['SCHEELITE'] = flecks(gran, [(226, 210, 160), (240, 226, 180), (200, 180, 130)], 126, 11)
    t['WOLFRAMITE'] = flecks(gran, [(40, 34, 32), (58, 50, 46), (24, 20, 20)], 127, 12)
    t['BAUXITE'] = flecks(rc(dirt, [(150, 92, 66), (164, 102, 72), (176, 112, 80), (188, 124, 88), (198, 136, 98), (208, 148, 110), (216, 160, 120)]), [(226, 196, 160), (120, 70, 50)], 128, 14)
    t['MAGNESITE'] = flecks(rc(stone, [(206, 204, 196), (218, 216, 210), (228, 226, 220)]), [(186, 182, 172)], 129, 8)
    t['CHROMITE'] = flecks(rc(stone, [(54, 60, 54), (64, 70, 64), (74, 80, 74)]), [(28, 26, 30), (40, 36, 40)], 130, 14)
    t['MANGANESE'] = flecks(stone, [(36, 30, 34), (52, 44, 50), (88, 70, 84)], 131, 13)
    t['MOLYBDENITE'] = flecks(gran, [(140, 146, 160), (166, 172, 186), (110, 116, 128)], 132, 12)
    t['SPODUMENE'] = flecks(rc(stone, [(196, 184, 188), (208, 196, 200), (220, 208, 212)]), [(214, 170, 190), (180, 200, 170)], 133, 10)
    t['BASTNASITE'] = flecks(rc(stone, [(176, 160, 132), (188, 172, 142), (198, 182, 152)]), [(180, 110, 60), (200, 130, 70)], 134, 12)
    t['PYROCHLORE'] = flecks(rc(stone, [(176, 160, 132), (188, 172, 142), (198, 182, 152)]), [(110, 70, 40), (140, 90, 50)], 135, 12)
    t['MONAZITE_SAND'] = flecks(sand, [(170, 120, 70), (190, 136, 80), (90, 70, 60)], 136, 14)
    t['REE_CLAY'] = flecks(rc(clay, [(196, 170, 150), (206, 180, 160), (214, 190, 170), (222, 198, 180)]), [(176, 120, 100), (230, 214, 196)], 137, 9)
    t['ILMENITE_SAND'] = flecks(rc(sand, [(76, 72, 72), (88, 84, 82), (100, 96, 92), (112, 108, 102), (124, 118, 112), (136, 130, 122)]), [(200, 190, 160), (40, 38, 40)], 138, 12)
    t['RUTILE'] = flecks(sand, [(140, 60, 30), (110, 40, 24), (170, 80, 40)], 139, 13)
    t['URANINITE'] = flecks(t['SANDSTONE'], [(60, 58, 50), (40, 40, 36), (150, 160, 80)], 140, 11)
    t['KAOLIN'] = rc(clay, [(214, 210, 200), (224, 220, 212), (232, 228, 220), (240, 236, 230)])
    t['MICA'] = flecks(rc(stone, [(150, 140, 120), (166, 156, 136), (180, 170, 150)]), [(220, 214, 190), (240, 236, 214), (120, 110, 90)], 141, 14)
    t['DOLOSTONE'] = rc(stone, [(176, 166, 150), (188, 178, 162), (200, 190, 174)])
    t['SILICA_SAND'] = rc(sand, [(222, 218, 206), (228, 224, 214), (234, 230, 220), (240, 236, 228), (244, 242, 234), (248, 246, 240)])
    t['FELDSPAR'] = flecks(rc(stone, [(206, 170, 150), (216, 182, 162), (226, 194, 174)]), [(236, 214, 196), (180, 140, 120)], 142, 10)
    t['GARNET'] = flecks(slate, [(140, 36, 40), (166, 50, 52), (110, 26, 32)], 143, 12)
    t['GRAPHITE'] = flecks(rc(stone, [(52, 54, 58), (62, 64, 68), (72, 74, 78)]), [(110, 112, 118), (36, 38, 40)], 144, 12)
    t['HALITE'] = flecks(rc(stone, [(214, 206, 206), (224, 216, 216), (234, 228, 228)]), [(200, 170, 170), (246, 244, 244)], 145, 8)
    t['BORAX'] = flecks(rc(sand, [(226, 226, 220), (232, 232, 226), (236, 236, 232), (240, 240, 236), (244, 244, 240), (248, 248, 246)]), [(200, 200, 190)], 146, 8)
    t['PHOSPHORITE'] = flecks(rc(stone, [(120, 110, 96), (132, 122, 106), (144, 134, 118)]), [(80, 72, 64), (170, 160, 140)], 147, 12)
    t['FLUORITE'] = flecks(lime, [(150, 90, 180), (110, 170, 140), (180, 120, 200)], 148, 12)
    t['GYPSUM'] = rc(stone, [(222, 218, 208), (230, 226, 218), (238, 236, 228)])
    t['TRONA'] = flecks(rc(sand, [(210, 204, 186), (216, 210, 192), (222, 216, 198), (228, 222, 206), (234, 228, 212), (240, 234, 220)]), [(190, 180, 150)], 149, 8)
    t['POTASH'] = flecks(rc(stone, [(190, 120, 110), (202, 132, 120), (214, 146, 132)]), [(230, 200, 190), (160, 90, 80)], 150, 10)
    t['KIMBERLITE'] = flecks(rc(stone, [(62, 84, 78), (72, 96, 88), (82, 106, 98)]), [(40, 56, 52), (140, 160, 150)], 151, 13)
    t['DIAMOND_GRAVEL'] = flecks(gravel, [(220, 236, 240), (250, 252, 255)], 152, 6)
    t['OIL_SAND'] = flecks(rc(t['SANDSTONE'], [(60, 48, 36), (72, 58, 44), (84, 68, 52)]), [(30, 24, 20), (100, 84, 64)], 153, 10)
    t['GAS_ROCK'] = flecks(t['SANDSTONE'], [(150, 150, 160), (130, 130, 140)], 154, 6)
    t['BRINE_ROCK'] = flecks(rc(t['SANDSTONE'], [(150, 140, 120), (160, 150, 130), (170, 160, 140)]), [(220, 220, 220), (110, 130, 140)], 155, 10)
    t['HOT_ROCK'] = flecks(rc(stone, [(110, 82, 72), (122, 90, 78), (134, 98, 84)]), [(190, 90, 50), (160, 70, 40)], 156, 10)
    t['CLEAR_QUARTZ'] = flecks(rc(stone, [(222, 230, 236), (232, 238, 244), (242, 246, 250)]), [(255, 255, 255), (200, 214, 224)], 157, 8)
    t['SERPENTINITE'] = flecks(rc(stone, [(70, 96, 74), (80, 108, 84), (90, 120, 94)]), [(120, 150, 110), (50, 70, 56)], 158, 10)
    t['CARBONATITE'] = flecks(rc(stone, [(180, 168, 150), (192, 180, 162), (204, 192, 174)]), [(150, 120, 90)], 159, 8)
    t['XRAY_FUEL'] = recolor(stone, [(60, 60, 60), (230, 200, 60), (250, 230, 120)])
    # deep rock bands
    def banded(img, dark, light, seed, period):
        # foliation: wavy light and dark bands across the tile
        rnd = random.Random(seed); out = img.copy(); px = out.load()
        ph = [rnd.random() * 6.28 for _ in range(2)]
        import math
        for y in range(16):
            for x in range(16):
                v = math.sin((y + 1.3 * math.sin(x / 3.0 + ph[0])) * 6.28 / period + ph[1])
                if v > 0.55: px[x, y] = light + (255,)
                elif v < -0.6: px[x, y] = dark + (255,)
        return out
    t['SCHIST'] = flecks(banded(rc(stone, [(104, 110, 104), (116, 122, 114), (128, 134, 124)]), (88, 94, 90), (150, 156, 146), 160, 4.0), [(188, 190, 176), (170, 176, 168)], 160, 12)
    t['GNEISS'] = banded(rc(stone, [(128, 120, 116), (140, 132, 126), (152, 144, 138)]), (70, 68, 72), (196, 186, 176), 161, 6.0)
    t['MARBLE'] = banded(rc(stone, [(214, 214, 208), (224, 224, 218), (234, 234, 228)]), (168, 170, 172), (244, 244, 240), 162, 9.0)
    t['GABBRO'] = flecks(rc(stone, [(44, 52, 48), (52, 60, 56), (60, 68, 62)]), [(150, 156, 150), (120, 128, 122), (30, 36, 34)], 163, 18)
    # cave decor
    import math
    def spikes(cols, seed, down, n=5):
        img = blank(); p = img.load(); r = random.Random(seed)
        for k in range(n):
            x0 = r.randint(1, 13); L = r.randint(6, 15); w = r.choice([1, 2])
            for i in range(L):
                y = i if down else 15 - i
                ww = max(0, round(w * (1 - i / L) + 0.4))
                for dx in range(-ww, ww + 1):
                    if 0 <= x0 + dx < 16: p[x0 + dx, y] = cols[min(len(cols) - 1, (i * len(cols)) // L)] + (255,)
        return img
    def strands(cols, seed, n=7):
        img = blank(); p = img.load(); r = random.Random(seed)
        for k in range(n):
            x = r.randint(0, 15); L = r.randint(6, 16)
            for y in range(L):
                if r.random() < 0.25: x = max(0, min(15, x + r.choice([-1, 1])))
                p[x, y] = r.choice(cols) + (255,)
        return img
    def caps(stem, cap, seed, n=3, top=False):
        img = blank(); p = img.load(); r = random.Random(seed)
        for k in range(n):
            x0 = r.randint(2, 13); hgt = r.randint(3, 7); cw = r.randint(1, 3)
            for y in range(15, 15 - hgt, -1): p[x0, y] = stem + (255,)
            yc = 15 - hgt
            for dx in range(-cw, cw + 1):
                for dy in (0, -1) if cw > 1 else (0,):
                    if 0 <= x0 + dx < 16 and 0 <= yc + dy < 16: p[x0 + dx, yc + dy] = cap + (255,)
        return img
    def balls(col, hi, seed, n=5):
        img = blank(); p = img.load(); r = random.Random(seed)
        for k in range(n):
            x0 = r.randint(2, 13); y0 = r.randint(10, 13); rr = r.choice([1, 2])
            for dx in range(-rr, rr + 1):
                for dy in range(-rr, rr + 1):
                    if dx * dx + dy * dy <= rr * rr + 1: p[x0 + dx, min(15, y0 + dy)] = (hi if dy < 0 else col) + (255,)
        return img
    t['MOSS'] = flecks(rc(stone, [(56, 96, 44), (70, 116, 52), (86, 136, 60), (100, 150, 70)]), [(120, 170, 80), (44, 70, 36)], 170, 14)
    t['MYCELIUM'] = flecks(rc(dirt, [(108, 92, 112), (122, 106, 126), (136, 120, 140), (150, 136, 152), (162, 150, 164), (174, 162, 176), (186, 176, 188)]), [(210, 204, 214), (90, 76, 96)], 171, 14)
    t['GLOWCAP'] = caps((210, 220, 200), (90, 240, 230), 172, 4)
    t['HANGING_ROOTS'] = strands([(120, 86, 56), (98, 70, 46), (140, 104, 70)], 173, 8)
    t['CAVE_VINES'] = strands([(52, 120, 44), (70, 150, 56), (40, 96, 36), (200, 170, 60)], 174, 7)
    t['GLOW_MOSS'] = flecks(rc(stone, [(40, 110, 100), (50, 140, 124), (70, 180, 156), (100, 220, 190)]), [(170, 255, 230), (30, 80, 70)], 175, 16)
    t['LICHEN'] = flecks(rc(stone, [(118, 126, 112), (130, 138, 122), (142, 150, 132)]), [(176, 186, 120), (200, 196, 150), (150, 170, 110)], 176, 22)
    t['ICICLE'] = spikes([(200, 230, 250), (170, 210, 240), (140, 190, 230)], 177, True, 6)
    t['BLUE_ICE'] = flecks(rc(stone, [(70, 130, 200), (86, 150, 216), (104, 170, 230), (130, 194, 242)]), [(200, 230, 255)], 178, 8)
    t['PERMAFROST'] = flecks(rc(dirt, [(96, 90, 88), (108, 104, 104), (122, 120, 124), (136, 136, 142), (150, 152, 160), (166, 170, 180), (186, 192, 204)]), [(220, 236, 250), (240, 248, 255)], 179, 18)
    t['FROST_CRYSTAL'] = spikes([(250, 252, 255), (210, 230, 250), (180, 210, 240)], 180, False, 6)
    t['PUFFBALL'] = balls((220, 214, 190), (246, 242, 226), 181, 5)
    t['AMETHYST'] = flecks(rc(stone, [(96, 60, 140), (116, 76, 166), (140, 98, 192), (168, 128, 220)]), [(214, 180, 250), (70, 40, 110)], 182, 14)
    t['CALCITE'] = flecks(rc(stone, [(206, 204, 196), (216, 214, 206), (226, 224, 218)]), [(240, 238, 232), (180, 176, 168)], 183, 10)
    t['CRYSTAL_SHARD'] = spikes([(230, 210, 255), (190, 150, 240), (150, 100, 210)], 184, False, 5)
    t['DRIPSTONE'] = flecks(rc(stone, [(150, 120, 92), (166, 136, 104), (182, 152, 118), (196, 168, 132)]), [(214, 190, 150), (120, 96, 72)], 185, 10)
    t['STALACTITE'] = spikes([(200, 176, 140), (176, 150, 116), (150, 124, 94)], 186, True, 4)
    t['FOSSIL'] = flecks(rc(stone, [(120, 116, 108), (134, 130, 122), (148, 144, 136)]), [(232, 226, 204), (220, 212, 186), (240, 236, 220)], 187, 26)
    t['SULFUR_CRYSTAL'] = spikes([(255, 250, 120), (240, 220, 60), (210, 180, 30)], 188, False, 6)
    t['ACID'] = flecks(rc(stone, [(120, 190, 40), (140, 210, 50), (166, 230, 70), (190, 244, 100)]), [(220, 255, 150)], 189, 8)
    def web(seed):
        img = blank(); p = img.load(); r = random.Random(seed); c = (226, 226, 230)
        for k in range(6):
            a = k * math.pi / 3 + r.random() * 0.3
            for i in range(9): x, y = int(8 + math.cos(a) * i), int(8 + math.sin(a) * i); p[max(0, min(15, x)), max(0, min(15, y))] = c + (255,)
        for rad in (3, 6):
            for k in range(36):
                a = k * math.pi / 18; x, y = int(8 + math.cos(a) * rad), int(8 + math.sin(a) * rad)
                if r.random() < 0.8: p[max(0, min(15, x)), max(0, min(15, y))] = (200, 200, 206, 255)
        return img
    t['WEB'] = web(190)
    t['RESIN'] = flecks(rc(stone, [(140, 100, 40), (166, 120, 48), (190, 142, 60), (212, 166, 80)]), [(236, 196, 110), (110, 76, 30)], 191, 12)
    t['EGGS'] = balls((214, 220, 190), (240, 244, 222), 192, 7)
    t['BONES'] = strands([(232, 226, 206), (214, 206, 184)], 193, 0)
    _bp = t['BONES'].load(); _r = random.Random(194)
    for k in range(4):
        x0, y0, L = _r.randint(1, 10), _r.randint(9, 14), _r.randint(4, 7)
        for i in range(L): _bp[min(15, x0 + i), y0] = (232, 226, 206, 255)
        _bp[x0, max(0, y0 - 1)] = (240, 236, 220, 255); _bp[min(15, x0 + L - 1), max(0, y0 - 1)] = (240, 236, 220, 255)
    for k in range(2):
        x0 = _r.randint(3, 11)
        for dx in range(-2, 3):
            for dy in range(-2, 2):
                if dx * dx + dy * dy <= 4: _bp[x0 + dx, 11 + dy] = (236, 230, 212, 255)
        _bp[x0 - 1, 11] = (40, 36, 30, 255); _bp[x0 + 1, 11] = (40, 36, 30, 255)
    t['BLIGHT'] = flecks(rc(dirt, [(60, 40, 60), (76, 50, 76), (92, 60, 90), (108, 72, 104), (124, 86, 112), (140, 100, 120), (156, 116, 130)]), [(180, 220, 80), (130, 180, 50), (40, 26, 40)], 195, 18)
    def plants(cols, seed, n=7, hmin=4, hmax=12, lean=0.3):
        img = blank(); p = img.load(); r = random.Random(seed)
        for k in range(n):
            x = r.randint(1, 14); L = r.randint(hmin, hmax)
            for i in range(L):
                y = 15 - i
                if r.random() < lean: x = max(0, min(15, x + r.choice([-1, 1])))
                p[x, y] = r.choice(cols) + (255,)
        return img
    def flowers(stem, petal, seed, n=6, hmin=4, hmax=10):
        img = plants([stem, (stem[0] - 15, stem[1] - 20, stem[2] - 10)], seed, n * 2, 3, hmax - 2, 0.2); p = img.load(); r = random.Random(seed + 1)
        for k in range(n):
            x, y = r.randint(2, 13), 15 - r.randint(hmin, hmax)
            for dx, dy in ((0, 0), (1, 0), (-1, 0), (0, 1), (0, -1)):
                c = (250, 240, 120) if (dx, dy) == (0, 0) and petal != (250, 220, 60) else petal
                p[x + dx, max(0, y + dy)] = c + (255,)
        return img
    def bush(cols, seed, dots=None):
        img = blank(); p = img.load(); r = random.Random(seed)
        for y in range(4, 16):
            for x in range(16):
                dx, dy = (x - 7.5) / 7.5, (y - 10.5) / 5.5
                if dx * dx + dy * dy < 1 - r.random() * 0.25: p[x, y] = r.choice(cols) + (255,)
        if dots:
            for k in range(9): p[r.randint(2, 13), r.randint(6, 14)] = r.choice(dots) + (255,)
        return img
    t['FERN'] = plants([(60, 130, 50), (74, 150, 60), (50, 110, 42), (90, 160, 70)], 201, 11, 5, 13, 0.45)
    t['FLOWERS_Y'] = flowers((70, 130, 50), (250, 220, 60), 202)
    t['FLOWERS_R'] = flowers((70, 130, 50), (220, 50, 50), 203)
    t['FLOWERS_B'] = flowers((70, 130, 50), (90, 110, 230), 204)
    t['HEATHER'] = plants([(150, 90, 160), (170, 110, 180), (110, 70, 100), (80, 100, 60)], 205, 14, 3, 8, 0.4)
    t['BERRY_BUSH'] = bush([(46, 100, 40), (60, 120, 50), (38, 86, 34)], 206, [(200, 30, 50), (60, 40, 140)])
    t['SHRUB'] = bush([(70, 120, 50), (86, 140, 60), (56, 100, 42), (100, 150, 70)], 207)
    t['DEAD_BUSH'] = plants([(140, 104, 60), (120, 86, 50), (160, 124, 76)], 208, 9, 4, 11, 0.6)
    t['CACTUS'] = flecks(rc(t['LEAVES'] if False else load('sand'), [(40, 110, 50), (48, 124, 56), (56, 136, 62), (64, 148, 70), (72, 156, 76)]), [(230, 230, 200), (30, 80, 36)], 209, 12)
    t['SUCCULENT'] = caps((80, 140, 90), (110, 170, 120), 210, 5)
    t['LILY_PAD'] = bush([(50, 130, 50), (64, 150, 60), (40, 110, 44)], 211, [(240, 200, 220), (250, 250, 250)])
    t['SEAGRASS_BED'] = flecks(rc(load('sand'), [(120, 140, 80), (110, 130, 70), (130, 150, 90), (100, 124, 64), (140, 156, 100)]), [(50, 130, 60), (40, 110, 50), (70, 150, 70)], 212, 26)
    t['CORAL_RED'] = flecks(rc(load('gravel'), [(170, 50, 70), (190, 64, 84), (210, 84, 96), (230, 110, 120), (150, 40, 60)]), [(250, 160, 170), (110, 30, 40)], 213, 22)
    t['CORAL_YELLOW'] = flecks(rc(load('gravel'), [(200, 160, 40), (214, 176, 50), (226, 190, 70), (240, 206, 96), (180, 140, 34)]), [(250, 230, 150), (140, 100, 20)], 214, 22)
    t['ACACIA_SIDE'] = recolor(load('log_side'), [(92, 80, 70), (120, 104, 90), (146, 126, 108)])
    t['ACACIA_LEAVES'] = recolor(load('leaves'), [(70, 90, 30), (96, 118, 40), (120, 140, 52), (140, 156, 64), (160, 170, 80)])
    t['JUNGLE_SIDE'] = recolor(load('log_side'), [(60, 44, 24), (84, 62, 34), (104, 80, 44)])
    t['JUNGLE_LEAVES'] = recolor(load('leaves'), [(20, 70, 20), (30, 92, 28), (40, 112, 36), (52, 130, 44), (66, 148, 52)])
    t['WILLOW_LEAVES'] = recolor(load('leaves'), [(90, 120, 50), (112, 142, 62), (134, 162, 76), (154, 180, 92), (172, 196, 110)])
    t['PALM_SIDE'] = recolor(load('birch_side'), [(120, 96, 62), (150, 122, 80), (176, 148, 100), (200, 172, 124)])
    t['PALM_LEAVES'] = recolor(load('leaves'), [(40, 110, 30), (56, 136, 40), (72, 156, 50), (92, 176, 62), (110, 190, 76)])

    # round 2 geodiversity: lava rocks, columns, ash, glass, crystals, sea floor, contact and weathered rock
    def pattern(ramp, f):
        img = Image.new('RGBA', (16, 16)); px = img.load()
        for y in range(16):
            for x in range(16):
                v = max(0, min(len(ramp) - 1, int(f(x, y))))
                px[x, y] = ramp[v] + (255,)
        return img
    import math
    rnd = random.Random(301)
    t['PAHOEHOE'] = pattern([(30, 28, 30), (44, 40, 42), (60, 54, 54), (80, 72, 70)], lambda x, y: 1.6 + 1.4 * math.sin((x * 0.9 + 3 * math.sin(y * 0.7)) ) + rnd.random() * 0.6)
    t['AA'] = flecks(rc(load('gravel'), [(40, 34, 32), (56, 46, 42), (72, 58, 52), (90, 70, 60)]), [(120, 50, 36), (20, 18, 18)], 302, 18)
    t['COLUMN_BASALT_TOP'] = pattern([(26, 26, 30), (46, 46, 52), (62, 62, 68)], lambda x, y: 0 if (x % 8 == 0 or (y + (4 if (x // 8) % 2 else 0)) % 8 == 0) else 1 + rnd.random() * 1.2)
    t['COLUMN_BASALT'] = pattern([(26, 26, 30), (46, 46, 52), (62, 62, 68)], lambda x, y: 0 if x % 5 == 0 or (y == (x // 5 * 7) % 16) else 1 + rnd.random() * 1.2)
    t['PILLOW_BASALT'] = pattern([(24, 30, 30), (40, 50, 48), (56, 68, 64), (74, 86, 80)], lambda x, y: (lambda cx, cy: 3 - 3 * min(1, math.hypot((x % 8) - 3.5, (y % 6) - 2.5) / 4.2))(0, 0) + rnd.random() * 0.4)
    t['PUMICE'] = flecks(rc(load('sand'), [(196, 192, 180), (208, 204, 194), (220, 216, 206), (184, 180, 168)]), [(150, 146, 136), (120, 116, 108)], 303, 30)
    t['PETRIFIED_WOOD'] = pattern([(120, 70, 50), (150, 96, 64), (176, 120, 80), (200, 150, 110), (150, 120, 140)], lambda x, y: 2 + 1.5 * math.sin(math.hypot(x - 7.5, y - 7.5) * 1.3) + rnd.random() * 0.8)
    t['FULGURITE'] = flecks(rc(load('sand'), [(170, 160, 130), (150, 140, 110), (190, 180, 150)]), [(60, 56, 50), (230, 230, 220), (90, 120, 110)], 304, 24)
    t['IMPACT_GLASS'] = pattern([(30, 70, 40), (50, 100, 60), (80, 140, 90), (140, 200, 150)], lambda x, y: 1 + 1.5 * math.sin(x * 0.7 + y * 0.4) + (2 if rnd.random() < 0.06 else 0))
    t['SELENITE'] = pattern([(200, 204, 210), (220, 224, 230), (236, 240, 246), (250, 252, 255)], lambda x, y: 1.5 + 1.4 * math.sin((x - y) * 0.6) + rnd.random() * 0.5)
    t['NODULES'] = flecks(rc(load('sand'), [(120, 110, 96), (130, 120, 104), (110, 100, 88)]), [(30, 26, 24), (44, 38, 34), (20, 18, 18)], 305, 40)
    t['HORNFELS'] = flecks(rc(stone, [(70, 64, 68), (82, 76, 80), (94, 88, 92)]), [(120, 100, 110), (50, 46, 50)], 306, 12)
    t['SAPROLITE'] = flecks(rc(load('clay'), [(176, 120, 90), (190, 136, 100), (204, 150, 110), (160, 110, 84)]), [(230, 220, 200), (120, 80, 60)], 307, 20)
    t['RED_SANDSTONE'] = pattern([(150, 70, 44), (170, 86, 54), (186, 100, 64), (200, 116, 76)], lambda x, y: 1.5 + 1.2 * math.sin(y * 1.1 + x * 0.15) + rnd.random() * 0.8)
    t['SEPTARIAN'] = pattern([(110, 100, 86), (140, 128, 110), (210, 170, 90), (230, 200, 120)], lambda x, y: (3 if (abs((x * 3 + y * 5) % 11 - 5) < 1 or abs((x * 5 - y * 3) % 13 - 6) < 1) else 0) + rnd.random() * 1.6)
    t['REACTOR_ORE'] = flecks(rc(load('sand'), [(150, 140, 90), (160, 150, 96), (140, 130, 84)]), [(120, 255, 120), (60, 220, 90), (200, 255, 160)], 308, 22)
    def liquid(c0, c1, c2, sd):
        rr = random.Random(sd)
        return pattern([c0, c1, c2], lambda x, y: 1 + 0.9 * math.sin(x * 0.8 + y * 0.35 + sd) + rr.random() * 0.6)
    t['SALT_WATER'] = liquid((36, 82, 140), (46, 96, 158), (70, 124, 184), 1)
    t['BRACKISH_WATER'] = liquid((50, 90, 100), (62, 104, 112), (84, 126, 130), 2)
    t['MUDDY_WATER'] = liquid((96, 80, 52), (112, 94, 62), (134, 114, 80), 3)
    t['MUD_POOL'] = liquid((66, 48, 32), (80, 60, 40), (98, 76, 52), 4)
    t['TAR_POOL'] = liquid((14, 12, 12), (22, 20, 20), (44, 42, 46), 5)
    t['CRUDE_OIL'] = liquid((24, 18, 12), (36, 28, 18), (70, 56, 80), 6)
    t['BRINE'] = liquid((84, 112, 108), (100, 128, 122), (190, 200, 196), 7)
    t['SLUSH'] = liquid((170, 186, 200), (190, 204, 216), (220, 230, 240), 8)
    t['HOT_WATER'] = liquid((70, 140, 150), (86, 160, 166), (150, 200, 200), 9)
    t['QUICKSAND'] = flecks(rc(load('sand'), [(150, 130, 88), (164, 144, 98), (178, 158, 110)]), [(120, 100, 70)], 309, 18)
    t['LOAM'] = flecks(rc(load('dirt'), [(92, 66, 44), (104, 76, 50), (116, 86, 58)]), [(70, 50, 34), (130, 100, 70)], 310, 16)
    t['SILT'] = flecks(rc(load('dirt'), [(140, 124, 100), (152, 136, 110), (164, 148, 122)]), [(120, 106, 86)], 311, 10)
    t['CLAY_SOIL'] = flecks(rc(load('dirt'), [(120, 76, 52), (134, 88, 60), (146, 100, 68)]), [(170, 120, 90), (96, 60, 40)], 312, 14)
    t['SHALE'] = pattern([(70, 70, 72), (80, 80, 82), (92, 92, 94), (104, 102, 100)], lambda x, y: 1.5 + 1.3 * math.sin(y * 2.2 + x * 0.1) + rnd.random() * 0.6)
    t['CONGLOMERATE'] = flecks(flecks(rc(stone, [(150, 130, 104), (160, 140, 112), (140, 120, 96)]), [(110, 104, 100), (180, 170, 160), (90, 80, 70)], 313, 26), [(200, 190, 176)], 314, 10)
    t['QUARTZITE'] = flecks(rc(stone, [(206, 196, 188), (216, 208, 200), (226, 218, 212)]), [(240, 230, 226), (190, 170, 160)], 315, 14)
    t['SCREE'] = flecks(rc(load('gravel'), [(110, 108, 104), (126, 124, 120), (142, 140, 136)]), [(80, 78, 76), (170, 168, 164)], 316, 30)
    t['REGOLITH'] = flecks(rc(load('gravel'), [(130, 110, 90), (144, 124, 100), (156, 136, 112)]), [(100, 90, 80), (180, 160, 130)], 317, 22)
    t['SHELLS'] = sprite("""
................
..aa.......bb...
.a12a.....b12b..
.a122a....b23b..
..a2a......bb...
...a............
.........cc.....
....bb..c11c....
...b12b.c12c....
...b23b..cc.....
....bb.......aa.
............a12a
..cc........a23a
.c12c........aa.
..cc............
................""", {'a': (200, 180, 160), '1': (250, 240, 226), '2': (230, 210, 190), '3': (196, 170, 150), 'b': (190, 150, 140), 'c': (170, 160, 150)})
    t['DRIFTWOOD'] = pattern([(150, 140, 126), (170, 160, 146), (190, 182, 168), (210, 204, 192)], lambda x, y: 1.5 + 1.2 * math.sin(x * 1.4 + y * 0.12) + rnd.random() * 0.7)

    # the plant roster (tools/plants.py): bark, foliage, shrubs and flowers
    import plants as PL
    for (n, _nm, base, ramp) in PL.BARK + PL.BARK2:
        t[n + '_BARK'] = recolor(load('log_side' if base == 'log' else 'birch_side'), ramp)
    for (n, _nm, base, ramp) in PL.LEAF + PL.LEAF2:
        img = recolor(load(base), ramp)
        if n == 'CHERRY_BLOSSOM': img = flecks(img, [(90, 130, 60), (110, 70, 60)], 330, 10)
        if n == 'JOSHUA_LEAVES' or n == 'DRAGON_LEAVES': img = flecks(img, [ramp[0]], 331, 14)
        t[n] = img
    def twigs(cols, seed, dots):
        img = plants(cols, seed, 12, 5, 13, 0.5); p = img.load(); r = random.Random(seed + 5)
        if dots:
            for k in range(10):
                x, y = r.randint(1, 14), r.randint(2, 12)
                if p[x, y][3] or r.random() < 0.5: p[x, y] = r.choice(dots) + (255,)
        return img
    def spikesP(cols, seed, dots, hmin=7, hmax=14):
        img = plants(cols, seed, 13, hmin, hmax, 0.1); p = img.load(); r = random.Random(seed + 7)
        for x in range(16):
            col = [y for y in range(16) if p[x, y][3]]
            if not col: continue
            top = min(col)
            for y in range(top, min(16, top + r.randint(3, 6))): p[x, y] = r.choice(dots) + (255,)
        return img
    def rosette(cols, seed, dots):
        img = blank(); p = img.load(); r = random.Random(seed)
        for k in range(9):
            a = math.pi * (0.1 + 0.8 * k / 8)
            for i in range(1, 8):
                x = int(round(7.5 + math.cos(a) * i)); y = int(round(15 - math.sin(a) * i * 1.1))
                if 0 <= x < 16 and 0 <= y < 16: p[x, y] = r.choice(cols) + (255,)
        for y in range(2, 9):
            p[7, y] = (110, 120, 90, 255); p[8, y] = (96, 106, 80, 255)
        if dots:
            for y in range(1, 5): p[7 + (y & 1), y] = dots[0] + (255,)
        return img
    def dome(cols, seed, dots):
        img = blank(); p = img.load(); r = random.Random(seed)
        for y in range(9, 16):
            for x in range(16):
                dx, dy = (x - 7.5) / 7.8, (y - 15.5) / 6.5
                if dx * dx + dy * dy < 1 - r.random() * 0.15: p[x, y] = r.choice(cols) + (255,)
        if dots:
            for k in range(8): p[r.randint(2, 13), r.randint(10, 14)] = r.choice(dots) + (255,)
        return img
    def reedsP(cols, seed, dots):
        img = plants(cols, seed, 9, 10, 15, 0.08); p = img.load(); r = random.Random(seed + 9)
        for x in range(16):
            col = [y for y in range(16) if p[x, y][3]]
            if col and dots:
                top = min(col)
                for dx in (-1, 0, 1):
                    if 0 <= x + dx < 16: p[x + dx, top] = dots[0] + (255,)
        return img
    for i, (n, _nm, kind, cols, dots) in enumerate(PL.SHRUB):
        sd = 340 + i
        if kind == 'bush': t[n] = bush(cols, sd, dots)
        elif kind == 'twigs': t[n] = twigs(cols, sd, dots)
        elif kind == 'spikes': t[n] = spikesP(cols, sd, dots)
        elif kind == 'rosette': t[n] = rosette(cols, sd, dots)
        elif kind == 'dome': t[n] = dome(cols, sd, dots)
        else: t[n] = reedsP(cols, sd, dots)
    stem = (70, 130, 50)
    def bells(petals, seed):
        img = plants([stem, (56, 110, 40)], seed, 7, 5, 12, 0.25); p = img.load(); r = random.Random(seed + 3)
        for k in range(6):
            x, y = r.randint(2, 13), r.randint(3, 9)
            c = r.choice(petals)
            p[x, y] = c + (255,); p[x, y + 1] = c + (255,); p[x - 1, y + 1] = c + (255,); p[x + 1, y + 1] = c + (255,)
        return img
    def big(petals, seed):
        img = blank(); p = img.load(); r = random.Random(seed)
        for x in (5, 11):
            for y in range(6, 16): p[x, y] = stem + (255,)
            for dx in range(-2, 3):
                for dy in range(-2, 3):
                    if dx * dx + dy * dy <= 5: p[x + dx, 5 + dy - (2 if x == 11 else 0)] = (petals[0] if dx * dx + dy * dy > 1 else (petals[1] if petals[1][2] > 150 else (90, 60, 30))) + (255,)
        for y in (10, 12): p[4, y] = (60, 120, 44, 255); p[12, y] = (60, 120, 44, 255)
        return img
    def tufts(petals, seed):
        img = plants([(110, 130, 70), (96, 116, 60)], seed, 10, 3, 11, 0.15); p = img.load(); r = random.Random(seed + 4)
        for k in range(7):
            x, y = r.randint(1, 14), r.randint(2, 7)
            for dx, dy in ((0, 0), (1, 0), (0, 1), (1, 1)):
                if r.random() < 0.85: p[min(15, x + dx), y + dy] = r.choice(petals) + (255,)
        return img
    def low(petals, seed):
        img = plants([stem, (56, 110, 40)], seed, 12, 2, 6, 0.35); p = img.load(); r = random.Random(seed + 6)
        for k in range(9):
            x, y = r.randint(1, 14), r.randint(9, 13)
            p[x, y] = r.choice(petals) + (255,)
            if r.random() < 0.5: p[x + (1 if x < 15 else -1), y] = r.choice(petals) + (255,)
        return img
    for i, (n, _nm, kind, petals) in enumerate(PL.FLOWER):
        sd = 370 + i
        if kind == 'cups':
            img = flowers(stem, petals[0], sd)
            if len(petals) > 1:
                p = img.load(); r = random.Random(sd)
                for y in range(16):
                    for x in range(16):
                        if p[x, y][:3] == petals[0] and r.random() < 0.3: p[x, y] = petals[1] + (255,)
            t[n] = img
        elif kind == 'spikes': t[n] = spikesP([stem, (56, 110, 40)], sd, petals, 6, 13)
        elif kind == 'bells': t[n] = bells(petals, sd)
        elif kind == 'big': t[n] = big(petals, sd)
        elif kind == 'tufts': t[n] = tufts(petals, sd)
        else: t[n] = low(petals, sd)
    # batch 2: saplings, grasses, crops, water life, cave plants, mushrooms
    def C(c): return tuple(c) + (255,)
    def sapling(leaf, stemc, seed):
        img = blank(); p = img.load(); r = random.Random(seed)
        for y in range(8, 16): p[7, y] = C(stemc)
        p[8, 12] = C(stemc); p[9, 11] = C(stemc); p[6, 13] = C(stemc); p[5, 12] = C(stemc)
        dark = tuple(max(0, v - 30) for v in leaf)
        for (cx, cy, rr) in ((7, 6, 3.2), (10, 10, 1.6), (4, 11, 1.6)):
            for y in range(16):
                for x in range(16):
                    if (x - cx) ** 2 + (y - cy) ** 2 <= rr * rr - r.random(): p[x, y] = C(leaf if r.random() < 0.65 else dark)
        return img
    def short(cols, seed):
        return plants(cols, seed, 14, 2, 6, 0.3)
    def tall(cols, seed, top=False, dots=None):
        img = plants(cols, seed, 13, 16 if not top else 6, 16 if not top else 13, 0.15); p = img.load(); r = random.Random(seed + 2)
        if top and dots:
            for k in range(6):
                x, y = r.randint(1, 14), r.randint(2, 7)
                if p[x, y][3]: p[x, y] = C(dots[0])
        return img
    def tussock(cols, seed):
        img = blank(); p = img.load(); r = random.Random(seed)
        for k in range(22):
            a = math.pi * (0.15 + 0.7 * r.random()); L = r.randint(6, 13)
            for i in range(L):
                x = int(round(7.5 + math.cos(a) * i * 0.8)); y = 15 - int(round(math.sin(a) * i))
                if 0 <= x < 16 and 0 <= y < 16: p[x, y] = C(r.choice(cols))
        return img
    def blades(cols, seed, dots=None):
        img = plants(cols, seed, 10, 8, 15, 0.12); p = img.load(); r = random.Random(seed + 3)
        if dots:
            for k in range(4):
                x = r.randint(2, 13)
                col = [y for y in range(16) if p[x, y][3]]
                if col: p[x, min(col)] = C(dots[0]); p[x, min(col) + 1] = C(dots[0])
        return img
    def plumes(cols, seed, dots):
        img = plants(cols, seed, 8, 9, 15, 0.1); p = img.load(); r = random.Random(seed + 4)
        for k in range(4):
            x = r.randint(3, 12)
            for y in range(0, 6):
                for dx in (-1, 0, 1):
                    if r.random() < 0.7 - abs(dx) * 0.3: p[x + dx, y] = C(r.choice(dots))
        return img
    def grain(cols, seed, dots):
        img = plants(cols, seed, 11, 9, 15, 0.08); p = img.load(); r = random.Random(seed + 5)
        for x in range(16):
            col = [y for y in range(16) if p[x, y][3]]
            if col:
                top = min(col)
                for y in range(top, min(16, top + 4)): p[x, y] = C(r.choice(dots))
                if top > 0 and r.random() < 0.6: p[x, top - 1] = C(dots[0])
        return img
    def shoots(cols, seed, dots):
        img = blank(); p = img.load(); r = random.Random(seed)
        for k in range(4):
            x = r.randint(2, 13); H = r.randint(4, 9)
            for i in range(H):
                w = 1 if i < H - 2 else 0
                for dx in range(-w, w + 1): p[x + dx, 15 - i] = C(r.choice(cols) if i % 3 else dots[0])
        return img
    def maize(cols, seed, dots):
        img = plants(cols, seed, 5, 14, 16, 0.05); p = img.load(); r = random.Random(seed + 6)
        for k in range(10):
            x, y = r.randint(1, 14), r.randint(3, 14)
            p[x, y] = C(cols[0])
        for k in range(3):
            x, y = r.randint(3, 12), r.randint(6, 10)
            for dy in range(3): p[x, y + dy] = C(dots[0]); p[x + 1, y + dy] = C(dots[1])
        for x in range(3, 13, 3): p[x, 0] = C(dots[1]); p[x, 1] = C(dots[1])
        return img
    def squash(cols, seed, dots):
        img = blank(); p = img.load(); r = random.Random(seed)
        for k in range(40): p[r.randint(0, 15), r.randint(8, 15)] = C(r.choice(cols))
        for (cx, cy) in ((5, 12), (11, 13)):
            for y in range(16):
                for x in range(16):
                    if (x - cx) ** 2 * 0.8 + (y - cy) ** 2 <= 5: p[x, y] = C(dots[0] if (x + y) % 3 else dots[1])
        return img
    def lotus(cols, seed, dots):
        img = blank(); p = img.load(); r = random.Random(seed)
        for (cx, cy, rr) in ((4, 4, 3.5), (11, 10, 4), (3, 12, 2.5)):
            for y in range(16):
                for x in range(16):
                    if (x - cx) ** 2 + (y - cy) ** 2 <= rr * rr: p[x, y] = C(r.choice(cols))
        for (cx, cy) in ((11, 10),):
            for y in range(16):
                for x in range(16):
                    d = (x - cx) ** 2 + (y - cy) ** 2
                    if d <= 4: p[x, y] = C(dots[0] if d > 1 else (240, 210, 80))
        return img
    def duckweed(cols, seed):
        img = blank(); p = img.load(); r = random.Random(seed)
        for k in range(70):
            x, y = r.randint(0, 15), r.randint(0, 15)
            p[x, y] = C(r.choice(cols))
            if r.random() < 0.5 and x < 15: p[x + 1, y] = C(r.choice(cols))
        return img
    def kelp(cols, seed, dots):
        img = blank(); p = img.load(); r = random.Random(seed)
        for k in range(3):
            x = 3 + k * 4 + r.randint(0, 1)
            for y in range(16):
                xx = x + int(round(math.sin(y * 0.6 + k) * 1.2))
                p[xx, y] = C(r.choice(cols))
                if y % 4 == k: p[min(15, xx + 1), y] = C(dots[0]); p[min(15, xx + 2), y] = C(r.choice(cols))
        return img
    def lettuce(cols, seed):
        img = blank(); p = img.load(); r = random.Random(seed)
        for y in range(6, 16):
            for x in range(16):
                dx, dy = (x - 7.5) / 7.5, (y - 12) / 4.5
                if dx * dx + dy * dy < 1 and r.random() < 0.85: p[x, y] = C(r.choice(cols))
        return img
    def whorl(cols, seed):
        img = blank(); p = img.load(); r = random.Random(seed)
        for k in range(3):
            x = 3 + k * 5
            for y in range(1, 16):
                p[x, y] = C(cols[0])
                if y % 2 == 0:
                    for dx in (-2, -1, 1, 2):
                        if 0 <= x + dx < 16 and r.random() < 0.7: p[x + dx, y - (1 if abs(dx) == 2 else 0)] = C(r.choice(cols))
        return img
    def branch(cols, seed):
        img = blank(); p = img.load(); r = random.Random(seed)
        def grow(x, y, a, L):
            for i in range(L):
                x += math.cos(a); y -= math.sin(a)
                xi, yi = int(round(x)), int(round(y))
                if 0 <= xi < 16 and 0 <= yi < 16: p[xi, yi] = C(r.choice(cols))
            if L > 2:
                grow(x, y, a + 0.5, L - 2); grow(x, y, a - 0.5, L - 2)
        grow(7.5, 15, math.pi / 2, 4); grow(4, 15, math.pi * 0.6, 5); grow(11, 15, math.pi * 0.4, 5)
        return img
    def fan(cols, seed):
        img = blank(); p = img.load(); r = random.Random(seed)
        for y in range(16):
            for x in range(16):
                dx, dy = (x - 7.5) / 7.5, (15 - y) / 14.0
                if dx * dx + (1 - dy) ** 2 * 0.0 < 1 and dy > abs(dx) * 0.6 and dx * dx + dy * dy < 1.05:
                    if (x + y) % 3 == 0 or (x * 3 + y) % 5 == 0 or r.random() < 0.25: p[x, y] = C(r.choice(cols))
        for y in range(10, 16): p[7, y] = C(cols[2])
        return img
    def soft(cols, seed, dots):
        img = plants(cols, seed, 10, 4, 11, 0.4); p = img.load(); r = random.Random(seed + 7)
        for k in range(12):
            x, y = r.randint(1, 14), r.randint(3, 10)
            if p[x, y][3]: p[x, y] = C(dots[0])
        return img
    def tubes(cols, seed):
        img = blank(); p = img.load(); r = random.Random(seed)
        for k in range(4):
            x = 1 + k * 4; H = r.randint(7, 14)
            for i in range(H):
                for dx in (0, 1, 2): p[x + dx, 15 - i] = C(cols[2] if dx == 1 and i >= H - 2 else r.choice(cols[:2]))
        return img
    def anemone(cols, seed, dots):
        img = blank(); p = img.load(); r = random.Random(seed)
        for x in range(4, 12):
            for y in range(11, 16): p[x, y] = C(dots[0])
        for k in range(16):
            a = math.pi * (0.1 + 0.8 * k / 15); L = r.randint(4, 7)
            for i in range(L):
                x = int(round(7.5 + math.cos(a) * i)); y = int(round(11 - math.sin(a) * i))
                if 0 <= x < 16 and 0 <= y < 16: p[x, y] = C(r.choice(cols))
        return img
    def urchin(cols, seed):
        img = blank(); p = img.load(); r = random.Random(seed)
        for y in range(16):
            for x in range(16):
                dx, dy = x - 7.5, y - 12.5
                if dx * dx + dy * dy < 9: p[x, y] = C(cols[2])
        for k in range(18):
            a = math.pi * r.random()
            for i in range(3, 7):
                x = int(round(7.5 + math.cos(a) * i)); y = int(round(12.5 - math.sin(a) * i))
                if 0 <= x < 16 and 0 <= y < 16: p[x, y] = C(r.choice(cols[:2]))
        return img
    def clam(cols, seed, dots):
        img = blank(); p = img.load(); r = random.Random(seed)
        for y in range(8, 16):
            for x in range(1, 15):
                dx, dy = (x - 7.5) / 7, (y - 15) / 7
                if dx * dx + dy * dy < 1: p[x, y] = C(cols[(x // 2) % 2])
        for x in range(3, 13): p[x, 12] = C(dots[x % 2]); p[x, 13] = C(dots[(x + 1) % 2])
        return img
    def star(cols, seed):
        img = blank(); p = img.load(); r = random.Random(seed)
        for k in range(5):
            a = 2 * math.pi * k / 5 + 0.3
            for i in range(0, 7):
                for w in (-0.6, 0, 0.6):
                    x = int(round(7.5 + math.cos(a) * i - math.sin(a) * w * (1 - i / 8))); y = int(round(7.5 + math.sin(a) * i + math.cos(a) * w * (1 - i / 8)))
                    if 0 <= x < 16 and 0 <= y < 16: p[x, y] = C(r.choice(cols))
        return img
    def brain(cols, seed):
        return pattern(cols, lambda x, y: 1.5 + 1.5 * math.sin(x * 1.3 + math.sin(y * 0.9) * 2.2))
    def table(cols, seed):
        return pattern(cols, lambda x, y: 1.5 + 1.4 * math.sin(math.hypot(x - 7.5, y - 7.5) * 1.5) + (0.6 if (x * 7 + y * 3) % 5 == 0 else 0))
    def barrel(cols, seed):
        return pattern(cols, lambda x, y: 1.5 + 1.4 * math.sin(x * 1.6) + (y % 4 == 0) * 0.8)
    def encrust(cols, seed):
        rr = random.Random(seed)
        return pattern(cols, lambda x, y: 1.5 + 1.3 * math.sin(x * 0.9 + y * 1.1) * math.cos(x * 0.5 - y * 0.7) + rr.random() * 0.8)
    def fernP(cols, seed):
        return plants(cols, seed, 11, 5, 13, 0.45)
    def crystalFlower(cols, seed, dots):
        img = blank(); p = img.load(); r = random.Random(seed)
        for k in range(5):
            x = 2 + k * 3; H = r.randint(4, 12)
            for i in range(H): p[x, 15 - i] = C(cols[0])
            y = 15 - H
            for dx, dy in ((0, 0), (1, 0), (-1, 0), (0, 1), (0, -1)):
                if 0 <= x + dx < 16 and 0 <= y + dy < 16: p[x + dx, y + dy] = C(dots[0] if (dx, dy) == (0, 0) else cols[1])
        return img
    def nodules(cols, seed, dots):
        img = pattern(cols, lambda x, y: 1.5 + 1.2 * math.sin(x * 1.1 + y * 0.4) + random.Random(x * 31 + y + seed).random()); p = img.load(); r = random.Random(seed)
        for k in range(6):
            cx, cy = r.randint(2, 13), r.randint(2, 13)
            for dx, dy in ((0, 0), (1, 0), (0, 1), (1, 1)): p[cx + dx, cy + dy] = C(dots[0])
        return img
    def lichenFlat(cols, seed):
        img = blank(); p = img.load(); r = random.Random(seed)
        for k in range(8):
            cx, cy, rr = r.randint(1, 14), r.randint(1, 14), r.uniform(1, 3)
            for y in range(16):
                for x in range(16):
                    if (x - cx) ** 2 + (y - cy) ** 2 <= rr * rr and r.random() < 0.8: p[x, y] = C(r.choice(cols))
        return img
    def mush(cap, stemc, seed, kind):
        img = blank(); p = img.load(); r = random.Random(seed)
        spots = cap[0] == (220, 30, 30)
        n = 3
        for k in range(n):
            x = 2 + k * 5 + r.randint(0, 1); H = r.randint(3, 6) if kind != 'tall' else r.randint(6, 10)
            for i in range(H): p[x, 15 - i] = C(stemc); p[x + 1, 15 - i] = C(stemc)
            top = 15 - H
            if kind == 'morel':
                for y in range(top - 4, top + 1):
                    for dx in (-1, 0, 1, 2):
                        if 0 <= x + dx < 16 and y >= 0: p[x + dx, y] = C(cap[(x + dx + y) % 2])
            elif kind == 'tall':
                for y in range(top - 3, top + 2):
                    for dx in (-1, 0, 1, 2):
                        if 0 <= x + dx < 16 and y >= 0: p[x + dx, y] = C(cap[1] if y == top + 1 else cap[0])
            else:
                for dx in range(-2, 4):
                    for dy in (0, 1):
                        if 0 <= x + dx < 16 and (dy == 1 or -1 <= dx <= 2): p[x + dx, top - 1 + dy] = C(cap[0] if dy == 0 or r.random() < 0.7 else cap[1])
                if spots: p[x, top - 1] = C((250, 250, 250)); p[x + 2, top] = C((250, 250, 250))
        return img
    def shelfm(cap, seed):
        img = blank(); p = img.load(); r = random.Random(seed)
        for (y0, x0, w) in ((3, 2, 9), (7, 5, 10), (11, 1, 8)):
            for dy in range(3):
                for x in range(x0 + dy, x0 + w - dy):
                    if 0 <= x < 16: p[x, y0 + dy] = C(cap[dy % 2])
        return img
    for i, (n, _nm, leafc, stemc) in enumerate(PL.SAPLING + PL.SAPLING2): t[n] = sapling(leafc, stemc, 400 + i)
    for i, (n, _nm, kind, cols, dots) in enumerate(PL.GRASS):
        sd = 450 + i
        t[n] = {'short': lambda: short(cols, sd), 'tall': lambda: tall(cols, sd), 'tallTop': lambda: tall(cols, sd, True, dots), 'tussock': lambda: tussock(cols, sd),
                'blades': lambda: blades(cols, sd, dots), 'plumes': lambda: plumes(cols, sd, dots), 'grain': lambda: grain(cols, sd, dots), 'shoots': lambda: shoots(cols, sd, dots)}[kind]()
    for i, e in enumerate(PL.CROP):
        n, _nm, kind, cols = e[0], e[1], e[2], e[3]; dots = e[4] if len(e) > 4 else None; sd = 470 + i
        if kind == 'grain': t[n] = grain(cols, sd, dots)
        elif kind == 'cups': t[n] = flowers(cols[0], dots[0], sd)
        elif kind == 'bush': t[n] = bush(cols, sd, dots)
        elif kind == 'tufts': t[n] = tufts(cols, sd)
        elif kind == 'twigs': t[n] = twigs(cols, sd, dots)
        elif kind == 'maize': t[n] = maize(cols, sd, dots)
        elif kind == 'squash': t[n] = squash(cols, sd, dots)
        else: t[n] = reedsP(cols, sd, dots)
    for i, (n, _nm, shape, kind, cols, dots) in enumerate(PL.WATER):
        sd = 500 + i
        f = {'lotus': lambda: lotus(cols, sd, dots), 'duckweed': lambda: duckweed(cols, sd), 'kelp': lambda: kelp(cols, sd, dots), 'blades': lambda: blades(cols, sd, dots),
             'lettuce': lambda: lettuce(cols, sd), 'whorl': lambda: whorl(cols, sd), 'branch': lambda: branch(cols, sd), 'fan': lambda: fan(cols, sd), 'soft': lambda: soft(cols, sd, dots),
             'tubes': lambda: tubes(cols, sd), 'anemone': lambda: anemone(cols, sd, dots), 'urchin': lambda: urchin(cols, sd), 'clam': lambda: clam(cols, sd, dots), 'star': lambda: star(cols, sd),
             'brain': lambda: brain(cols, sd), 'table': lambda: table(cols, sd), 'barrel': lambda: barrel(cols, sd), 'encrust': lambda: encrust(cols, sd)}[kind]
        t[n] = f()
    for i, (n, _nm, shape, kind, cols, dots, _l) in enumerate(PL.CAVE):
        sd = 530 + i
        t[n] = {'fern': lambda: fernP(cols, sd), 'crystalFlower': lambda: crystalFlower(cols, sd, dots), 'nodules': lambda: nodules(cols, sd, dots), 'lichenFlat': lambda: lichenFlat(cols, sd)}[kind]()
    for i, (n, _nm, kind, cap, stemc, _l) in enumerate(PL.MUSHROOM):
        t[n] = shelfm(cap, 550 + i) if kind == 'shelfm' else mush(cap, stemc, 550 + i, kind)
    for i, (n, _nm, ramp, _l) in enumerate(PL.GIANT_CAP):
        t[n] = flecks(recolor(load('mush_cap_red') if os.path.exists(os.path.join(ROOT, 'assets', 'tex', 'mush_cap_red.png')) else load('leaves'), ramp), [ramp[-1]], 580 + i, 10)
    def comb(cols, seed):
        img = Image.new('RGBA', (16, 16)); p = img.load()
        for y in range(16):
            for x in range(16):
                xx = x + (2 if (y // 3) % 2 else 0)
                edge = (xx % 4 == 0) or (y % 3 == 0)
                p[x, y] = C(cols[3] if edge else cols[1 + ((x * 7 + y * 3) % 3 == 0)])
        return img
    def paper(cols, seed):
        return pattern(cols, lambda x, y: 1.5 + 1.4 * math.sin(math.hypot(x - 7.5, y - 20) * 1.7))
    def mossyHole(cols, seed):
        img = pattern(cols[:3], lambda x, y: 1 + random.Random(x * 17 + y * 5 + seed).random() * 2); p = img.load()
        for y in range(6, 11):
            for x in range(6, 11):
                if (x - 8) ** 2 + (y - 8) ** 2 <= 5: p[x, y] = C(cols[3])
        return img
    def speckle(cols, seed):
        rr = random.Random(seed)
        return pattern(cols, lambda x, y: rr.random() * 4)
    def nest(cols, seed):
        img = blank(); p = img.load(); r = random.Random(seed)
        for y in range(16):
            for x in range(16):
                d = math.hypot(x - 7.5, y - 7.5)
                if 3.5 < d < 7 and r.random() < 0.85: p[x, y] = C(r.choice(cols))
        for (x, y) in ((6, 7), (9, 8), (7, 9)): p[x, y] = C((200, 220, 230)); p[x + 1, y] = C((180, 200, 214))
        return img
    def woven(cols, seed):
        return pattern(cols, lambda x, y: 1.5 + 1.4 * math.sin((x + (y // 3) * 5) * 0.9) * (1 if (y % 3) else 0.3))
    def mossyLog(cols, seed):
        img = recolor(load('log_side'), cols[:2] + [cols[1]]); p = img.load(); r = random.Random(seed)
        for y in range(16):
            for x in range(16):
                if math.sin(x * 0.8 + y * 0.3) + r.random() * 0.8 > 1.0: p[x, y] = C(r.choice(cols[2:]))
        return img
    def hollowLog(cols, seed):
        img = Image.new('RGBA', (16, 16)); p = img.load()
        for y in range(16):
            for x in range(16):
                d = math.hypot(x - 7.5, y - 7.5)
                p[x, y] = C(cols[3] if d < 4.5 else cols[1 + int(d) % 2] if d < 6.5 else cols[0])
        return img
    def hole(cols, seed):
        img = blank(); p = img.load(); r = random.Random(seed)
        for y in range(16):
            for x in range(16):
                d = math.hypot(x - 7.5, y - 7.5)
                if d < 5: p[x, y] = C(cols[1] if d < 3.5 else cols[0])
                elif d < 7.5 and r.random() < 0.5: p[x, y] = C(cols[2])
        return img
    def strands(cols, seed):
        img = blank(); p = img.load(); r = random.Random(seed)
        for k in range(9):
            x = r.randrange(1, 15); L = r.randrange(6, 16)
            for y in range(L): p[x, y] = C(cols[(y + k) % 3])
            if r.random() < 0.6 and x < 15: p[x + 1, r.randrange(0, L)] = C(cols[1])
        return img
    def rosette(cols, seed):
        img = blank(); p = img.load(); r = random.Random(seed)
        for k in range(7):
            a = k * 0.9 + r.random() * 0.3
            for d in range(1, 7):
                x = int(7.5 + math.cos(a) * d * 0.9); y = int(14 - abs(math.sin(a)) * d * 0.7 - d * 0.5)
                if 0 <= x < 16 and 0 <= y < 16: p[x, y] = C(cols[2] if d < 3 else cols[0])
            x = int(7.5 + math.cos(a) * 6.3); y = int(14 - abs(math.sin(a)) * 4.4 - 3.1)
            if 0 <= x < 16 and 0 <= y < 16: p[x, y] = C(cols[1])
        return img
    def pitcher(cols, seed):
        img = blank(); p = img.load(); r = random.Random(seed)
        for k, x0 in enumerate((3, 7, 11)):
            top = 4 + r.randrange(0, 4)
            for y in range(top, 16):
                w = 1 if y > 12 else 2 if y > top + 2 else 1
                for x in range(x0 - w + 1, x0 + w + 1):
                    if 0 <= x < 16: p[x, y] = C(cols[0] if (x + y) % 3 else cols[2])
            for x in range(x0 - 1, x0 + 3):
                if 0 <= x < 16: p[x, top] = C(cols[1])
        return img
    def bone(cols, seed):  # porous bone: pale with pits and a darker growth seam
        r = random.Random(seed)
        img = pattern(cols[:3], lambda x, y: 1 + math.sin(x * 0.5 + y * 0.2) * 0.6 + r.random() * 0.9); p = img.load()
        for k in range(10): p[r.randrange(16), r.randrange(16)] = C(cols[3])
        for x in range(16): p[x, (5 + int(1.5 * math.sin(x * 0.6))) % 16] = C(cols[0])
        return img
    def ivory(cols, seed):  # fine curved growth lines
        return pattern(cols[:3], lambda x, y: 1.4 + 1.2 * math.sin(math.hypot(x + 6, y - 22) * 1.3))
    def ammonite(cols, seed):  # a coiled shell in grey stone
        r = random.Random(seed)
        img = pattern([cols[0], cols[1], cols[3]], lambda x, y: r.random() * 2.2); p = img.load()
        for k in range(160):
            a = k * 0.12; d = 0.9 + a * 0.62
            x, y = int(7.5 + math.cos(a) * d * 0.9), int(7.5 + math.sin(a) * d * 0.9)
            if 0 <= x < 16 and 0 <= y < 16 and d < 7.5:
                p[x, y] = C(cols[2] if (k // 6) % 2 else cols[3])
                if x + 1 < 16 and d > 2: p[x + 1, y] = C(cols[2])
        return img
    def amber(cols, seed):  # clear orange with a trapped insect
        r = random.Random(seed)
        img = pattern(cols[:3], lambda x, y: 1 + math.sin((x + y) * 0.45) * 0.8 + r.random() * 0.6); p = img.load()
        for (x, y) in ((7, 6), (8, 6), (7, 7), (8, 7), (7, 8), (8, 8), (7, 9), (6, 7), (9, 7), (5, 6), (10, 6), (6, 9), (9, 9), (8, 5)): p[x, y] = C(cols[3])
        for (x, y) in ((3, 3), (12, 11), (4, 12)): p[x, y] = C((250, 210, 120))
        return img
    def meteor(cols, seed):  # dark iron, thumbprint pits, a bright sawn fleck
        r = random.Random(seed)
        img = pattern(cols[:3], lambda x, y: 1 + 0.9 * math.sin(x * 1.1 + 2 * math.sin(y * 0.8)) + r.random() * 0.4); p = img.load()
        for k in range(5):
            cx, cy = r.randrange(2, 14), r.randrange(2, 14)
            for dy in (-1, 0, 1):
                for dx in (-1, 0, 1):
                    if (dx or dy) and r.random() < 0.7: p[(cx + dx) % 16, (cy + dy) % 16] = C(cols[0])
        for k in range(6): p[r.randrange(16), r.randrange(16)] = C(cols[3])
        return img
    def jar(cols, seed):  # a clay jar with a glowing green-yellow light inside
        img = blank(); p = img.load()
        for y in range(4, 16):
            w = 3 if y < 6 else 5 if y < 14 else 4
            for x in range(8 - w, 8 + w):
                edge = x in (8 - w, 8 + w - 1) or y == 15
                inner = 6 <= y <= 13 and not edge
                p[x, y] = C(cols[3] if edge else (cols[2] if inner and (x + y) % 3 else cols[1]) if inner else cols[0])
        for x in range(5, 11): p[x, 3] = C(cols[3])
        return img
    def candle(cols, seed):  # a squat wax candle with a flame
        img = blank(); p = img.load()
        for y in range(8, 16):
            for x in range(5, 11): p[x, y] = C(cols[1] if x > 6 else cols[0])
        p[8, 7] = C(cols[3]); p[8, 6] = C(cols[3])
        for (x, y) in ((8, 5), (8, 4), (7, 4), (8, 3), (9, 4), (8, 2)): p[x, y] = C(cols[2] if y > 3 else (255, 250, 200))
        return img
    for i, (n, _nm, shape, kind, cols) in enumerate(PL.FEATURE):
        t[n] = {'jar': jar, 'candle': candle, 'bone': bone, 'ivory': ivory, 'ammonite': ammonite, 'amber': amber, 'meteor': meteor, 'strands': strands, 'rosette': rosette, 'pitcher': pitcher, 'comb': comb, 'paper': paper, 'mossyHole': mossyHole, 'speckle': speckle, 'nest': nest, 'woven': woven, 'mossyLog': mossyLog, 'hollowLog': hollowLog, 'hole': hole}[kind](cols, 600 + i)
    # geodiversity round 3 (plants.GEO)
    def g_base(c2, rr, blot=1.0):  # a stone ground from the first two colours, softly blotched
        img = blank(); p = img.load()
        bl = [[rr.random() for _ in range(5)] for _ in range(5)]
        for y in range(16):
            for x in range(16):
                v = bl[y // 4][x // 4] * blot + rr.random() * 0.8
                p[x, y] = C(c2[1] if v > 0.9 else c2[0])
        return img, p
    def g_rock(cols, seed):
        rr = random.Random(seed)
        return pattern(cols[:3], lambda x, y: 1 + (rr.random() - 0.5) * 1.6 + 0.6 * math.sin(x * 0.7 + y * 0.4 + seed))
    def g_porph(cols, seed):
        rr = random.Random(seed); img, p = g_base(cols[:3][::2], rr)
        for _ in range(11):
            x, y = rr.randrange(16), rr.randrange(16); p[x, y] = C(cols[3])
            if rr.random() < 0.4: p[(x + 1) % 16, y] = C(cols[3])
        return img
    def g_grain(cols, seed):  # coarse interlocking crystals, 2-3 pixels each
        rr = random.Random(seed); img = blank(); p = img.load()
        for by in range(0, 16, 2):
            for bx in range(0, 16, 2):
                c = rr.choices(cols, weights=[4, 3, 2, 1])[0]
                w = 2 + (rr.random() < 0.3)
                for y in range(by, min(16, by + 2)):
                    for x in range(bx, min(16, bx + w)): p[x, y] = C(c)
        return img
    def g_layer(cols, seed):
        rr = random.Random(seed); rows = []
        k = 0
        while len(rows) < 16:
            n = rr.randrange(1, 4); rows += [cols[k % 4]] * n; k += 1 + (rr.random() < 0.3)
        img = blank(); p = img.load()
        for y in range(16):
            for x in range(16):
                c = rows[y]
                if rr.random() < 0.12: c = cols[(cols.index(c) + 1) % 4]
                p[x, y] = C(c)
        return img
    def g_soil(cols, seed):
        rr = random.Random(seed)
        return pattern(cols, lambda x, y: rr.random() * 3.2 + (0.6 if rr.random() < 0.08 else 0))
    def g_gem(cols, seed):  # host rock with two or three bright crystals
        rr = random.Random(seed); img, p = g_base(cols[:2], rr)
        for k in range(3):
            cx, cy = 3 + rr.randrange(10), 3 + rr.randrange(10)
            hgt = rr.randrange(2, 4)
            for d in range(-hgt, hgt + 1):
                wdt = hgt - abs(d) if abs(d) > 0 else hgt
                for e in range(-max(0, wdt - 1), max(0, wdt - 1) + 1):
                    x, y = (cx + e) % 16, (cy + d) % 16
                    p[x, y] = C(cols[3] if (e < 0 or d < 0) and rr.random() < 0.7 else cols[2])
            p[cx % 16, (cy - hgt) % 16] = C((255, 255, 255))
        return img
    def g_vein(cols, seed):  # host with branching veins (and gold flecks for lapis)
        rr = random.Random(seed); img, p = g_base(cols[:2], rr)
        for k in range(3):
            x, y = rr.randrange(16), rr.randrange(16)
            for step in range(14):
                p[x % 16, y % 16] = C(cols[2] if step % 3 else cols[3])
                if rr.random() < 0.5: p[(x + 1) % 16, y % 16] = C(cols[2])
                x += rr.choice((-1, 0, 1, 1)); y += rr.choice((0, 1, 1))
        return img
    def g_ore(cols, seed):
        rr = random.Random(seed); img, p = g_base(cols[:2], rr)
        for _ in range(9):
            x, y = rr.randrange(16), rr.randrange(16)
            for dx, dy in ((0, 0), (1, 0), (0, 1)):
                if rr.random() < 0.8: p[(x + dx) % 16, (y + dy) % 16] = C(cols[2] if (dx + dy) else cols[3])
        return img
    def g_shells(cols, seed):
        rr = random.Random(seed); img, p = g_base(cols[:2], rr)
        for _ in range(10):
            x, y = rr.randrange(16), rr.randrange(16)
            for dx in range(3): p[(x + dx) % 16, y] = C(cols[2])
            p[(x + 1) % 16, (y + 1) % 16] = C(cols[3])
        return img
    def g_nodules(cols, seed):
        rr = random.Random(seed); img, p = g_base(cols[1:3], rr, 1.6)
        for _ in range(3):
            cx, cy, r0 = rr.randrange(16), rr.randrange(16), 2 + rr.random() * 2
            for y in range(16):
                for x in range(16):
                    if math.hypot(x - cx, y - cy) < r0: p[x, y] = C(cols[0] if math.hypot(x - cx, y - cy) < r0 - 1 else cols[3])
        return img
    def g_gravel(cols, seed):
        rr = random.Random(seed); img = blank(); p = img.load()
        for y in range(16):
            for x in range(16): p[x, y] = C(cols[(x // 3 + y // 3 + rr.randrange(2)) % 2])
        for _ in range(5): p[rr.randrange(16), rr.randrange(16)] = C(cols[2 + rr.randrange(2)])
        return img
    for i, (n, _nm, kind, cols, _h, _tool) in enumerate(PL.GEO):
        t[n] = {'rock': g_rock, 'porph': g_porph, 'grain': g_grain, 'layer': g_layer, 'soil': g_soil, 'gem': g_gem, 'vein': g_vein, 'ore': g_ore, 'shells': g_shells, 'nodules': g_nodules, 'gravel': g_gravel}[kind]([tuple(c) for c in cols], 700 + i)
    # final art (tools/art16.py): rocks, ores and gems drawn under the base-set rules replace the recolors above
    import art16
    t.update(art16.art_pass(t, load))
    # final art (tools/trees16.py): bark and foliage of every tree species replace the recoloured oak and birch
    import trees16
    t.update(trees16.tree_pass(t))
    return t

# Order must match enum Tex in src/blocks.h.
TEX_ORDER = ['GRASS_TOP', 'GRASS_SIDE', 'DIRT', 'STONE', 'SAND', 'GRAVEL', 'CLAY', 'COBBLE',
             'LOG_SIDE', 'LOG_TOP', 'BIRCH_SIDE', 'PINE_SIDE', 'LEAVES', 'BIRCH_LEAVES', 'NEEDLES', 'PLANKS',
             'BEDROCK', 'WATER', 'TALLGRASS', 'REEDS', 'LOOSE_STONES', 'FLINT_PEBBLES', 'STICKS', 'SNOW',
             'GRANITE', 'LIMESTONE', 'SANDSTONE', 'SLATE', 'BASALT', 'COAL_ORE', 'COPPER_ORE', 'TIN_ORE',
             'IRON_ORE', 'MUD', 'DRY_GRASS_TOP', 'DRY_GRASS_SIDE', 'XRAY_COAL', 'XRAY_COPPER', 'XRAY_TIN', 'XRAY_IRON', 'XRAY_CAVE', 'XRAY_WATER', 'AUTUMN_LEAVES', 'GOLD_LEAVES', 'MUSH_STEM', 'MUSH_CAP_RED', 'MUSH_CAP_BROWN', 'MUSHROOMS', 'SHELF_FUNGUS', 'LAVA', 'OBSIDIAN', 'BLACK_SAND', 'ICE', 'PACKED_ICE', 'SALT', 'LUSH_GRASS_TOP', 'LUSH_GRASS_SIDE', 'SANDY_GRASS_TOP', 'SANDY_GRASS_SIDE', 'PEAT', 'TRAVERTINE', 'SULFUR', 'GEYSER', 'SCORIA', 'TUFF', 'ASH', 'GOSSAN', 'TAR',
             'NATIVE_COPPER', 'MALACHITE', 'TIN_GRAVEL', 'BOG_IRON', 'MAGNETITE', 'FIRECLAY', 'FLINT_BAND', 'QUARTZ', 'GALENA', 'SPHALERITE', 'XRAY_PBZN', 'XRAY_MINERAL',
             'GOLD_GRAVEL', 'GOLD_ORE', 'SILVER_ORE', 'PENTLANDITE', 'LATERITE', 'SCHEELITE', 'WOLFRAMITE', 'BAUXITE', 'MAGNESITE', 'CHROMITE', 'MANGANESE', 'MOLYBDENITE', 'SPODUMENE', 'BASTNASITE', 'PYROCHLORE', 'MONAZITE_SAND', 'REE_CLAY', 'ILMENITE_SAND', 'RUTILE', 'URANINITE', 'KAOLIN', 'MICA', 'DOLOSTONE', 'SILICA_SAND', 'FELDSPAR', 'GARNET', 'GRAPHITE', 'HALITE', 'BORAX', 'PHOSPHORITE', 'FLUORITE', 'GYPSUM', 'TRONA', 'POTASH', 'KIMBERLITE', 'DIAMOND_GRAVEL', 'OIL_SAND', 'GAS_ROCK', 'BRINE_ROCK', 'HOT_ROCK', 'CLEAR_QUARTZ', 'SERPENTINITE', 'CARBONATITE', 'XRAY_FUEL', 'SCHIST', 'GNEISS', 'MARBLE', 'GABBRO']

# ---------------- item icons ----------------
CLAY = {'o': (70, 66, 64), '1': (104, 100, 98), '2': (130, 126, 124), '3': (156, 152, 150)}
def clay_pal(dark, mid, light, outline):
    return {'o': outline, '1': dark, '2': mid, '3': light}
POT_ROWS = """
................
................
.....oooooo.....
....o233332o....
.....o2332o.....
.....o2222o.....
....o233221o....
...o23333221o...
...o23332221o...
...o23322211o...
...o22322211o...
....o222211o....
....o122111o....
.....o1111o.....
......oooo......
................"""
MEAT_ROWS = """
................
................
.....oooooo.....
...oo332222oo...
..o3322222221o..
..o3221122221o..
.o322111122221o.
.o222111122221o.
.o222211222221o.
.o22222222221o..
..o222222211o...
..o1222221oo....
...oo1111o......
.....oooo.......
................
................"""
ICONS = {
    'STICK': sprite("""
................
.............oo.
............o3o.
...........o32o.
..........o32o..
.........o32o...
........o32o....
.......o32o.....
......o32o......
.....o32o.......
....o32o........
...o32o.........
..o32o..........
..o2o...........
...o............
................""", WOOD),
    'FLINT': sprite("""
................
................
......cccc......
....cc1122c.....
...c11122233c...
..c111222233c...
..c112222333c...
..c11222233cc...
...c1122233c....
...c112223c.....
....c1123c......
.....cc3c.......
.......c........
................
................
................""", FLINT),
    'FIBER': sprite("""
................
..3.....3.......
..2.....2...3...
...2...2....2...
...2...2...2....
....2.2...2.....
....2.2..2......
.....22.2.......
.....2222.......
....2.22.2......
...2..2.2.2.....
..2..2..2..2....
..2..2...2..2...
..1.2....2...1..
....1.....1.....
................""", GRASS),
    'CORDAGE': sprite("""
................
................
.....oooooo.....
....o233332o....
...o23oooo32o...
..o23o....o32o..
..o2o......o2o..
..o3o......o3o..
..o2o......o2o..
..o32o....o23o..
...o32oooo23o...
....o233332o....
.....oooooo.....
................
................
................""", {'o': (70, 52, 28), '2': (150, 120, 70), '3': (184, 154, 96)}),
    'CLAY': sprite("""
................
................
................
......oooo......
....oo3332oo....
...o33322221o...
..o3332222211o..
..o3322222111o..
..o3222221111o..
..o2222211111o..
...o22211111o...
....oo1111oo....
......oooo......
................
................
................""", {'o': (90, 96, 106), '1': (126, 136, 148), '2': (146, 156, 168), '3': (168, 177, 188)}),
    'REED': sprite("""
...........bb...
..........bBBb..
..........bBb...
.........2b.....
........22......
.......2........
......22........
.....2..........
....22..........
...2............
..22............
.2..............
................
................
................
................""", dict(GRASS, b=(92, 62, 36), B=(120, 84, 50))),
    'PAPER': sprite("""
................
..oooooooooo....
..o33333333oo...
..o3333333333o..
..o3222222233o..
..o3333333333o..
..o3222222333o..
..o3333333333o..
..o3222222223o..
..o3333333333o..
..o3222223333o..
..o3333333333o..
..o3333333333o..
..oooooooooooo..
................
................""", {'o': (120, 104, 76), '2': (170, 154, 120), '3': (232, 222, 196)}),
    'POT_WET': sprite(POT_ROWS, clay_pal((70, 64, 60), (92, 86, 80), (112, 106, 98), (40, 36, 34))),
    'POT_LEATHER': sprite(POT_ROWS, clay_pal((108, 106, 104), (132, 130, 126), (152, 150, 146), (64, 62, 60))),
    'POT_DRY': sprite(POT_ROWS, clay_pal((170, 166, 158), (194, 190, 182), (216, 212, 204), (110, 106, 100))),
    'POT': sprite(POT_ROWS, clay_pal((146, 72, 40), (180, 96, 54), (212, 126, 76), (84, 40, 22))),
    'POT_WATER': sprite(POT_ROWS.replace("....o233332o....\n.....o2332o.....", "....owwwwwwo....\n.....o2332o....."),
                        dict(clay_pal((146, 72, 40), (180, 96, 54), (212, 126, 76), (84, 40, 22)), w=(84, 136, 196))),
    'SHARDS': sprite("""
................
................
................
...oo...........
..o32o.....oo...
..o3221o..o32o..
...o211o..o221o.
....ooo....ooo..
................
.....oo.........
....o322o...oo..
....o3211o.o32o.
.....oooo..o21o.
............oo..
................
................""", clay_pal((146, 72, 40), (180, 96, 54), (212, 126, 76), (84, 40, 22))),
    'FORMER': sprite("""
................
................
................
.....oooooo.....
....o333332o....
....o322222o....
....o322222o....
....o322222o....
.....o3222o.....
.....o3222o.....
......o32o......
......o32o......
....oo3222oo....
...o33222221o...
...oooooooooo...
................""", WOOD),
    'KNIFE': sprite("""
................
................
.........cc.....
........c13c....
.......c123c....
......c1233c....
.....c1233c.....
....c1223c......
....oc11c.......
...o32oc........
..o32o..........
.o32o...........
.o2o............
..o.............
................
................""", dict(FLINT, **{'o': WOOD['o']}, **{k: WOOD[k] for k in '23' if False})),
    'AXE': sprite("""
................
.....cccc.......
....c1122c......
...c11223c......
...c1123ccoo....
....c13co32o....
.....cco32o.....
.......o3go.....
......o32o......
.....o32o.......
....o32o........
...o32o.........
..o32o..........
..o2o...........
...o............
................""", dict(FLINT, o=(54, 36, 22), g=(184, 154, 96), **{'2': (106, 76, 46), '3': (138, 102, 64)})),
    'HAMMER': sprite("""
................
....oooooo......
...o233332o.....
...o222221o.....
...o122211o.....
....oooo3o......
.......o3go.....
.......o32o.....
......o32o......
.....o32o.......
....o32o........
...o32o.........
..o32o..........
..o2o...........
...o............
................""", dict(STONE, g=(184, 154, 96))),
    'DIGGER': sprite("""
................
................
...o............
...o3o..........
....o3o.........
.....o32o.......
......o32o......
.......o32o.....
........o32o....
.........o32o...
..........o32o..
...........o2o..
............o2o.
.............o3o
..............o.
................""", WOOD),
    'NOTEBOOK': sprite("""
................
...ooooooooooo..
...o222222223o..
...o2bbbbbbb3o..
...o2b33333b3o..
...o2b33333b3o..
...o2bbbbbbb3o..
...o222222223o..
...o222222223o..
...o222222223o..
...o222222223o..
...o222222223o..
...o222222223o..
...ooooooooooo..
................
................""", {'o': (54, 36, 22), '2': (120, 84, 50), '3': (150, 108, 66), 'b': (184, 154, 96)}),
    'PAGE': sprite("""
................
....oooooooo....
....o3333333o...
....o32223333o..
....o33333333o..
....o32222233o..
....o33333333o..
....o32222223o..
....o33333333o..
....o32222333o..
....o33333333o..
....o32222223o..
....o33333333o..
....oooooooooo..
................
................""", {'o': (120, 104, 76), '2': (90, 76, 60), '3': (232, 222, 196)}),
    'BOOK': sprite("""
................
..oooooooooooo..
..o2222222223oo.
..o2bbbbbbbb3ow.
..o2b222222b3ow.
..o2bbbbbbbb3ow.
..o2222222223ow.
..o2222222223ow.
..o2222222223ow.
..o2222222223ow.
..o2222222223ow.
..o2222222223ow.
..o2222222223ow.
..oooooooooooow.
...wwwwwwwwwwww.
................""", {'o': (40, 24, 20), '2': (110, 40, 34), '3': (140, 58, 46), 'b': (196, 160, 90), 'w': (232, 222, 196)}),
    'STUDY': sprite("""
................
................
................
...oooooooooo...
..o3333333333o..
..o2wwww222222o.
..oooooooooooooo
...o2o......o2o.
...o2o......o2o.
...o2oooooooo2o.
...o2o......o2o.
...o2o......o2o.
...o2o......o2o.
...ooo......ooo.
................
................""", dict(WOOD, w=(232, 222, 196))),
    'POTBENCH': sprite("""
................
................
.......oo.......
......o22o......
.....o2222o.....
..oooo2222oooo..
..o3333333333o..
..oooooooooooo..
...o2o....o2o...
...o2o....o2o...
...o2oooooo2o...
...o2o....o2o...
...o2o....o2o...
...ooo....ooo...
................
................""", dict(WOOD, **{'2': (130, 120, 116)})),
    'RACK': sprite("""
................
..oo........oo..
..o2oooooooo2o..
..o233333333.o..
..o2oooooooo2o..
..o2...pp...2o..
..o2..pccp..2o..
..o2oooooooo2o..
..o233333333.o..
..o2oooooooo2o..
..o2........2o..
..o2........2o..
..o2........2o..
..oo........oo..
................
................""", dict(WOOD, p=(70, 64, 60), c=(112, 106, 98))),
    'KILN': sprite("""
................
......oooo......
.....o3223o.....
....o322222o....
...o32222221o...
..o3222222221o..
..o3222222221o..
..o3222ooo221o..
..o322offfo21o..
..o32offfffo1o..
..o32offfffo1o..
..o32offfffo1o..
..oooooooooooo..
................
................
................""", dict(STONE, f=(230, 130, 40))),
    'PINBOARD': sprite("""
................
..oooooooooooo..
..o3333333333o..
..o3wwww33333o..
..o3wwww3ppp3o..
..o3wwww3ppp3o..
..o3wwww3ppp3o..
..o3333333333o..
..o33wwwww333o..
..o33wwwww333o..
..o3333333333o..
..oooooooooooo..
....o2o..o2o....
....o2o..o2o....
....ooo..ooo....
................""", dict(WOOD, w=(232, 222, 196), p=(196, 160, 90))),
    'RAW_MEAT': sprite("""
................
................
.....oooooo.....
...oo332222oo...
..o3322222221o..
..o3221122221o..
.o322111122221o.
.o222111122221o.
.o222211222221o.
.o22222222221o..
..o222222211o...
..o1222221oo....
...oo1111o......
.....oooo.......
................
................""", {'o': (90, 24, 24), '1': (150, 50, 50), '2': (190, 70, 66), '3': (236, 200, 190)}),
    'HIDE': sprite("""
................
..oo........oo..
..o2o......o2o..
...o2oooooo2o...
...o22333222o...
..o2223322222o..
..o2232222222o..
..o2222222232o..
..o2222222332o..
..o2233222222o..
...o22322222o...
...o2oooooo2o...
..o2o......o2o..
..oo........oo..
................
................""", {'o': (70, 46, 26), '2': (150, 108, 64), '3': (184, 142, 92)}),
    'FEATHER': sprite("""
................
.............oo.
............o3o.
...........o32o.
..........o322o.
.........o3221o.
........o3221o..
.......o3221o...
......o3221o....
.....o3221o.....
....o3221o......
...o3221o.......
...o221o........
..o1oo..........
.o1o............
................""", {'o': (60, 64, 80), '1': (120, 124, 140), '2': (196, 200, 214), '3': (240, 242, 248)}),
    'BONE': sprite("""
................
................
..oo........oo..
.o33o......o33o.
.o332oooooo233o.
..o22333333322o.
...o2222222222o.
..o22222222222o.
.o3322oooooo23o.
.o33o......o32o.
..oo........oo..
................
................
................
................
................""", {'o': (110, 100, 80), '2': (214, 206, 184), '3': (244, 240, 228)}),
    'CHITIN': sprite("""
................
................
.....oooooo.....
...oo233332oo...
..o2233333322o..
..o2223333222o..
.o221222222122o.
.o222122221222o.
.o222212212222o.
.o222221122222o.
..o2222112222o..
..o2222222222o..
...oo222222oo...
.....oooooo.....
................
................""", {'o': (26, 30, 20), '1': (40, 50, 30), '2': (70, 96, 50), '3': (120, 160, 90)}),
    'RAW_FISH': sprite("""
................
................
................
................
.o.....oooooo...
.oo..oo2333332o.
.o2oo222223332oo
.o222222222223.o
.o2222222222222o
.o2oo11111112oo.
.oo..oo111111o..
.o.....oooooo...
................
................
................
................""", {'o': (40, 60, 80), '1': (200, 196, 180), '2': (110, 140, 160), '3': (160, 188, 204)}),
    'SILK': sprite("""
................
................
.....oooooo.....
...oo333333oo...
..o3332222333o..
..o3322112233o..
.o332211112233o.
.o332211112233o.
.o333221122333o.
..o3332222333o..
..o3333333333o..
...oo333333oo...
.....oo33oo.....
.......3........
........3.......
.........3......""", {'o': (150, 150, 160), '1': (200, 200, 210), '2': (226, 226, 234), '3': (246, 246, 250)}),
    'BEESWAX': sprite("""
................
................
................
................
...oooooooooo...
..o3333333332o..
..o3222222221o..
..o3222222221o..
..o3222222221o..
..o3222222221o..
..o2111111111o..
...oooooooooo...
................
................
................
................""", {'o': (130, 96, 30), '1': (196, 150, 50), '2': (226, 186, 80), '3': (246, 216, 130)}),
    'HONEYCOMB': sprite("""
................
................
...oooooooooo...
..o2o22o22o22o..
..o3o33o33o33o..
..oooooooooooo..
..o22o22o22o2o..
..o33o33o33o3o..
..oooooooooooo..
..o2o22o22o22o..
..o3o33o33o33o..
..oooooooooooo..
................
................
................
................""", {'o': (150, 100, 20), '2': (230, 160, 30), '3': (250, 200, 70)}),
    'VENOM': sprite("""
................
................
.......oo.......
......o33o......
......o32o......
.....o3222o.....
....o322222o....
...o32221122o...
...o22211112o...
...o22111112o...
...o22111112o...
....o221112o....
.....oo222o.....
.......oo.......
................
................""", {'o': (40, 70, 20), '1': (110, 180, 40), '2': (150, 210, 60), '3': (210, 240, 150)}),
    'GLOW_SAC': sprite("""
................
................
................
.....oooooo.....
....o333333o....
...o33322333o...
...o32222223o...
..o3222112223o..
..o3221111223o..
..o3222112223o..
...o32222223o...
...o33322333o...
....o333333o....
.....oooooo.....
................
................""", {'o': (90, 120, 40), '1': (255, 255, 220), '2': (230, 250, 140), '3': (180, 220, 90)}),
    'LARGE_BONE': sprite("""
.ooo............
o333o...........
o3332o..........
.o3322o.........
..o2222o........
...o2222o.......
....o2222o......
.....o2222o.....
......o2222o....
.......o2222o...
........o2222o..
.........o2233o.
..........o2333o
...........o333o
............ooo.
................""", {'o': (110, 100, 80), '2': (214, 206, 184), '3': (244, 240, 228)}),
    'SCALES': sprite("""
................
................
...oo..oo..oo...
..o32oo32oo32o..
..o22oo22oo22o..
...oo..oo..oo...
.oo..oo..oo..oo.
o32oo32oo32oo32o
o22oo22oo22oo22o
.oo..oo..oo..oo.
...oo..oo..oo...
..o32oo32oo32o..
..o22oo22oo22o..
...oo..oo..oo...
................
................""", {'o': (50, 70, 50), '2': (110, 140, 90), '3': (170, 200, 140)}),
    'GUTS': sprite("""
................
................
....oooooo......
...o222222o.....
..o23oooo32o....
..o2o....o2o....
..o2o.oo.o2o....
..o2o.o2oo2o....
..o23oo222o.....
...o22222oooo...
....oooo22222o..
.......o2333o...
........oooo....
................
................
................""", {'o': (110, 40, 50), '2': (200, 110, 120), '3': (236, 170, 170)}),
    'FAT': sprite("""
................
................
................
....oooooo......
...o333332o.....
..o33333322oo...
..o3333332222o..
..o3333322222o..
..o2333222222o..
...o22222222o...
....oooooooo....
................
................
................
................
................""", {'o': (180, 160, 120), '2': (236, 226, 196), '3': (252, 248, 232)}),
    'SINEW': sprite("""
................
.oo.............
o32o............
.o32o...........
..o32o..........
...o32oo........
....o3322o......
.....oo2332o....
.......o2332o...
........oo233o..
..........o233o.
...........o23o.
............o3o.
.............oo.
................
................""", {'o': (120, 80, 60), '2': (200, 160, 130), '3': (236, 206, 180)}),
    'WHITE_MEAT': sprite(MEAT_ROWS, {'o': (150, 110, 90), '1': (220, 180, 160), '2': (240, 206, 188), '3': (252, 236, 226)}),
    'DARK_MEAT': sprite(MEAT_ROWS, {'o': (70, 20, 20), '1': (120, 40, 40), '2': (150, 56, 52), '3': (200, 150, 140)}),
    'ORGAN_MEAT': sprite("""
................
................
................
.....oooo.......
....o2222oo.....
...o222222oooo..
..o2223222222o..
..o2232222222o..
..o2222222222o..
...o22222222o...
....oo222222o...
......oo222o....
........ooo.....
................
................
................""", {'o': (60, 14, 20), '2': (130, 36, 44), '3': (180, 80, 90)}),
}
# Icons drawn from the shared shapes in tools/uniques.py (also used for each creature's own drop, below).
import json as _json, uniques as _uq
def shape_icon(shape, pal): return sprite(_uq.SHAPES[shape], pal)
def _p(o, one, two, three): return {'o': o, '1': one, '2': two, '3': three}
ICONS.update({
    'HORN': shape_icon('horn', _p((50, 40, 30), (110, 90, 66), (80, 64, 48), (180, 160, 128))),
    'ANTLER': shape_icon('antler', _p((80, 66, 48), (176, 150, 112), (120, 100, 74), (226, 208, 176))),
    'WOOL': shape_icon('cocoon', _p((150, 140, 120), (232, 226, 210), (210, 200, 184), (252, 250, 244))),
    'WHALE_OIL': shape_icon('vial', _p((40, 46, 56), (214, 170, 70), (120, 86, 54), (244, 220, 150))),
    'MANDIBLE': shape_icon('jaw', _p((40, 30, 20), (110, 80, 50), (80, 56, 36), (170, 130, 90))),
    'STINGER': shape_icon('spike', _p((30, 24, 20), (60, 48, 36), (200, 160, 40), (140, 120, 90))),
    'WING': shape_icon('wing', _p((90, 100, 110), (200, 214, 224), (150, 160, 170), (232, 240, 248))),
    'FORMIC_ACID': shape_icon('vial', _p((40, 46, 56), (210, 220, 170), (120, 86, 54), (240, 246, 220))),
    'GRUB': shape_icon('cocoon', _p((150, 130, 100), (238, 226, 196), (200, 180, 150), (252, 246, 232))),
    'RED_DYE': shape_icon('vial', _p((40, 46, 56), (176, 20, 40), (120, 86, 54), (230, 90, 100))),
    'SHELLAC': shape_icon('vial', _p((40, 46, 56), (200, 116, 30), (120, 86, 54), (240, 180, 90))),
    'FUR_PELT': shape_icon('pelt', _p((60, 40, 26), (130, 92, 60), (176, 140, 100), (180, 140, 100))),
    'BLUBBER': shape_icon('heart', _p((140, 110, 100), (236, 220, 206), (200, 160, 150), (252, 244, 236))),
    'TURTLE_SHELL': shape_icon('shell', _p((40, 46, 24), (100, 110, 56), (70, 60, 36), (150, 160, 90))),
    'FISH_OIL': shape_icon('vial', _p((40, 46, 56), (230, 210, 90), (120, 86, 54), (250, 240, 170))),
})
# v78: berries to eat, the lodestone compass and the map (the HUD band's middle)
ICONS.update({
    'BERRIES': sprite("""
................
................
.......g........
......gg........
.....g..g.......
....ooo.ooo.....
...o122o122o....
...o212o212o....
...o222o222o....
....ooo.ooo.....
......ooo.......
.....o122o......
.....o212o......
.....o222o......
......ooo.......
................""", {'o': (60, 14, 30), '1': (230, 140, 160), '2': (150, 30, 60), 'g': (70, 110, 40)}),
    'COMPASS': sprite("""
................
.......cc.......
......c..c......
......c..c......
.......cc.......
.......c........
......oooo......
....oo2222oo....
...o22233222o...
...o22233222o...
...o22211222o...
...o22211222o...
....oo2222oo....
......oooo......
................
................""", {'c': (190, 160, 110), 'o': (40, 36, 34), '2': (88, 82, 78), '3': (200, 60, 50), '1': (210, 210, 220)}),
    'MAP': sprite("""
................
................
..oooooooooooo..
..o1111111111o..
..o1122111311o..
..o1211113111o..
..o1111131111o..
..o1113311221o..
..o1131112111o..
..o1311111111o..
..o1111221111o..
..o1112211111o..
..oooooooooooo..
.......cc.......
................
................""", {'o': (120, 90, 60), '1': (226, 210, 170), '2': (110, 140, 90), '3': (190, 70, 50), 'c': (170, 140, 90)}),
})
# v80: fire, cooked food and water carriers (a third run of icons, ICON3_BASE on)
def toast(img, k=(0.62, 0.42, 0.26)):
    out = img.copy(); px = out.load()
    for y in range(16):
        for x in range(16):
            r, g, b, a = px[x, y]
            if a: px[x, y] = (int(r * k[0] + 24), int(g * k[1] + 10), int(b * k[2]), a)
    return out
BOWL_ROWS = """
................
................
................
................
................
....f.f..f.f....
...ffffffffff...
..o2222222222o..
..o1222222221o..
...o12222221o...
...o11222211o...
....o111111o....
.....oooooo.....
................
................
................"""
def bowl(food, dot):
    img = sprite(BOWL_ROWS, {'o': (70, 48, 30), '1': (120, 84, 52), '2': (150, 108, 70), 'f': food}); px = img.load()
    for x, y in ((5, 5), (8, 6), (10, 5), (4, 6), (11, 6)): px[x, y] = dot + (255,)
    return img
SKIN_ROWS = """
................
.......cc.......
.......oo.......
......o11o......
.....o1111o.....
....o111111o....
...o11111111o...
...o1ww11111o...
...owwwwwwwwo...
...owwwwwwwwo...
...owwwwwwwwo...
....owwwwwwo....
.....oooooo.....
................
................
................"""
def skin(level):  # level 0..4: how many of the bottom rows show water
    rows = SKIN_ROWS.split('\n')
    water_rows = [8, 9, 10, 11, 7]
    keep = set(water_rows[4 - level:]) if level else set()
    rows = [r if (i in keep or i not in water_rows) else r.replace('w', '1') for i, r in enumerate(rows)]
    return sprite('\n'.join(rows), {'o': (70, 46, 28), '1': (158, 118, 76), 'w': (84, 136, 196), 'c': (190, 160, 110)})
ICONS.update({
    'COOKED_MEAT': toast(ICONS['RAW_MEAT']),
    'COOKED_FOWL': toast(ICONS['WHITE_MEAT'], (0.8, 0.6, 0.4)),
    'COOKED_ORGAN': toast(ICONS['ORGAN_MEAT']),
    'COOKED_FISH': toast(ICONS['RAW_FISH'], (0.85, 0.7, 0.5)),
    'ROAST_GRUBS': toast(ICONS['GRUB'], (0.8, 0.6, 0.35)),
    'ROAST_ROOTS': bowl((214, 140, 60), (240, 190, 90)),
    'COOKED_BEANS': bowl((140, 80, 50), (180, 110, 70)),
    'PARCHED_GRAIN': bowl((214, 186, 120), (240, 220, 160)),
    'COOKED_MUSHROOMS': bowl((150, 120, 96), (200, 176, 150)),
    'STEW': sprite(POT_ROWS.replace("....o233332o....\n.....o2332o.....", "....owwwwwwo....\n.....o2332o....."),
                   dict(clay_pal((146, 72, 40), (180, 96, 54), (212, 126, 76), (84, 40, 22)), w=(150, 86, 40))),
    'POT_BOILED': sprite(POT_ROWS.replace("....o233332o....\n.....o2332o.....", "....owwwwwwo....\n.....o2332o....."),
                         dict(clay_pal((146, 72, 40), (180, 96, 54), (212, 126, 76), (84, 40, 22)), w=(150, 196, 236))),
    'SKIN_EMPTY': skin(0), 'SKIN_1': skin(1), 'SKIN_2': skin(2), 'SKIN_3': skin(3), 'SKIN_FULL': skin(4),
    'CAMPFIRE': sprite("""
................
................
.......y........
......yy........
......yry.......
.....yrry.y.....
.....rrrryy.....
....yrr1rry.....
.....r111r......
...bbbr1rbbb....
....bbbbbbb.....
..ss.bbbbb.ss...
.s33s.....s33s..
.sssss333sssss..
...sssssssss....
................""", {'y': (250, 210, 80), 'r': (230, 100, 30), '1': (255, 240, 170), 'b': (110, 72, 40), 's': (90, 88, 84), '3': (130, 128, 122)}),
})
# v82: the bedroll and the bed
ICONS.update({
    'BEDROLL': sprite("""
................
................
................
................
................
................
....ppp.........
...p333p........
..p31113p.......
..p31113oooooo..
..p311131111110.
...p333p2222220.
....ppp.oooooo..
................
................
................""", {'p': (110, 86, 56), '3': (190, 160, 110), '1': (150, 120, 80), 'o': (70, 50, 32), '2': (120, 88, 56), '0': (70, 50, 32)}),
    'BED': sprite("""
................
................
................
..h.............
..hh............
..hhw...........
..hhwwbbbbbbbb..
..hhmmbbbbbbbbb.
..hhmmmmmmmmmmm.
..hfffffffffffff
..hf..........f.
..l...........l.
..l...........l.
................
................
................""", {'h': (110, 76, 44), 'w': (236, 232, 222), 'b': (160, 60, 48), 'm': (210, 196, 160), 'f': (140, 98, 58), 'l': (96, 66, 38)}),
})
# v83: metal tools (copper, bronze, iron): knife, axe, pick and shovel, the head in the metal's colours
MKNIFE = """
................
................
...........k....
..........kbk...
.........kbak...
........kbak....
.......kbak.....
......kbak......
.....kbak.......
....oka k.......
...o32ok........
..o32o..........
.o32o...........
.o2o............
..o.............
................"""
MAXE = """
................
.....kkkk.......
....kbbbak......
...kbbbaak......
...kbbaakkoo....
....kbakko32o...
.....kkko32o....
.......o32o.....
......o32o......
.....o32o.......
....o32o........
...o32o.........
..o32o..........
..o2o...........
...o............
................"""
MPICK = """
................
....kkkk........
...kbbbakk......
..kbak..kakk....
..kk....o3kak...
.......o32okak..
......o32o..kak.
.....o32o....kk.
....o32o.....k..
...o32o.........
..o32o..........
.o32o...........
.o2o............
..o.............
................
................"""
MSHOVEL = """
................
.............o..
............o3o.
...........o32o.
..........o32o..
.........o32o...
....kkk.o32o....
...kbbaka2o.....
..kbbbaak.......
..kbbaaak.......
..kbaaak........
...kaak.........
....kk..........
................
................
................"""
METALS = {'COPPER': ((90, 46, 24), (196, 110, 60), (236, 160, 110)),
          'BRONZE': ((86, 60, 24), (184, 136, 60), (230, 196, 120)),
          'IRON': ((50, 52, 58), (128, 132, 140), (196, 200, 208))}
MWOOD = {'o': (54, 36, 22), '2': (106, 76, 46), '3': (138, 102, 64)}
for _m, (_k, _a, _b) in METALS.items():
    for _t, _rows in (('KNIFE', MKNIFE), ('AXE', MAXE), ('PICK', MPICK), ('SHOVEL', MSHOVEL)):
        ICONS[_m + '_' + _t] = sprite(_rows, dict(MWOOD, k=_k, a=_a, b=_b))
# v84: charcoal, ingots, the smelter and the anvil
INGOT_ROWS = """
................
................
................
................
................
.......kkkkkk...
......kbbbbbak..
.....kbbbbbaak..
....kbbbbbaaak..
...kaaaaaaaaak..
...kaaaaaaaak...
...kaaaaaaak....
...kkkkkkkk.....
................
................
................"""
def ingot(k, a, b): return sprite(INGOT_ROWS, {'k': k, 'a': a, 'b': b})
ICONS.update({
    'CHARCOAL': sprite("""
................
................
................
.......kk.......
.....kkaakk.....
....kaabbaak....
...kaabkkbaak...
...kabk..kbak...
...kaakkkkaak...
....kaaaaaak....
...kkkaaaakkk...
..kaaakkkkaaak..
..kaabbak.kaak..
...kkkkk...kk...
................
................""", {'k': (20, 18, 18), 'a': (48, 44, 42), 'b': (84, 78, 74)}),
    'COPPER_INGOT': ingot((90, 46, 24), (190, 104, 56), (236, 160, 110)),
    'TIN_INGOT': ingot((80, 84, 90), (176, 180, 186), (226, 228, 232)),
    'BRONZE_INGOT': ingot((86, 60, 24), (184, 136, 60), (230, 196, 120)),
    'IRON_BLOOM': sprite("""
................
................
................
................
......kkkk......
....kkaabakk....
...kaababaaak...
..kabaakaabak...
..kaakaabaaak...
..kabaaakbaak...
...kaabaaaak....
....kkaabkk.....
......kkk.......
................
................
................""", {'k': (36, 28, 26), 'a': (92, 70, 60), 'b': (150, 110, 90)}),
    'IRON_INGOT': ingot((50, 52, 58), (120, 124, 132), (190, 194, 202)),
    'LEAD_INGOT': ingot((40, 42, 52), (90, 94, 110), (140, 146, 164)),
    'SILVER_INGOT': ingot((96, 100, 108), (200, 204, 212), (246, 248, 252)),
    'GOLD_INGOT': ingot((110, 76, 10), (224, 176, 40), (252, 226, 120)),
    'SMELTER': sprite("""
................
......kkkk......
......kaak......
......kaak......
....kkkaakkk....
....kaaaaaak....
...kaabaabaak...
...kaaaaaaaak...
..kaabaaaabaak..
..kaaakkkkaaak..
..kabakrrkabak..
..kaaakyrkaaak..
..kaaakrrkaaak..
..kkkkkkkkkkkk..
................
................""", {'k': (50, 48, 46), 'a': (120, 116, 110), 'b': (150, 146, 140), 'r': (230, 100, 30), 'y': (250, 210, 80)}),
    'ANVIL': sprite("""
................
................
................
................
..kkkkkkkkkkk...
kkaaaaaaaaaaak..
.kkbbbbbbbbbak..
...kaaaaaaaak...
.....kaaaak.....
.....kaaaak.....
.....kaaaak.....
....kwwwwwwk....
...kwwwwwwwwk...
...kkkkkkkkkk...
................
................""", {'k': (44, 42, 40), 'a': (112, 108, 104), 'b': (150, 146, 142), 'w': (110, 80, 50)}),
})
# v85: weapons and armour
SPEAR_ROWS = """
.............kk.
............kbak
...........kbak.
..........kak...
.........o3k....
........o32o....
.......o32o.....
......o32o......
.....o32o.......
....o32o........
...o32o.........
..o32o..........
.o32o...........
.o2o............
..o.............
................"""
SWORD_ROWS = """
..............k.
.............kbk
............kbak
...........kbak.
..........kbak..
.........kbak...
........kbak....
...kk..kbak.....
....kkkbak......
.....kkak.......
.....ookk.......
....o32o.kk.....
...o32o.........
..o32o..........
...oo...........
................"""
ARMOR_ROWS = [
"""
................
................
................
.....kkkkkk.....
....kbbbbbak....
...kbbbbbaaak...
...kbbbaaaaak...
...kbaaaaaaak...
...kaaaaaaaak...
...kak....kak...
...kk......kk...
................
................
................
................
................""",
"""
................
................
...kkk....kkk...
..kbbbkkkkbaak..
..kbbbbbbbaaak..
..kbbbbbbaaaak..
...kkbbbaaakk...
....kbbbaaak....
....kbbaaaak....
....kbbaaaak....
....kbaaaaak....
....kaaaaaak....
....kkkkkkkk....
................
................
................""",
"""
................
................
....kkkkkkkk....
....kbbbbaak....
....kbbbaaak....
....kbbkkaak....
....kbbk.kak....
....kbak.kak....
....kbak.kak....
....kbak.kak....
....kbak.kak....
....kaak.kak....
....kkkk.kkk....
................
................
................""",
"""
................
................
................
................
................
....kkk...kkk...
....kbk...kbk...
....kbk...kbk...
....kbk...kbk...
...kbak..kbak...
..kbaak.kbaak...
..kkkkk.kkkkk...
................
................
................
................"""]
ARMOR_PAL = [((70, 46, 28), (150, 110, 70), (196, 156, 110)),    # hide
             ((80, 56, 36), (150, 116, 80), (214, 190, 150)),    # fur
             ((30, 40, 34), (70, 96, 76), (120, 150, 120)),      # chitin
             ((86, 60, 24), (184, 136, 60), (230, 196, 120)),    # bronze
             ((50, 52, 58), (128, 132, 140), (196, 200, 208))]   # iron
for _mi, (_k, _a, _b) in enumerate(ARMOR_PAL):
    for _pi in range(4):
        ICONS['ARMOR_%d' % (_mi * 4 + _pi)] = sprite(ARMOR_ROWS[_pi], {'k': _k, 'a': _a, 'b': _b})
ICONS.update({
    'ARROW': sprite("""
................
.............kk.
............kbk.
...........kbk..
..........o3k...
.........o3o....
........o3o.....
.......o3o......
......o3o.......
.....o3o........
..ff.3o.........
..fff3..........
...fff..........
..f..f..........
................
................""", {'o': (54, 36, 22), '3': (150, 112, 70), 'k': (40, 42, 48), 'b': (110, 114, 124), 'f': (236, 232, 222)}),
    'BOW': sprite("""
................
..........ooo...
........oo32o...
.......o32o.s...
......o32o..s...
.....o32o...s...
.....o3o....s...
....o32o....s...
....o32o....s...
....o32o....s...
.....o3o....s...
.....o32o...s...
......o32o..s...
.......o32o.s...
........oo32o...
..........ooo...""", {'o': (54, 36, 22), '2': (106, 76, 46), '3': (150, 112, 70), 's': (220, 214, 196)}),
    'FLINT_SPEAR': sprite(SPEAR_ROWS, dict(MWOOD, k=(40, 42, 48), a=(80, 84, 96), b=(130, 134, 150))),
    'COPPER_SPEAR': sprite(SPEAR_ROWS, dict(MWOOD, k=METALS['COPPER'][0], a=METALS['COPPER'][1], b=METALS['COPPER'][2])),
    'BRONZE_SPEAR': sprite(SPEAR_ROWS, dict(MWOOD, k=METALS['BRONZE'][0], a=METALS['BRONZE'][1], b=METALS['BRONZE'][2])),
    'BRONZE_SWORD': sprite(SWORD_ROWS, dict(MWOOD, k=METALS['BRONZE'][0], a=METALS['BRONZE'][1], b=METALS['BRONZE'][2])),
    'IRON_SWORD': sprite(SWORD_ROWS, dict(MWOOD, k=METALS['IRON'][0], a=METALS['IRON'][1], b=METALS['IRON'][2])),
})
ICONS.update({  # v92: the nav tower beacon
    'BEACON': sprite("""
.......rr.......
......rrrr......
.......rr.......
.......cc.......
.......cc.......
....cccccccc....
.......cc.......
.......cc.......
.......cc.......
.....c.cc.c.....
.......cc.......
.......cc.......
.......cc.......
....wwwwwwww....
....wwwwwwww....
................""", {'r': (240, 80, 60), 'c': (190, 110, 60), 'w': (120, 86, 54)}),
})
ICONS.update({  # v89: the watch and the thermometer
    'WATCH': sprite("""
................
.......cc.......
......c..c......
.....kkkkkk.....
....kbbbbbbk....
...kbwwwwwwbk...
...kbwwkwwwbk...
...kbwwkwwwbk...
...kbwwkkkwbk...
...kbwwwwwwbk...
...kbwwwwwwbk...
....kbbbbbbk....
.....kkkkkk.....
................
................
................""", {'k': (86, 60, 24), 'b': (196, 150, 70), 'w': (240, 234, 214), 'c': (196, 150, 70)}),
    'THERMOMETER': sprite("""
................
.......kk.......
......kwwk......
......kwwk......
......kwwk......
......kwwk......
......kwrk......
......kwrk......
......kwrk......
......kwrk......
.....kwrrrk.....
.....krrrrk.....
.....krrrrk.....
......kkkk......
................
................""", {'k': (96, 100, 108), 'w': (226, 232, 236), 'r': (200, 40, 40)}),
})
ICON_ORDER3 = ['COOKED_MEAT', 'COOKED_FOWL', 'COOKED_ORGAN', 'COOKED_FISH', 'ROAST_GRUBS', 'ROAST_ROOTS', 'COOKED_BEANS', 'PARCHED_GRAIN',
               'COOKED_MUSHROOMS', 'STEW', 'POT_BOILED', 'SKIN_EMPTY', 'SKIN_1', 'SKIN_2', 'SKIN_3', 'SKIN_FULL', 'CAMPFIRE', 'BEDROLL', 'BED',
               'COPPER_KNIFE', 'COPPER_AXE', 'COPPER_PICK', 'COPPER_SHOVEL', 'BRONZE_KNIFE', 'BRONZE_AXE', 'BRONZE_PICK', 'BRONZE_SHOVEL',
               'IRON_KNIFE', 'IRON_AXE', 'IRON_PICK', 'IRON_SHOVEL',
               'CHARCOAL', 'COPPER_INGOT', 'TIN_INGOT', 'BRONZE_INGOT', 'IRON_BLOOM', 'IRON_INGOT', 'LEAD_INGOT', 'SILVER_INGOT', 'GOLD_INGOT', 'SMELTER', 'ANVIL',
               'ARROW', 'BOW', 'FLINT_SPEAR', 'COPPER_SPEAR', 'BRONZE_SPEAR', 'BRONZE_SWORD', 'IRON_SWORD'] + ['ARMOR_%d' % i for i in range(20)] + ['WATCH', 'THERMOMETER', 'BEACON']
ICON3_BASE = 870
# Each creature's own drop (tools/mobs.py writes the list): one icon each, the shape in the creature's colours.
UNIQUE_ICONS = _json.load(open(os.path.join(os.path.dirname(os.path.abspath(__file__)), 'unique_icons.json')))
UNIQUE_ICON_BASE = 544
# A second run of icons (ICON2_BASE on), past the block tiles.
ICON_ORDER2 = ['SILK', 'BEESWAX', 'HONEYCOMB', 'VENOM', 'GLOW_SAC', 'LARGE_BONE', 'SCALES', 'GUTS', 'FAT', 'SINEW', 'WHITE_MEAT', 'DARK_MEAT', 'ORGAN_MEAT',
               'HORN', 'ANTLER', 'WOOL', 'WHALE_OIL', 'MANDIBLE', 'STINGER', 'WING', 'FORMIC_ACID', 'GRUB', 'RED_DYE', 'SHELLAC', 'FUR_PELT', 'BLUBBER', 'TURTLE_SHELL', 'FISH_OIL', 'BERRIES', 'COMPASS', 'MAP']
ICON2_BASE = 512
# Order must match ICON_* in src/icons.h (written below).
ICON_ORDER = ['STICK', 'FLINT', 'FIBER', 'CORDAGE', 'CLAY', 'REED', 'PAPER', 'POT_WET', 'POT_LEATHER', 'POT_DRY', 'POT',
              'POT_WATER', 'SHARDS', 'FORMER', 'KNIFE', 'AXE', 'HAMMER', 'DIGGER', 'NOTEBOOK', 'PAGE', 'BOOK',
              'STUDY', 'POTBENCH', 'RACK', 'KILN', 'PINBOARD', 'RAW_MEAT', 'HIDE', 'FEATHER', 'BONE', 'CHITIN', 'RAW_FISH']
ICON_BASE = 128  # atlas tile of the first icon (row 8)
# Block tiles beyond the first 128 (must match the Tex enum values in src/blocks.h)
EXTRA_TILES = {'LAVA2': 160, 'LAVA3': 161, 'LAVA4': 162, 'MOSS': 163, 'MYCELIUM': 164, 'GLOWCAP': 165, 'HANGING_ROOTS': 166, 'CAVE_VINES': 167, 'GLOW_MOSS': 168, 'LICHEN': 169, 'ICICLE': 170, 'BLUE_ICE': 171, 'PERMAFROST': 172, 'FROST_CRYSTAL': 173, 'PUFFBALL': 174, 'AMETHYST': 175, 'CALCITE': 176, 'CRYSTAL_SHARD': 177, 'DRIPSTONE': 178, 'STALACTITE': 179, 'FOSSIL': 180, 'SULFUR_CRYSTAL': 181, 'ACID': 182, 'WEB': 183, 'RESIN': 184, 'EGGS': 185, 'BONES': 186, 'BLIGHT': 187, 'FERN': 188, 'FLOWERS_Y': 189, 'FLOWERS_R': 190, 'FLOWERS_B': 191, 'HEATHER': 192, 'BERRY_BUSH': 193, 'SHRUB': 194, 'DEAD_BUSH': 195, 'CACTUS': 196, 'SUCCULENT': 197, 'LILY_PAD': 198, 'SEAGRASS_BED': 199, 'CORAL_RED': 200, 'CORAL_YELLOW': 201, 'ACACIA_SIDE': 202, 'ACACIA_LEAVES': 203, 'JUNGLE_SIDE': 204, 'JUNGLE_LEAVES': 205, 'WILLOW_LEAVES': 206, 'PALM_SIDE': 207, 'PALM_LEAVES': 208, 'PAHOEHOE': 209, 'AA': 210, 'COLUMN_BASALT_TOP': 211, 'COLUMN_BASALT': 212, 'PILLOW_BASALT': 213, 'PUMICE': 214, 'PETRIFIED_WOOD': 215, 'FULGURITE': 216, 'IMPACT_GLASS': 217, 'SELENITE': 218, 'NODULES': 219, 'HORNFELS': 220, 'SAPROLITE': 221, 'RED_SANDSTONE': 222, 'SEPTARIAN': 223, 'REACTOR_ORE': 224, 'SALT_WATER': 225, 'BRACKISH_WATER': 226, 'MUDDY_WATER': 227, 'MUD_POOL': 228, 'TAR_POOL': 229, 'CRUDE_OIL': 230, 'BRINE': 231, 'SLUSH': 232, 'HOT_WATER': 233, 'QUICKSAND': 234, 'LOAM': 235, 'SILT': 236, 'CLAY_SOIL': 237, 'SHALE': 238, 'CONGLOMERATE': 239, 'QUARTZITE': 240, 'SCREE': 241, 'REGOLITH': 242, 'SHELLS': 243, 'DRIFTWOOD': 244}

# Mob textures (v60): light, near-white patterns the renderer tints with each creature's colours. Tiles MOB_TEX0 on.
MOB_TEX0 = 500
MOB_TEX = ['FUR', 'SHORTHAIR', 'FEATHER', 'SCALE', 'CHITIN', 'SKIN', 'FISH', 'SHELL']
def mob_textures():
    import math
    def g(v): v = max(0, min(255, int(v))); return (v, v, v, 255)
    out = {}
    r = random.Random(900)
    img = Image.new('RGBA', (16, 16)); p = img.load()  # fur: soft strands running down
    for y in range(16):
        for x in range(16): p[x, y] = g(215 + 25 * math.sin(x * 1.9 + y * 0.35 + r.random()) + r.random() * 15)
    for k in range(22):
        x, y = r.randrange(16), r.randrange(14)
        for d in range(3): p[x, (y + d) % 16] = g(175 + r.random() * 20)
    out['FUR'] = img
    img = Image.new('RGBA', (16, 16)); p = img.load()  # short hair: fine speckle
    for y in range(16):
        for x in range(16): p[x, y] = g(222 + r.random() * 30 - (12 if (x + y * 3) % 7 == 0 else 0))
    out['SHORTHAIR'] = img
    img = Image.new('RGBA', (16, 16)); p = img.load()  # feathers: overlapping scallops in rows
    for y in range(16):
        for x in range(16):
            row = y // 4; xx = (x + (2 if row % 2 else 0)) % 4; yy = y % 4
            edge = yy == 3 or (yy >= 2 and (xx == 0 or xx == 3))
            p[x, y] = g(178 if edge else 238 - yy * 8 + r.random() * 8)
    out['FEATHER'] = img
    img = Image.new('RGBA', (16, 16)); p = img.load()  # reptile scales: a staggered grid of plates
    for y in range(16):
        for x in range(16):
            row = y // 3; xx = (x + (2 if row % 2 else 0)) % 4
            p[x, y] = g(170 if (y % 3 == 2 or xx == 0) else 235 + r.random() * 15)
    out['SCALE'] = img
    img = Image.new('RGBA', (16, 16)); p = img.load()  # chitin: shiny plates with a sheen and seams
    for y in range(16):
        for x in range(16):
            v = 205 + 40 * math.exp(-((x - 5) ** 2 + (y - 4) ** 2) / 10.0)
            if y % 5 == 4 or x == 8: v = 160
            p[x, y] = g(v + r.random() * 6)
    out['CHITIN'] = img
    img = Image.new('RGBA', (16, 16)); p = img.load()  # bare skin: wrinkles
    for y in range(16):
        for x in range(16): p[x, y] = g(228 + 18 * math.sin(y * 1.3 + 1.5 * math.sin(x * 0.7)) + r.random() * 8)
    out['SKIN'] = img
    img = Image.new('RGBA', (16, 16)); p = img.load()  # fish scales: small arcs, a paler belly line
    for y in range(16):
        for x in range(16):
            row = y // 2; xx = (x + (1 if row % 2 else 0)) % 3
            v = 182 if (y % 2 == 1 and xx == 0) else 236 + r.random() * 12
            if y >= 13: v += 15
            p[x, y] = g(v)
    out['FISH'] = img
    img = Image.new('RGBA', (16, 16)); p = img.load()  # shell: growth rings
    for y in range(16):
        for x in range(16): p[x, y] = g(222 + 22 * math.sin(math.hypot(x - 7.5, y - 7.5) * 1.6) + r.random() * 6)
    out['SHELL'] = img
    return out

def main():
    blocks = build_blocks()
    top = max([len(TEX_ORDER) - 1, ICON_BASE + len(ICON_ORDER) - 1] + list(EXTRA_TILES.values()))
    H = max(256, (top // 16 + 1) * 16)  # (taller than 256 once there are more than 256 tiles: up to 1024 tiles)
    assert H <= 2048, 'atlas full'
    atlas = Image.new('RGBA', (256, H), (0, 0, 0, 0))
    for i, n in enumerate(TEX_ORDER):
        atlas.paste(blocks[n], ((i % 16) * 16, (i // 16) * 16))
    import plants as PL
    for i, n in enumerate(PL.tex_names()): EXTRA_TILES[n] = PL.tile_of(i)
    top = max(top, max(EXTRA_TILES.values()))
    H = max(256, (top // 16 + 1) * 16)
    atlas2 = Image.new('RGBA', (256, H), (0, 0, 0, 0)); atlas2.paste(atlas, (0, 0)); atlas = atlas2
    for n, i in EXTRA_TILES.items():  # (block tiles past 128, after the icons)
        atlas.paste(blocks[n], ((i % 16) * 16, (i // 16) * 16))
    MT = mob_textures()
    top = max(top, MOB_TEX0 + len(MOB_TEX) - 1)
    H = max(H, (top // 16 + 1) * 16)
    if atlas.size[1] < H:
        a3 = Image.new('RGBA', (256, H), (0, 0, 0, 0)); a3.paste(atlas, (0, 0)); atlas = a3
    for k, n in enumerate(MOB_TEX):
        t = MOB_TEX0 + k
        atlas.paste(MT[n], ((t % 16) * 16, (t // 16) * 16))
    top = max(top, ICON2_BASE + len(ICON_ORDER2) - 1)
    H = max(H, (top // 16 + 1) * 16)
    if atlas.size[1] < H:
        a3 = Image.new('RGBA', (256, H), (0, 0, 0, 0)); a3.paste(atlas, (0, 0)); atlas = a3
    for i, n in enumerate(ICON_ORDER2):
        t = ICON2_BASE + i
        atlas.paste(ICONS[n], ((t % 16) * 16, (t // 16) * 16))
    assert ICON2_BASE + len(ICON_ORDER2) <= UNIQUE_ICON_BASE
    for i, n in enumerate(ICON_ORDER3):
        t = ICON3_BASE + i
        atlas.paste(ICONS[n], ((t % 16) * 16, (t // 16) * 16))
    assert ICON3_BASE + len(ICON_ORDER3) <= 944
    top = max(top, UNIQUE_ICON_BASE + len(UNIQUE_ICONS) - 1)
    H = max(H, (top // 16 + 1) * 16)
    if atlas.size[1] < H:
        a3 = Image.new('RGBA', (256, H), (0, 0, 0, 0)); a3.paste(atlas, (0, 0)); atlas = a3
    for i, u in enumerate(UNIQUE_ICONS):
        t = UNIQUE_ICON_BASE + i
        atlas.paste(shape_icon(u['shape'], _uq.palette(u['name'], u['shape'], tuple(u['c1']), tuple(u['c2']))), ((t % 16) * 16, (t // 16) * 16))
    for i, n in enumerate(ICON_ORDER):
        t = ICON_BASE + i
        atlas.paste(ICONS[n], ((t % 16) * 16, (t // 16) * 16))
    # The built blocks (tools/building.py): brick, smooth and chiseled stones and the rest, from tile 1024 on.
    import building as BLD
    bt = BLD.tiles(atlas, BLD.tex_indices())
    top = max(top, BLD.BUILD_TILE0 + len(bt) - 1)
    H = max(H, (top // 16 + 1) * 16)
    assert H <= 1280, 'atlas full: tiles 1280 on are the content blocks\' (src/content.h CONTENT_TILE0)'
    if atlas.size[1] < H:
        a3 = Image.new('RGBA', (256, H), (0, 0, 0, 0)); a3.paste(atlas, (0, 0)); atlas = a3
    for i, img in enumerate(bt):
        t = BLD.BUILD_TILE0 + i
        atlas.paste(img, ((t % 16) * 16, (t // 16) * 16))
    BLD.write_header()
    px = list(atlas.getdata()) if not hasattr(atlas, 'get_flattened_data') else list(atlas.get_flattened_data())
    out = ['// Generated by tools/atlas.py: block tiles and item icons, 256 wide RGBA, 16 tiles a row. Colours are halved',
           '// (the shaders scale texels by 2). Do not edit by hand.', '#pragma once', '#include <cstdint>',
           'constexpr int ICON_BASE = %d;' % ICON_BASE,
           'constexpr int ATLAS_H = %d;  // pixel rows (16 a row of tiles)' % H,
           'enum IconId { ' + ', '.join('ICON_' + n for n in ICON_ORDER + ICON_ORDER2 + ICON_ORDER3) + ', ICON_COUNT };',
           'constexpr int ICON2_BASE = %d, ICON_N1 = %d;  // (icons from ICON_N1 on sit at ICON2_BASE on)' % (ICON2_BASE, len(ICON_ORDER)),
           'constexpr int UNIQUE_ICON_BASE = %d;  // (tile of each creature\'s own drop, in UNIQUE_DROPS order)' % UNIQUE_ICON_BASE,
           'constexpr int ICON3_BASE = %d, ICON_N2 = %d;  // (icons from ICON_N2 on sit at ICON3_BASE on)' % (ICON3_BASE, len(ICON_ORDER) + len(ICON_ORDER2)),
           'inline int iconTile(int ic) { return ic < ICON_N1 ? ICON_BASE + ic : ic < ICON_N2 ? ICON2_BASE + (ic - ICON_N1) : ICON3_BASE + (ic - ICON_N2); }',
           'enum MobTex { ' + ', '.join('MT_TEX_%s = %d' % (n, MOB_TEX0 + k) for k, n in enumerate(MOB_TEX)) + ' };  // (creature textures, tinted)',
           '// The pixels are compiled once, in atlas.cpp (which defines ATLAS_PIXELS before including this).',
           'extern const uint8_t ATLAS_RGBA[256 * ATLAS_H * 4];',
           '#ifdef ATLAS_PIXELS',
           'extern const uint8_t ATLAS_RGBA[256 * ATLAS_H * 4] = {']
    vals = []
    for (r, g, b, a) in px:
        if a < 128: vals += [0, 0, 0, 0]
        else: vals += [r // 2, g // 2, b // 2, 255]
    for i in range(0, len(vals), 64):
        out.append(','.join(map(str, vals[i:i + 64])) + ',')
    out.append('};')
    out.append('#endif')
    with open(os.path.join(ROOT, 'src', 'atlas_data.h'), 'w') as f:
        f.write('\n'.join(out) + '\n')
    if len(sys.argv) > 1:
        atlas.resize((1024, H * 4), Image.NEAREST).save(sys.argv[1])
    print('wrote src/atlas_data.h: %d block tiles, %d icons' % (len(TEX_ORDER), len(ICON_ORDER)))

main()

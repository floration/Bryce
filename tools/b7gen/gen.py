# Builder 7: the big item batch (v104). Writes src/content_b7.cpp. Run: python3 tools/b7gen/gen.py
# Families: colour sets (ten dyes), dyed clothes, more clothes, foods and drinks, jewellery, hardware, furniture, tools.
import os, sys
ROOT = sys.argv[1] if len(sys.argv) > 1 else '.'
ITEM_RANGES = [(5400, 5600), (5905, 6200), (6527, 6800), (7216, 7400), (7742, 7990)]
BLOCK_RANGES = [(3250, 3400), (3492, 3600), (4010, 4090)]
def gen_ids(rs):
    for a, b in rs:
        for i in range(a, b): yield i
IIDS = gen_ids(ITEM_RANGES); BIDS = gen_ids(BLOCK_RANGES)
items, blocks, recipes, procs = [], [], [], []
def cs(s): return '"' + s.replace('\\', '\\\\').replace('"', '\\"') + '"'
def ref(r):
    if isinstance(r, int): return str(r)
    if r.startswith(('IT_', 'B(', 'blockItem', 'DYE', 'I_')) or r[0].isdigit() or r.startswith('Z'): return r
    return cs(r)
def ins(l): return '{' + ', '.join('{%s, %d}' % (ref(a), n) for a, n in l) + '}'
def at(a):
    return {'hand': 'AT_HAND', 'bench': 'AT_BENCH', 'anvil': 'AT_ANVIL', 'fire': 'AT_CAMPFIRE', 'smelter': 'AT_SMELTER'}.get(a, ref(a) if not isinstance(a, int) else str(a))
def R(name, out, n, inl, where='bench', tool='TOOL_NONE', tier=0, titem=None):
    recipes.append('    {%s, %s, %d, %s, %s, %s, %d%s},' % (cs(name), ref(out), n, ins(inl), at(where), tool, tier, (', ' + ref(titem)) if titem is not None else ''))
def P(st, inl, out, n, secs, heat=0, name=None, out2=None):
    o2 = ', %s, %d' % (ref(out2[0]), out2[1]) if out2 else ', -1, 0'
    procs.append('    {%s, %s, %s, %d, %.1ff, %d%s, %s},' % (at(st), ins(inl), ref(out), n, secs, heat, o2, cs(name) if name else 'nullptr'))
def item(expr):
    i = next(IIDS); items.append('    ' + expr.replace('@ID', str(i)) + ','); return i
import re, glob
OLD = {}
for f in glob.glob(os.path.join(ROOT, 'src', 'content*.cpp')):
    if 'b7' in f: continue
    for m in re.finditer(r'CT\((CT_[A-Z]+),\s*0x([0-9a-fA-F]+)\)', open(f).read()): OLD.setdefault(m.group(1), set()).add(int(m.group(2), 16))
def snap(pat, col, lim=70):
    best, bd = col, lim * lim
    for c in OLD.get(pat, ()):
        d = sum((((c >> s) & 255) - ((col >> s) & 255)) ** 2 for s in (0, 8, 16))
        if d < bd: best, bd = c, d
    return best
SNAP = [False]
def place(name, desc, form, pat, col, pat2=None, col2=None, hard=1.0, tool='TOOL_AXE', emit=0, use='CU_NONE', arg=0, solid=True, flam=False, tree=''):
    if SNAP[0]:
        col = snap(pat, col)
        if col2 is not None: col2 = snap(pat2 or pat, col2)
    i = next(IIDS); b = next(BIDS)
    items.append('    cPlace(%d, %s, %s, %d, %s),' % (i, cs(tree), cs(name), b, cs(desc)))
    side = 'CT(%s, 0x%06x)' % (pat2 or pat, col2 if col2 is not None else col)
    blocks.append('    {%d, %d, %s, %s, CT(%s, 0x%06x), %s, %.2ff, %s, %d, %s, %d, %s, %s},' % (b, i, cs(name), form, pat, col, side, hard, tool, emit, use, arg, 'true' if solid else 'false', 'true' if flam else 'false'))
    return i

# ---------------------------------------------------------------- colour sets
DYES = [('Red', 'DYE_RED', 0xb83030), ('Yellow', 'DYE_YELLOW', 0xe0c030), ('Blue', 'DYE_BLUE', 0x3050b0), ('Green', 'DYE_GREEN', 0x3a8a3a),
        ('Purple', 'DYE_PURPLE', 0x7a3a9a), ('Black', 'DYE_BLACK', 0x2a2a2e), ('White', 'DYE_WHITE', 0xf0f0ea), ('Orange', 'DYE_ORANGE', 0xe07a30),
        ('Pink', 'DYE_PINK', 0xe890b0), ('Brown', 'DYE_BROWN', 0x7a5030)]
for cn, dye, col in DYES:
    lc = cn.lower()
    i = place(cn + ' wool rug', 'A thick %s wool rug: soft underfoot' % lc, 'CF_CARPET', 'CT_WEAVE', col, solid=False, flam=True, hard=0.3, tool='TOOL_NONE')
    R(cn + ' wool rug', i, 2, [('IT_WOOL', 2), (dye, 1)], 'hand')
    i = place(cn + ' banner', 'A %s cloth banner on a pole: mark a hall or a road' % lc, 'CF_PANEL', 'CT_CLOTH', col, solid=False, flam=True, hard=0.3, tool='TOOL_NONE')
    R(cn + ' banner', i, 1, [('#cloth', 2), (dye, 1), ('IT_STICK', 1)])
    i = place(cn + ' stained glass', 'Glass stained %s: a window that throws coloured light' % lc, 'CF_PANEL', 'CT_GLASS', col, hard=0.3, tool='TOOL_NONE')
    R(cn + ' stained glass', i, 2, [('IT_GLASS', 2), (dye, 1)])
    i = place(cn + ' glazed tiles', 'Roof or floor tiles glazed %s' % lc, 'CF_CUBE', 'CT_TILES', col, hard=1.5, tool='TOOL_HAMMER')
    R(cn + ' glazed tiles', i, 4, [('tiles', 2), (dye, 1)])
    i = place(cn + ' painted planks', 'Planks painted %s' % lc, 'CF_CUBE', 'CT_PLANKS', col, flam=True)
    R(cn + ' painted planks', i, 4, [('IT_PLANKS', 4), (dye, 1)])
    i = place(cn + ' concrete', 'Concrete with %s pigment mixed in' % lc, 'CF_CUBE', 'CT_SMOOTH', col, hard=3.0, tool='TOOL_HAMMER')
    R(cn + ' concrete', i, 4, [(5137, 4), (dye, 1)])
    i = place(cn + ' paper lantern', 'A %s paper lantern round a candle: a soft light' % lc, 'CF_SMALL', 'CT_CLOTH', col, hard=0.2, tool='TOOL_NONE', emit=12, flam=True)
    R(cn + ' paper lantern', i, 1, [('IT_PAPER', 2), (dye, 1), ('blockItem(B_CANDLE)', 1)])
    i = place(cn + ' cushion', 'A plump %s cushion: sit for a moment\'s rest' % lc, 'CF_SMALL', 'CT_CLOTH', col, hard=0.2, tool='TOOL_NONE', use='CU_SIT', flam=True)
    R(cn + ' cushion', i, 1, [('#cloth', 1), ('IT_FEATHER', 4), (dye, 1)], 'bench', 'TOOL_KNIFE', 0, 'boneneedle')
    i = place(cn + ' curtain', 'A %s curtain: hides a window or a doorway' % lc, 'CF_PANEL', 'CT_CLOTH', col, solid=False, hard=0.2, tool='TOOL_NONE', flam=True)
    R(cn + ' curtain', i, 2, [('#cloth', 2), (dye, 1)], 'bench', 'TOOL_KNIFE', 0, 'boneneedle')
    i = place(cn + ' wool block', 'A bale of %s felted wool: a soft building block' % lc, 'CF_CUBE', 'CT_WEAVE', col, hard=0.8, tool='TOOL_NONE', flam=True)
    R(cn + ' wool block', i, 1, [('IT_WOOL', 4), (dye, 1)], 'hand')
    i = place(cn + ' glazed vase', 'A fired vase glazed %s' % lc, 'CF_SMALL', 'CT_SMOOTH', col, hard=0.5, tool='TOOL_NONE')
    R(cn + ' glazed vase', i, 1, [('IT_POT', 1), (dye, 1)])
# dyed clothes
GARB = [(0, 'hat', 'A brimmed hat', 0.0, 5, 2), (1, 'tunic', 'A belted tunic', 0.02, 10, 3), (2, 'trousers', 'Sturdy trousers', 0.02, 8, 3), (3, 'shoes', 'Soft shoes', 0.0, 4, 0)]
for cn, dye, col in DYES:
    for part, nm, d, cut, warm, cl in GARB:
        inl = [('#cloth', cl), (dye, 1)] if cl else [('leather', 1), (dye, 1)]
        i = item('cWear(@ID, "", %s, IC_CLOTH, 0x%06x, %d, %.2ff, %d, %s)' % (cs('%s %s' % (cn, nm)), col, part, cut, warm, cs('%s, dyed %s' % (d, cn.lower()))))
        R('%s %s' % (cn, nm), i, 1, inl, 'bench', 'TOOL_KNIFE', 0, 'boneneedle')

# ---------------------------------------------------------------- more clothes
CLOTHES = [
 ('Straw hat', 0, 0.0, 2, 0xd8c070, 'A wide straw hat: shade in the sun', [('IT_FIBER', 6)], 'hand', None),
 ('Knitted beanie', 0, 0.0, 8, 0x8a4a4a, 'A snug knitted cap', [(5728, 2)], 'hand', 'boneneedle'),
 ('Felt hat', 0, 0.01, 7, 0x5a4a3a, 'A stiff felt hat: keeps rain off', [('felt', 2)], 'bench', 'boneneedle'),
 ('Silk scarf', 0, 0.0, 3, 0xe8d8f0, 'A light silk head scarf', [('silkcloth', 1)], 'hand', 'boneneedle'),
 ('Leather jacket', 1, 0.08, 12, 0x6a4028, 'A riding jacket of tanned leather', [('leather', 4), ('nails', 1)], 'bench', 'boneneedle'),
 ('Down jacket', 1, 0.02, 24, 0x4a6a9a, 'Quilted cloth stuffed with feathers: the warmest coat', [('#cloth', 3), ('IT_FEATHER', 12)], 'bench', 'boneneedle'),
 ('Raincoat', 1, 0.02, 6, 0xe0c030, 'A PVC coat: rain runs off it', [('pvc', 2), ('#cloth', 1)], 'bench', 'boneneedle'),
 ('Silk robe', 1, 0.0, 6, 0xc04060, 'A long silk robe', [('silkcloth', 3)], 'bench', 'boneneedle'),
 ('Acrylic jumper', 1, 0.0, 14, 0x3a7a8a, 'A warm knitted jumper of acrylic yarn', [('acrylfibre', 3)], 'bench', 'boneneedle'),
 ('Cotton shirt', 1, 0.0, 4, 0xf0f0e8, 'A cool cotton shirt for hot places', [('cottoncloth', 2)], 'bench', 'boneneedle'),
 ('Work trousers', 2, 0.04, 8, 0x3a4a7a, 'Heavy cotton trousers with riveted pockets', [('cottoncloth', 3), (5641, 1)], 'bench', 'boneneedle'),
 ('Leather chaps', 2, 0.08, 6, 0x6a4028, 'Leather over the legs: thorns and brush', [('leather', 3)], 'bench', 'boneneedle'),
 ('Wellington boots', 3, 0.02, 4, 0x2a4a2a, 'Synthetic rubber boots: wade in mud', [('synrubber', 2)], 'bench', None),
 ('Cork sandals', 3, 0.0, 1, 0xb08860, 'Cork soles and leather straps', [('cork', 1), ('leather', 1)], 'bench', None),
 ('Fur-lined boots', 3, 0.02, 10, 0x8a6a4a, 'Leather boots lined with fur', [('leather', 2), ('IT_FUR_PELT', 1)], 'bench', 'boneneedle'),
 ('Aramid gloves and boots', 3, 0.3, 4, 0xd8c050, 'Cut-proof aramid over the feet and hands', [('aramidfibre', 2), ('leather', 1)], 'bench', 'sewing'),
]
for nm, part, cut, warm, col, d, inl, where, ti in CLOTHES:
    i = item('cWear(@ID, "", %s, IC_CLOTH, 0x%06x, %d, %.2ff, %d, %s)' % (cs(nm), col, part, cut, warm, cs(d)))
    R(nm, i, 1, inl, where, 'TOOL_KNIFE', 0, ti)

# ---------------------------------------------------------------- hardware (feeds the furniture)
HW = {}
def hw(key, nm, icon, col, d, n, inl, where='bench', tool='TOOL_NONE', titem=None):
    i = item('cMat(@ID, "%s", %s, %s, 0x%06x, %s)' % (key, cs(nm), icon, col, cs(d)))
    R(nm, i, n, inl, where, tool, 0, titem); HW[key] = i; return i
hw('hinges', 'Brass hinges', 'IC_GEAR', 0xd8b850, 'Brass hinges and fittings: doors, lids and cabinets', 4, [('brass', 1)], 'anvil', 'TOOL_HAMMER')
R('Iron hinges', HW['hinges'], 3, [('IT_IRON_INGOT', 1)], 'anvil', 'TOOL_HAMMER')
hw('knobs', 'Drawer knobs', 'IC_NUTS', 0xb89050, 'Turned knobs and pulls for drawers', 6, [('IT_PLANKS', 1)], 'bench', 'TOOL_KNIFE')
R('Brass knobs', HW['knobs'], 8, [('brass', 1)], 'anvil', 'TOOL_HAMMER')
hw('dowels', 'Wooden dowels', 'IC_ROD', 0xb08850, 'Pegs and dowels: joinery without nails', 8, [('IT_STICK', 2)], 'hand', 'TOOL_KNIFE')
hw('straps', 'Leather straps', 'IC_STRIPS', 0x7a4a2a, 'Cut leather straps and buckles', 4, [('leather', 1)], 'hand', 'TOOL_KNIFE')
hw('stuffing', 'Upholstery stuffing', 'IC_BAG', 0xe8e0d0, 'Wool, feathers or horsehair for padding', 2, [('IT_WOOL', 2)], 'hand')
R('Feather stuffing', HW['stuffing'], 2, [('IT_FEATHER', 6)], 'hand')
R('Straw stuffing', HW['stuffing'], 1, [('IT_FIBER', 6)], 'hand')
hw('springs2', 'Upholstery springs', 'IC_COIL', 0x8a8e94, 'Coiled springs for seats and mattresses', 6, [('IT_IRON_INGOT', 1)], 'anvil', 'TOOL_HAMMER')
hw('veneer', 'Hardwood veneer', 'IC_PLANK', 0x7a4a2a, 'Thin sheets of fine wood: glued over plain furniture', 4, [('hardwood', 1)], 'bench', 'TOOL_AXE', 'IT_SAW')

# ---------------------------------------------------------------- jewellery
METALS = [('Copper', 'IT_COPPER_INGOT', 0xc07850), ('Bronze', 'IT_BRONZE_INGOT', 0xc08a48), ('Silver', 'IT_SILVER_INGOT', 0xd0d4d8),
          ('Gold', 'IT_GOLD_INGOT', 0xe0b840), ('Electrum', 'electrum', 0xe0d080), ('Pewter', 'pewter', 0xa0a4a8), ('Platinum', 'platinum', 0xe0e4e8)]
JEW = [('ring', 'IC_COIL', 2, None), ('bracelet', 'IC_COIL', 1, None), ('pendant', 'IC_GEM', 1, ('gems', 1)), ('earrings', 'IC_NUTS', 2, ('beads', 2))]
for mn, mi, col in METALS:
    for k, icon, n, extra in JEW:
        nm = '%s %s' % (mn, k)
        i = item('cMat(@ID, "", %s, %s, 0x%06x, %s).group("jewellery").stack(16)' % (cs(nm), icon, col, cs('A %s %s: a keepsake, a gift, or for the display case' % (mn.lower(), k))))
        inl = [(mi, 1)] + ([extra] if extra else [])
        R(nm, i, n, inl, 5688)
R('Pearl necklace', 5625, 1, [(5008, 3), ('IT_SILVER_INGOT', 1)], 5688)
R('Pearl buttons', 'buttons', 6, [(5008, 1)], 'hand', 'TOOL_KNIFE')

# ---------------------------------------------------------------- furniture and household
F = []
SNAP[0] = True
def furn(nm, d, form, pat, col, inl, where='bench', tool='TOOL_AXE', use='CU_NONE', arg=0, emit=0, solid=True, hard=1.0, btool='TOOL_AXE', titem=None, n=1, flam=True):
    i = place(nm, d, form, pat, col, hard=hard, tool=btool, emit=emit, use=use, arg=arg, solid=solid, flam=flam)
    R(nm, i, n, inl, where, tool, 0, titem); return i
WD = 0x9a7048; HWD = 0x6a3a20
furn('Bookcase', 'Shelves of books: keeps 9 stacks', 'CF_TALL', 'CT_SHELF', WD, [('IT_PLANKS', 6), ('dowels', 2), ('leatherbook', 1)], use='CU_STORAGE', arg=9)
furn('Writing desk', 'A desk with drawers for papers and maps: keeps 6 stacks', 'CF_TABLE', 'CT_PLANKS', HWD, [('hardwood', 3), ('knobs', 2), ('IT_PAPER', 2)], use='CU_STORAGE', arg=6, titem='IT_SAW')
furn('Wooden bench', 'A plain plank bench: sit for a moment', 'CF_CHAIR', 'CT_PLANKS', WD, [('IT_PLANKS', 4), ('dowels', 2)], use='CU_SIT')
furn('Armchair', 'A deep padded armchair: sit for a good rest', 'CF_CHAIR', 'CT_CLOTH', 0x8a3a3a, [('IT_PLANKS', 3), ('stuffing', 2), ('#cloth', 2), ('springs2', 1)], use='CU_SIT', tool='TOOL_KNIFE')
furn('Chest of drawers', 'A tall chest of drawers: keeps 12 stacks', 'CF_BOX', 'CT_PLANKS', HWD, [('IT_PLANKS', 6), ('knobs', 4)], use='CU_STORAGE', arg=12)
furn('Veneered cabinet', 'A cabinet faced with fine veneer: keeps 15 stacks', 'CF_TALL', 'CT_PANEL', HWD, [('IT_PLANKS', 6), ('veneer', 2), ('hinges', 2), ('varnish', 1)], use='CU_STORAGE', arg=15)
furn('Nightstand', 'A small bedside table with a drawer: keeps 4 stacks', 'CF_BOX', 'CT_PLANKS', WD, [('IT_PLANKS', 3), ('knobs', 1)], use='CU_STORAGE', arg=4)
furn('Coat rack', 'Pegs on a post for coats and hats', 'CF_POST', 'CT_PLANKS', WD, [('IT_STICK', 4), ('dowels', 4)], solid=False)
furn('Umbrella stand', 'A tall pot for umbrellas and sticks', 'CF_SMALL', 'CT_SMOOTH', 0x8a6a5a, [('IT_POT', 1), ('umbrella', 1)])
furn('Flower pot', 'A pot of flowers for a windowsill', 'CF_SMALL', 'CT_SMOOTH', 0xb06040, [('IT_POT', 1), ('#flower', 1), ('IT_DIRT', 1)], where='hand', tool='TOOL_NONE', btool='TOOL_NONE', hard=0.3)
furn('Window box', 'A planter of flowers under a window', 'CF_SLAB', 'CT_PLANKS', WD, [('IT_PLANKS', 2), ('#flower', 2), ('IT_DIRT', 2)])
furn('Bird bath', 'A carved stone basin for birds', 'CF_SMALL', 'CT_SMOOTH', 0xa8a49c, [('#dressed', 2)], tool='TOOL_HAMMER', btool='TOOL_HAMMER', hard=2.0, flam=False)
furn('Garden bench', 'A slatted bench with iron ends', 'CF_CHAIR', 'CT_PLANKS', 0x7a6a50, [('IT_PLANKS', 3), ('IT_IRON_INGOT', 1)], use='CU_SIT', tool='TOOL_HAMMER')
furn('Picnic table', 'A long table with benches fixed to it', 'CF_TABLE', 'CT_PLANKS', WD, [('IT_PLANKS', 6), ('nails', 2)])
furn('Barrel', 'A hooped barrel: keeps 9 stacks', 'CF_BOX', 'CT_PLANKS', 0x8a5a30, [('IT_PLANKS', 6), ('IT_IRON_INGOT', 1)], use='CU_STORAGE', arg=9)
furn('Grain sack', 'A sack of cloth: keeps 4 stacks', 'CF_SMALL', 'CT_CLOTH', 0xc8b48a, [('#cloth', 2), ('IT_CORDAGE', 1)], where='hand', tool='TOOL_KNIFE', use='CU_STORAGE', arg=4, btool='TOOL_NONE', hard=0.3)
furn('Kitchen cupboard', 'A tall cupboard for pots and food: keeps 12 stacks', 'CF_TALL', 'CT_PANEL', 0xc0a070, [('IT_PLANKS', 6), ('hinges', 2)], use='CU_STORAGE', arg=12)
furn('Spice rack', 'A wall rack of jars: keeps 4 stacks', 'CF_PANEL', 'CT_SHELF', WD, [('IT_PLANKS', 2), ('spices', 2), ('IT_JAR', 2)], use='CU_STORAGE', arg=4, solid=False)
furn('Wine rack', 'Racked bottles: keeps 9 stacks', 'CF_TALL', 'CT_GRID', 0x6a3a2a, [('IT_PLANKS', 4), (6224, 1), ('bottles', 4)], use='CU_STORAGE', arg=9)
furn('Weapon rack', 'A wall rack for spears and swords: keeps 6 stacks', 'CF_PANEL', 'CT_SHELF', WD, [('IT_PLANKS', 3), ('hinges', 1)], use='CU_STORAGE', arg=6, solid=False)
furn('Armour stand', 'A post with arms: shows off a suit of armour', 'CF_POST', 'CT_PLANKS', WD, [('IT_PLANKS', 2), ('IT_STICK', 4), ('straps', 1)], solid=False)
furn('Jewellery display case', 'A glass-topped case of rings and pendants', 'CF_BOX', 'CT_GLASS', 0xd0c080, [('#jewellery', 3), ('IT_GLASS', 2), ('hardwood', 2)], use='CU_TEXT')
furn('Treasure chest', 'An iron-bound chest of coins under a padlock: keeps 9 stacks', 'CF_BOX', 'CT_CRATE', 0x8a5a20, [('#coin', 4), ('IT_PLANKS', 4), ('padlock', 1)], use='CU_STORAGE', arg=9)
furn('Dressing table', 'A table with a mirror, perfume and a stool', 'CF_TABLE', 'CT_PANEL', 0xd8c8b0, [('mirror', 1), ('perfume', 1), ('IT_PLANKS', 4), ('knobs', 2)])
furn('Mantel clock', 'A brass clock for the mantelpiece: right-click for the time', 'CF_SMALL', 'CT_METAL', 0xc0a040, [('brass', 2), ('springs', 1), ('hardwood', 1)], use='CU_TIME', btool='TOOL_NONE', hard=0.5)
furn('Hourglass', 'Sand through a glass waist: right-click for the time', 'CF_SMALL', 'CT_GLASS', 0xe0d0a0, [('IT_GLASS', 2), ('IT_SAND', 1), ('IT_PLANKS', 1)], use='CU_TIME', btool='TOOL_NONE', hard=0.3)
furn('Oil lamp', 'A brass oil lamp with a glass chimney: a steady light', 'CF_SMALL', 'CT_LAMP', 0xe0b040, [(5660, 1), ('brass', 1), ('IT_GLASS', 1)], emit=13, btool='TOOL_NONE', hard=0.3)
furn('Silver candelabra', 'Three candles in silver arms', 'CF_SMALL', 'CT_LAMP', 0xd0d4d8, [('IT_SILVER_INGOT', 1), ('blockItem(B_CANDLE)', 3)], emit=13, btool='TOOL_NONE', hard=0.3)
furn('Globe lamp', 'An electric bulb in a frosted globe', 'CF_SMALL', 'CT_LAMP', 0xf0f0e0, [('bulb', 1), ('formic', 1), ('brass', 1)], emit=14, btool='TOOL_NONE', hard=0.3)
furn('Hay bale', 'A tied bale of dry grass: animals and bedding', 'CF_CUBE', 'CT_WEAVE', 0xd8c060, [('IT_FIBER', 9)], where='hand', tool='TOOL_NONE', btool='TOOL_NONE', hard=0.5)
furn('Firewood stack', 'Split logs stacked to dry', 'CF_CUBE', 'CT_LOGS', 0x8a6040, [('#log', 4)], where='hand', tool='TOOL_AXE')
furn('Inlaid box', 'A small box inlaid with pearl: keeps 2 stacks', 'CF_SMALL', 'CT_PANEL', 0xe8e0e0, [(5008, 2), ('hardwood', 1)], use='CU_STORAGE', arg=2, btool='TOOL_NONE', hard=0.3)
furn('Perfume bottle', 'A cut-glass bottle of scent', 'CF_SMALL', 'CT_GLASS', 0xe0a0c0, [('perfume', 1), ('bottles', 1)], where='hand', tool='TOOL_NONE', btool='TOOL_NONE', hard=0.2, flam=False)
furn('Laundry tub', 'A galvanised wash tub', 'CF_SMALL', 'CT_METAL', 0xc0c8c8, [(7718, 2)], tool='TOOL_HAMMER', btool='TOOL_NONE', flam=False)
furn('Cork floor', 'Cork tiles: warm and quiet underfoot', 'CF_SLAB', 'CT_SPECKLE', 0xb08860, [('cork', 2)], n=4)
furn('Bamboo screen', 'A folding bamboo screen', 'CF_PANEL', 'CT_GRID', 0xc8c070, [('bamboo', 4), ('IT_CORDAGE', 1)], where='hand', tool='TOOL_KNIFE', solid=False)
furn('Bamboo floor', 'Split bamboo boards', 'CF_CUBE', 'CT_PLANKS', 0xc8b870, [('bamboo', 4)], n=2)
furn('Ebony chess table', 'A table inlaid with a board, and ivory and ebony pieces', 'CF_TABLE', 'CT_GRID', 0x2a2a2a, [('hardwood', 3), ('ivorycarve', 2)])
furn('Gift basket', 'A wicker basket of gifts and treats', 'CF_SMALL', 'CT_WEAVE', 0xc0a060, [('IT_BASKET', 1), ('#jewellery', 1), ('chocolate', 1)], where='hand', tool='TOOL_NONE', btool='TOOL_NONE', hard=0.3)
furn('Compost heap', 'Biochar and sludge rotting down to rich soil', 'CF_CUBE', 'CT_SPECKLE', 0x4a3a2a, [('biochar', 1), (6509, 1), ('IT_DIRT', 2)], where='hand', tool='TOOL_DIGGER', btool='TOOL_DIGGER', hard=0.6)
furn('PVC rain barrel', 'A plastic water butt', 'CF_SMALL', 'CT_SMOOTH', 0x3a6a3a, [('pvc', 2), ('silicone', 1)], btool='TOOL_NONE', flam=False)

# ---------------------------------------------------------------- tools
TOOLS = [
 ('Bone knife', 'TOOL_KNIFE', 1, 160, 0xe8e0d0, 'A knife ground from a long bone', [('IT_LARGE_BONE', 1), ('IT_SINEW', 1)], 'hand', 'TOOL_NONE'),
 ('Obsidian axe', 'TOOL_AXE', 1, 140, 0x2a2030, 'A volcanic-glass blade hafted to a stick: sharp, brittle', [(5694, 2), ('IT_STICK', 1), ('IT_CORDAGE', 1)], 'hand', 'TOOL_NONE'),
 ('Antler pick', 'TOOL_HAMMER', 1, 180, 0xd8c8a8, 'A red deer antler: digs soft rock', [('IT_ANTLER', 1), ('IT_STICK', 1)], 'hand', 'TOOL_KNIFE'),
 ('Shell scoop', 'TOOL_DIGGER', 1, 120, 0xe8d8c8, 'A big shell on a stick: digs sand and earth', [(206, 2), ('IT_STICK', 1), ('IT_CORDAGE', 1)], 'hand', 'TOOL_NONE'),
 ('Silver knife', 'TOOL_KNIFE', 2, 300, 0xd0d4d8, 'A silver blade: soft, but never rusts', [('IT_SILVER_INGOT', 1), ('IT_STICK', 1)], 'anvil', 'TOOL_HAMMER'),
 ('Brass hammer', 'TOOL_HAMMER', 3, 500, 0xd8b850, 'A brass-headed hammer that throws no sparks', [('brass', 2), ('hardwood', 1)], 'anvil', 'TOOL_HAMMER'),
 ('Hardwood mallet', 'TOOL_HAMMER', 1, 250, 0x6a3a20, 'A dense wooden mallet', [('hardwood', 2)], 'bench', 'TOOL_AXE'),
 ('Bamboo shovel', 'TOOL_DIGGER', 1, 200, 0xc8c070, 'A split-bamboo spade', [('bamboo', 3), ('IT_CORDAGE', 1)], 'hand', 'TOOL_KNIFE'),
 ('Flint sickle-knife', 'TOOL_KNIFE', 1, 150, 0x6a6a70, 'Flint flakes set in a curved haft', [('IT_FLINT', 2), ('hardwood', 1)], 'hand', 'TOOL_NONE'),
 ('Titanium-pick hammer', 'TOOL_HAMMER', 6, 3000, 0x9098a0, 'A light titanium rock hammer with a carbide tip', [('titm', 2), ('tungm', 1), ('hardwood', 1)], 'anvil', 'TOOL_HAMMER'),
]
for nm, tk, tier, life, col, d, inl, where, tool in TOOLS:
    icon = 'IC_BLADE' if tk == 'TOOL_KNIFE' else 'IC_TOOL'
    i = item('cTool(@ID, "", %s, %s, 0x%06x, %s, %d, %d, %s)' % (cs(nm), icon, col, tk, tier, life, cs(d)))
    R(nm, i, 1, inl, where, tool)

# ---------------------------------------------------------------- foods and drinks
def food(nm, d, f, icon='IC_FOOD', col=0xc08040, drink=False, left=None, stack=None):
    kind = 'cDrink' if drink else 'cFood'
    e = '%s(@ID, "", %s, %s, 0x%06x, food(%s), %s)' % (kind, cs(nm), icon, col, ', '.join(str(x) for x in f), cs(d))
    if left: e += '.left(%s)' % left
    if stack: e += '.stack(%d)' % stack
    return item(e)
POT = 'IT_POT'
POTATO, CARROT, BEANS, SQUASH, MAIZE, RICE = 'B(B_WILD_POTATO)', 'B(B_WILD_CARROT)', 'B(B_WILD_BEANS)', 'B(B_WILD_SQUASH)', 'B(B_WILD_MAIZE)', 'B(B_WILD_RICE)'
TOMATO, LETTUCE = 6301, 6300
SOUPS = [('Potato soup', POTATO, (22, 12, 8, 0, 6, 1), 0xd8c890), ('Carrot soup', CARROT, (18, 12, 2, 0, 10, 1), 0xe08030),
         ('Bean soup', BEANS, (22, 12, 6, 6, 4, 1), 0xa07040), ('Squash soup', SQUASH, (20, 12, 4, 0, 10, 1), 0xe0a030),
         ('Tomato soup', TOMATO, (16, 14, 0, 0, 12, 1), 0xc03020), ('Corn chowder', MAIZE, (22, 12, 8, 1, 4, 1), 0xe8d070),
         ('Fish chowder', 'IT_RAW_FISH', (24, 12, 0, 10, 2, 2), 0xe8e0c8), ('Chicken soup', 'IT_WHITE_MEAT', (24, 12, 0, 10, 2, 2), 0xe0c880),
         ('Oyster stew', 6432, (22, 12, 0, 9, 1, 2), 0xd8d0b8), ('Seaweed soup', 5009, (12, 14, 0, 2, 8, 3), 0x3a6a3a),
         ('Herb broth', 5002, (10, 16, 0, 0, 6, 1), 0x8aa060), ('Lotus root soup', 'lotusroot', (18, 12, 6, 1, 6, 1), 0xe0d0c0),
         ('Rice congee', RICE, (22, 14, 10, 0, 0, 1), 0xf0ece0), ('Lentil and bean stew', BEANS, (26, 10, 6, 8, 6, 1), 0x8a5a30)]
for nm, main, f, col in SOUPS:
    i = food('Pot of ' + nm[0].lower() + nm[1:], nm + ', hot from the cauldron', f, 'IC_POT', col, left=POT, stack=4)
    P(6205, [(main, 2), ('IT_POT_WATER', 1)], i, 1, 30, 0, nm)
BAKED = [('Apple pie', 'IT_APPLE', 3, (28, 0, 8, 0, 10), 0xc08040), ('Cherry pie', 'IT_CHERRIES', 4, (28, 0, 8, 0, 10), 0xa02030),
         ('Fish pie', 'IT_RAW_FISH', 2, (32, 0, 8, 12, 2, 1), 0xd8c090), ('Pasty', POTATO, 2, (30, 0, 12, 4, 4, 1), 0xc09050),
         ('Mushroom pie', '#mushroom', 3, (26, 0, 8, 3, 6, 1), 0xa08060), ('Squash pie', SQUASH, 2, (26, 0, 8, 0, 10), 0xe0a030),
         ('Banana bread', 'IT_BANANA', 2, (26, 0, 10, 1, 8), 0xa07040), ('Date loaf', 'IT_DATES', 3, (28, 0, 10, 0, 8), 0x8a5030),
         ('Nut bread', 'IT_NUTS', 3, (28, 0, 10, 4, 2), 0xa07850), ('Cheese bread', 'cheese', 1, (28, 0, 10, 6, 0, 1), 0xd8b060),
         ('Cornbread', MAIZE, 2, (26, 0, 14, 0, 2), 0xe0c060), ('Carrot cake', CARROT, 3, (26, 0, 8, 1, 8), 0xd08040),
         ('Chocolate cake', 'chocolate', 1, (30, 0, 8, 2, 0), 0x5a3020), ('Sweet rolls', 'syrup', 1, (24, 0, 10, 0, 0), 0xe0b070),
         ('Egg tart', 'eggs', 2, (24, 0, 6, 6, 0), 0xf0d060), ('Olive bread', 'IT_OLIVES', 3, (26, 0, 10, 1, 4, 1), 0x8a8a40),
         ('Berry muffins', 'IT_BERRIES', 4, (22, 0, 8, 0, 8), 0x8a3a6a), ('Pancakes', 'milk', 1, (24, 0, 10, 3, 0), 0xe0c080)]
for nm, main, n, f, col in BAKED:
    i = food(nm, nm + ', baked in a clay oven', f, 'IC_FOOD', col)
    P(6200, [('IT_FLOUR', 1), (main, n)], i, 2, 30, 1, nm)
FIRE = [('Roast potato', POTATO, (14, 0, 8, 0, 4), 0xc09050), ('Grilled corn', MAIZE, (12, 0, 8, 0, 4), 0xe8c040),
        ('Baked apple', 'IT_APPLE', (10, 2, 0, 0, 8), 0xa04020), ('Toast', 'IT_BREAD', (16, 0, 10, 0, 0), 0xc08a40),
        ('Grilled tomato', TOMATO, (6, 4, 0, 0, 8), 0xc04020), ('Popcorn', MAIZE, (8, 0, 6, 0, 0, 1), 0xf0e8c0),
        ('Fried egg', 'eggs', (10, 0, 0, 8, 0), 0xf0e0a0), ('Roast banana', 'IT_BANANA', (12, 0, 4, 0, 6), 0xc0a040),
        ('Grilled lotus root', 'lotusroot', (14, 0, 6, 1, 4), 0xd8c0a0), ('Roast chestnuts', 'IT_NUTS', (12, 0, 4, 4, 2), 0x8a5030),
        ('Caramel', 'syrup', (8, 0, 4, 0, 0), 0xc08030), ('Grilled squash', SQUASH, (12, 0, 4, 0, 8), 0xe09030)]
for nm, main, f, col in FIRE:
    i = food(nm, nm + ' off the campfire', f, 'IC_FOOD', col)
    P('fire', [(main, 1)], i, 1, 15, 0, nm)
HAND = [('Garden salad', [(LETTUCE, 1), (TOMATO, 1), ('plantoil', 1)], (12, 6, 0, 0, 16), 0x6aa040),
        ('Fruit salad', [('IT_APPLE', 1), ('IT_CHERRIES', 2), ('IT_BANANA', 1)], (16, 8, 0, 0, 18), 0xd06060),
        ('Meat sandwich', [('IT_BREAD', 1), ('IT_COOKED_MEAT', 1), (LETTUCE, 1)], (34, 0, 10, 12, 4, 1), 0xc09060),
        ('Fish sandwich', [('IT_BREAD', 1), ('IT_COOKED_FISH', 1), (LETTUCE, 1)], (32, 0, 10, 12, 4, 1), 0xd0b080),
        ('Cheese sandwich', [('IT_BREAD', 1), ('cheese', 1), (TOMATO, 1)], (30, 0, 10, 8, 4, 1), 0xe0c060),
        ('Egg sandwich', [('IT_BREAD', 1), (6258, 1), (LETTUCE, 1)], (28, 0, 10, 8, 4, 1), 0xf0e0a0),
        ('Trail mix', [('IT_NUTS', 2), ('driedfruit', 1), ('IT_BERRIES', 2)], (22, 0, 4, 6, 8), 0x8a5a30),
        ("Ploughman's lunch", [('IT_BREAD', 1), ('cheese', 1), (6215, 1), ('IT_APPLE', 1)], (40, 0, 10, 8, 8, 2), 0xc0a060),
        ('Sushi', [('IT_RAW_FISH', 1), (5009, 1), ('IT_PARCHED_GRAIN', 1), ('vinegar', 1)], (24, 0, 8, 10, 2, 2), 0xf0f0e8),
        ('Rice balls', [('IT_PARCHED_GRAIN', 2), (5009, 1), ('#salt', 1)], (20, 0, 12, 0, 2, 2), 0xf0f0f0),
        ('Bruschetta', [('IT_BREAD', 1), (TOMATO, 2), ('plantoil', 1)], (20, 2, 8, 0, 8), 0xc04030),
        ('Urchin on toast', [('IT_BREAD', 1), ('urchinroe', 1)], (22, 0, 8, 8, 0, 2), 0xe09030),
        ('Candied fruit', [('driedfruit', 2), ('syrup', 1)], (18, 0, 2, 0, 8), 0xd06040),
        ('Toffee apple', [('IT_APPLE', 1), ('syrup', 1), ('IT_STICK', 1)], (14, 0, 2, 0, 6), 0xa03020),
        ('Fruit porridge', [('soups', 1), ('IT_BERRIES', 3)], (30, 6, 12, 0, 8), 0xb08070),
        ('Cheese platter', [('cheese', 2), ('IT_OLIVES', 2), ('IT_BREAD', 1)], (34, 0, 8, 10, 4, 2), 0xe0c060),
        ('Prickly pear salad', [('pricklypear', 2), (LETTUCE, 1)], (12, 10, 0, 0, 14), 0xc04060)]
for nm, inl, f, col in HAND:
    left = 'IT_POT' if any(a == 'soups' for a, n in inl) else None
    i = food(nm, nm + ': no fire needed', f, 'IC_FOOD', col, left=left)
    R(nm, i, 1, inl, 'hand', 'TOOL_KNIFE')
CROCK = [('Fermented greens', [(LETTUCE, 3), ('#salt', 1)], (8, 0, 0, 0, 12, 2), 0x6a8a3a),
         ('Pickled fish', [('IT_RAW_FISH', 2), ('vinegar', 1)], (16, 0, 0, 10, 0, 3), 0xd0c8a0),
         ('Pickled eggs', [('eggs', 3), ('vinegar', 1)], (14, 0, 0, 8, 0, 2), 0xe0d8a0),
         ('Cured olives', [('IT_OLIVES', 6), ('#salt', 1)], (10, 0, 0, 1, 6, 3), 0x5a5a2a),
         ('Apple vinegar', [('applejuice', 1)], (0, 6, 0, 0, 2), 0xc0a060)]
for nm, inl, f, col in CROCK:
    i = food(nm, nm + ', sealed in a crock until it keeps', f, 'IC_JAR', col)
    P(6226, inl, i, 2, 240, 0, nm)
TEAS = [('Lavender tea', 'B(B_LAVENDER)', 0x9a80c0), ('Rosemary tea', 'B(B_ROSEMARY)', 0x6a8a5a), ('Hibiscus tea', 'B(B_HIBISCUS)', 0xc02040),
        ('Chamomile tea', 'B(B_DAISY)', 0xe0d070), ('Yarrow tea', 'B(B_YARROW)', 0xb0b080), ('Mint tea', 'herbs', 0x5a9a5a),
        ('Aloe drink', 'B(B_ALOE)', 0xb0d0a0), ('Sagebrush tea', 'B(B_SAGEBRUSH)', 0x8a9a8a), ('Gentian bitters', 'B(B_GENTIAN)', 0x8a6a30)]
for nm, main, col in TEAS:
    i = food('Pot of ' + nm[0].lower() + nm[1:], nm + ': steeped in hot water', (2, 30, 0, 0, 2), 'IC_POT', col, drink=True, left=POT, stack=4)
    P(6205, [(main, 2), ('IT_POT_WATER', 1)], i, 1, 20, 0, nm)
DRINKS = [('Hot chocolate', 6205, [('chocolate', 1), ('milk', 1)], (8, 24, 0, 2, 0), 0x6a3a20),
          ('Mulled wine', 6205, [(6224, 1), ('spices', 1)], (4, 20, 0, 0, 2), 0x8a2030),
          ('Custard', 6205, [('eggs', 2), ('milk', 1)], (16, 8, 0, 6, 0), 0xf0e090),
          ('Rice pudding', 6205, [(RICE, 2), ('milk', 1)], (24, 6, 10, 3, 0), 0xf0e8d8),
          ('Banana smoothie', 6251, [('IT_BANANA', 2), ('milk', 1)], (12, 20, 0, 3, 8), 0xe8e0a0),
          ('Berry shake', 6251, [('IT_BERRIES', 6), ('milk', 1)], (10, 20, 0, 3, 8), 0xc06090),
          ('Tomato juice', 6251, [(TOMATO, 4), ('IT_POT', 1)], (4, 28, 0, 0, 8, 1), 0xc03020),
          ('Carrot juice', 6251, [(CARROT, 4), ('IT_POT', 1)], (4, 28, 0, 0, 8), 0xe08030)]
for nm, st, inl, f, col in DRINKS:
    i = food('Pot of ' + nm[0].lower() + nm[1:], nm, f, 'IC_POT', col, drink=True, left=POT, stack=4)
    P(st, inl, i, 1, 25, 0, nm)
SWEETS = [('Fudge', [('syrup', 2), (6217, 1)], (14, 0, 2, 1, 0), 0x8a5030),
          ('Marzipan', [('IT_NUTS', 3), ('syrup', 1)], (16, 0, 2, 4, 0), 0xf0e0c0),
          ('Honey nougat', [('IT_HONEYCOMB', 1), ('IT_NUTS', 2), ('eggs', 1)], (16, 0, 2, 4, 0), 0xf0e8d0),
          ('Chocolate truffles', [('chocolate', 1), (6217, 1)], (12, 0, 0, 1, 0), 0x4a2a1a),
          ('Coconut ice', [('IT_COCONUT', 1), ('syrup', 1)], (14, 0, 2, 1, 2), 0xf8e8f0),
          ('Dried fruit cake', [('driedfruit', 3), ('IT_FLOUR', 1), ('eggs', 1)], (30, 0, 8, 2, 8), 0x7a4a2a)]
for nm, inl, f, col in SWEETS:
    i = food(nm, nm + ': a treat', f, 'IC_FOOD', col)
    R(nm, i, 2, inl, 'hand', 'TOOL_KNIFE')

out = []
out.append('// GENERATED by tools/b7gen/gen.py: do not edit by hand. Tech tree chunk B7 (content.h): the big item batch (v104):')
out.append('// colour sets in ten dyes, dyed and new clothes, hardware, jewellery, furniture, tools, foods and drinks.')
out.append('#include "content.h"\n#include "build.h"\n')
out.append('#define B(x) blockItem(x)')
out.append('constexpr int DYE_RED = 5860, DYE_YELLOW = 5861, DYE_BLUE = 5862, DYE_GREEN = 5863, DYE_PURPLE = 5864, DYE_BLACK = 5865, DYE_WHITE = 5866, DYE_ORANGE = 5867, DYE_PINK = 5868, DYE_BROWN = 5869;\n')
out.append('static const CItem ITEMS[] = {'); out += items; out.append('};\n')
out.append('static const CBlock BLOCKS_[] = {'); out += blocks; out.append('};\n')
out.append('static const CRecipe RECIPES_[] = {'); out += recipes; out.append('};\n')
out.append('static const CProc PROCS_[] = {'); out += procs; out.append('};\n')
out.append('CONTENT_CHUNK(b7, CONTENT_ARR(ITEMS), CONTENT_ARR(BLOCKS_), CONTENT_ARR(RECIPES_), CONTENT_NONE, CONTENT_ARR(PROCS_));')
open(os.path.join(ROOT, 'src', 'content_b7.cpp'), 'w').write('\n'.join(out) + '\n')
print('items', len(items), 'blocks', len(blocks), 'recipes', len(recipes), 'procs', len(procs))

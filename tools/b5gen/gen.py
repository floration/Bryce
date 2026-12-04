# Builder 5's generator: python3 tools/b5gen/gen.py <repo dir> <tree.json>  -> src/content_b5.cpp, src/content_b5.h
# (spec.py: every item, its look, kind and recipes; procs.py: the process recipes, extra recipes and drops)
import json, os, re, sys
HERE = os.path.dirname(os.path.abspath(__file__))
exec(open(os.path.join(HERE, 'spec.py')).read())
exec(open(os.path.join(HERE, 'procs.py')).read())
OUT = sys.argv[1]
T0 = {}
tree = {i['id']: i for i in json.load(open(sys.argv[2]))['items']}

TEX = {
    'IRON_M': 'CT(CT_METAL, 0x6a6a70)', 'DARK_M': 'CT(CT_METAL, 0x4a4a52)', 'COPPER_M': 'CT(CT_METAL, 0xc07850)',
    'LAMP_W': 'CT(CT_LAMP, 0xfff0b0)', 'LAMP_C': 'CT(CT_LAMP, 0x80e0f0)', 'LAMP_Y': 'CT(CT_LAMP, 0xf0d080)',
    'GLASS': 'CT(CT_GLASS, 0xb8dce0)', 'CONC': 'CT(CT_SMOOTH, 0xa0a0a0)', 'ASPH': 'CT(CT_SPECKLE, 0x38363a)',
    'GLASSBLK': 'CT(CT_PANEL, 0xc8e4ec)', 'WHITE': 'CT(CT_SMOOTH, 0xe0e8ec)',
    'MACH': 'CT(CT_MACHINE, 0x6a6e74)', 'MACH_B': 'CT(CT_MACHINE, 0x4a5a6a)', 'MACH_R': 'CT(CT_MACHINE, 0x8a5a3a)',
    'CABLE': 'CT(CT_GRID, 0xc07850)', 'SOLAR': 'CT(CT_PANEL, 0x2a3a5a)', 'SCREEN': 'CT(CT_PANEL, 0x3a4a3a)',
    'LAMPOFF': 'CT(CT_GLASS, 0x8a9098)', 'LAMP_O': 'CT(CT_LAMP, 0xff9040)', 'BELT': 'CT(CT_TILES, 0x404448)',
    'ALU': 'CT(CT_METAL, 0xd0d4d8)', 'CRYS': 'CT(CT_LAMP, 0x80ffb0)', 'CONTAINER': 'CT(CT_CRATE, 0x6a7a5a)',
}
def tex(t): return TEX.get(t, t)
def cstr(s): return '"' + s.replace('\\', '\\\\').replace('"', '\\"') + '"'
def ref(r):
    if r in T0: return str(T0[r])
    if re.match(r'^(IT_|blockItem|B_|\d)', r): return r
    return cstr(r)
def fnum(x): return repr(float(x)) + 'f'

PLACE = {'blk', 'store', 'lamp', 'heat', 'gen', 'bat', 'wire', 'pole', 'switch', 'meter', 'dev', 'mst', 'mkst', 'pst', 'st', 'fgen',
         'pgen', 'ride', 'conveyor', 'telepad', 'ship', 'outpost', 'borer', 'pump'}
TWO = {'lamp', 'heat', 'switch'}
VEH = {'car','motorbike','bus','biplane','snowmobile','hovercraft','helicopter','jetplane','ev','spaceplane','orbital','rover','spaceelev','orbyard','combine'}
DEFER = {'sprinkler','dripirr','habitatbot','airline','fans','copybuild','sim','vent'}
HELD = {'scope':'meter','hearingaid':'thermo','atomclock':'clock','fax':'comm','autofarm':'season','lasercomm':'comm','wireless':'comm','beacon2':'stars','canary':'music','internet':'grid'}
for e in E:
    t = e['tree']
    if t in VEH:
        e['kind'] = 'mat'; e['look'] = ('IC_WHEEL', 0x5a6a7a); e['stack'] = 1
        e['desc'] = re.sub(r' \(.*\)$', '', e['desc']) + ' (vehicles are not built yet: you can make one and keep it, not drive it)'
    elif t in DEFER:
        e['kind'] = 'mat'; e['look'] = ('IC_DEVICE', 0x6a6a70)
        e['desc'] = re.sub(r' \(\d+ power\)$', '', e['desc'])
    elif t in HELD:
        e['kind'] = 'mat'; e['look'] = ('IC_DEVICE', 0x4a4a52); e['stack'] = 1; e['fx'] = HELD[t]
        e['desc'] = re.sub(r' \(\d+ power\)$', '', e['desc']).replace('Right-click while powered', 'Right-click with it in hand').replace('Right-click:', 'Right-click with it in hand:').replace('right-click to', 'right-click with it in hand to')
    if t == 'film':
        e['kind'] = 'dev'; e['fx'] = 'text'
iid, bid = 7400, 3800
for e in E:
    e['id'] = iid; iid += 1
    e['name'] = e.get('name') or (tree[e['tree']]['name'] if e['tree'] in tree else e['tree'])
    if e['kind'] in PLACE:
        e['block'] = bid; bid += 1
        if e['kind'] in TWO: e['alt'] = bid; bid += 1
assert iid <= 7990 and bid <= 4000, (iid, bid)
byTree = {e['tree']: e for e in E}
T0.update({e['tree']: e['id'] for e in E if e.get('tree0')})

def needs_power(e):
    return e['kind'] in ('mst', 'pst', 'lamp', 'heat', 'dev', 'store', 'conveyor', 'ride', 'telepad', 'borer', 'pump') and \
        not e.get('nopower') and not e.get('selfpow') and not e.get('self') and (e.get('draw') or 0) > 0

items, blocks, recipes, stations, procs = [], [], [], [], []
for e in E:
    t = '' if e.get('tree0') else e['tree']
    k, look, nm, d, i = e['kind'], e['look'], e['name'], e['desc'], e['id']
    ex = ''
    if e.get('stack'): ex += '.stack(%d)' % e['stack']
    if e.get('tags'): ex += '.group(%s)' % cstr(e['tags'])
    if k == 'mat': s = 'cMat(%d, %s, %s, %s, 0x%06x, %s)' % (i, cstr(t), cstr(nm), look[0], look[1], cstr(d))
    elif k == 'fuel': s = 'cFuel(%d, %s, %s, %s, 0x%06x, %d, %d, %s)' % (i, cstr(t), cstr(nm), look[0], look[1], e['fuel'][0], e['fuel'][1], cstr(d))
    elif k == 'food': s = 'cFood(%d, %s, %s, %s, 0x%06x, food(%s), %s)' % (i, cstr(t), cstr(nm), look[0], look[1], ', '.join(str(x) for x in e['food']), cstr(d))
    elif k == 'tool': s = 'cTool(%d, %s, %s, %s, 0x%06x, %s, %d, %d, %s)' % (i, cstr(t), cstr(nm), look[0], look[1], e['tk'], e['tier'], e['life'], cstr(d))
    elif k == 'wear': s = 'cWear(%d, %s, %s, %s, 0x%06x, %d, %s, %s, %s)' % (i, cstr(t), cstr(nm), look[0], look[1], e['part'], fnum(e['cut']), fnum(e['warmth']), cstr(d))
    else: s = 'cPlace(%d, %s, %s, %d, %s)' % (i, cstr(t), cstr(nm), e['block'], cstr(d))
    items.append('    ' + s + ex + ',')
    # blocks
    if k in PLACE:
        top, side = tex(look[0]), tex(look[1])
        form = e.get('form') or {'gen': 'CF_STATION', 'fgen': 'CF_STATION', 'pgen': 'CF_STATION', 'bat': 'CF_BOX', 'wire': 'CF_CARPET', 'pole': 'CF_POST',
                                 'switch': 'CF_BOX', 'meter': 'CF_BOX', 'lamp': 'CF_SMALL', 'heat': 'CF_BOX', 'dev': 'CF_STATION', 'mst': 'CF_STATION',
                                 'mkst': 'CF_STATION', 'pst': 'CF_STATION', 'st': 'CF_STATION', 'store': 'CF_TALL', 'ride': 'CF_STATION',
                                 'conveyor': 'CF_CUBE', 'telepad': 'CF_SLAB', 'ship': 'CF_TALL', 'outpost': 'CF_STATION', 'borer': 'CF_STATION',
                                 'pump': 'CF_STATION', 'blk': 'CF_CUBE'}[k]
        use = e.get('use') or {'store': 'CU_STORAGE', 'borer': 'CU_STORAGE', 'mst': 'CU_STATION', 'mkst': 'CU_STATION', 'pst': 'CU_STATION', 'st': 'CU_STATION',
                               'fgen': 'CU_STATION', 'pgen': 'CU_STATION', 'outpost': 'CU_STATION', 'wire': 'CU_NONE', 'pole': 'CU_NONE', 'lamp': 'CU_NONE',
                               'heat': 'CU_NONE', 'blk': 'CU_NONE'}.get(k, 'CU_TEXT')
        arg = e.get('slots', 0)
        hard = e.get('hard', 2.0 if k not in ('wire', 'lamp') else 0.5)
        tool = e.get('tool', 'TOOL_HAMMER' if k not in ('wire', 'lamp', 'blk') else 'TOOL_NONE')
        solid = 'false' if form in ('CF_CARPET', 'CF_CROSS') else 'true'
        emit = e.get('emit', 0)
        warm = e.get('warmth', 0) if k == 'blk' else 0
        if k in ('lamp', 'heat'):
            blocks.append('    {%d, %d, %s, %s, %s, %s, %s, %s, 0, %s, 0, %s},' % (e['block'], i, cstr(nm), form, tex('LAMPOFF'), side, fnum(hard), tool, use, solid))
            blocks.append('    {%d, %d, %s, %s, %s, %s, %s, %s, %d, %s, 0, %s, false, %d},' % (e['alt'], i, cstr(nm + ' (lit)'), form, top, side, fnum(hard), tool, emit, use, solid, e.get('warmth', 0) if k == 'heat' else 0))
        elif k == 'switch':
            blocks.append('    {%d, %d, %s, %s, %s, %s, %s, %s, 0, CU_TEXT},' % (e['block'], i, cstr(nm + ' (off)'), form, tex('DARK_M'), side, fnum(hard), tool))
            blocks.append('    {%d, %d, %s, %s, %s, %s, %s, %s, 0, CU_TEXT},' % (e['alt'], i, cstr(nm), form, top, side, fnum(hard), tool))
        else:
            blocks.append('    {%d, %d, %s, %s, %s, %s, %s, %s, %d, %s, %d, %s, false, %d},' % (e['block'], i, cstr(nm), form, top, side, fnum(hard), tool, emit, use, arg, solid, warm))
    # stations
    help_ = d
    if k in ('mst', 'mkst', 'outpost'):
        stations.append('    {%d, ST_MAKE, %s, %s},' % (i, cstr(nm), cstr(help_)))
    elif k in ('pst', 'st', 'fgen', 'pgen'):
        inputs = e.get('inputs', 2 if k == 'st' and e.get('inputs') == 2 else 1)
        fuel = 'true' if (k == 'fgen' or e.get('fuel')) else 'false'
        heater = 'true' if k == 'fgen' else 'false'
        need = e.get('need', 'NEED_NONE')
        nt = e.get('needText', '')
        if needs_power(e): nt = (nt + ' and electric power') if nt else 'Needs electric power: wire it to a generator'
        also = ', %s' % cstr(e['also']) if e.get('also') else ''
        stations.append('    {%d, ST_PROCESS, %s, %s, %d, %s, %d, %s, 0, %s, %s%s},' % (i, cstr(nm), cstr(help_), inputs, fuel, e.get('heatBonus', 0), need, cstr(nt), heater, also))
    # recipes
    for rs in e['recs']:
        rname = nm
        if '|' in rs: rs, rname = rs.split('|', 1); rname = rname.strip()
        ins, at, tool, ti, n = [], 'AT_BENCH', 'TOOL_NONE', None, 1
        for tok in rs.split():
            if tok.startswith('@'):
                a = tok[1:]; at = {'bench': 'AT_BENCH', 'anvil': 'AT_ANVIL', 'hand': 'AT_HAND'}.get(a, cstr(a))
            elif tok.startswith('t:'): tool = 'TOOL_' + tok[2:].upper()
            elif tok.startswith('k:'): ti = ref(tok[2:])
            elif re.match(r'^x\d+$', tok): n = int(tok[1:])
            else:
                r_, q = tok.rsplit(':', 1)
                if int(q) > 0: ins.append('{%s, %s}' % (ref(r_), q))
        assert len(ins) <= 6, (e['tree'], rs)
        recipes.append('    {%s, %d, %d, {%s}, %s, %s, 0%s},' % (cstr(rname), i, n, ', '.join(ins), at, tool, (', ' + ti) if ti else ''))
for (nm, out, n, ins, at, tool, ti) in EXTRA_RECIPES:
    o = byTree[out]['id'] if out in byTree else ref(out)
    a = {'bench': 'AT_BENCH', 'anvil': 'AT_ANVIL', 'hand': 'AT_HAND'}.get(at, None)
    if a is None: a = str(byTree[at]['id']) if at in byTree else cstr(at)
    recipes.append('    {%s, %s, %d, {%s}, %s, %s, 0},' % (cstr(nm), o if isinstance(o, str) else str(o), n, ', '.join('{%s, %d}' % (str(byTree[r]['id']) if r in byTree else ref(r), q) for r, q in ins), a, 'TOOL_' + tool[2:].upper() if tool else 'TOOL_NONE'))

def R(r):
    return str(byTree[r]['id']) if r in byTree else ref(r)
for (st, ins, out, secs, heat, out2, nm) in PROCS:
    sat = 'AT_CAMPFIRE' if st == 'AT_CAMPFIRE' else R(st)
    if st == 'plating':
        for m in ('ag', 'nickelm', 'au'):
            for k_ in range(12):
                procs.append('    {%s, {{IT_COPPER_KNIFE + %d, 1}, {%s, 1}}, IT_COPPER_KNIFE + %d, 1, 30, 0, -1, 0, "Plate a tool"},' % (sat, k_, R(m), k_))
        continue
    ii = ', '.join('{%s, %d}' % (R(a), q) for a, q in ins)
    o2 = ', %s, %d' % (R(out2[0]), out2[1]) if out2 else ', -1, 0'
    procs.append('    {%s, {%s}, %s, %d, %s, %d%s, %s},' % (sat, ii, R(out[0]), out[1], fnum(secs), heat, o2, cstr(nm) if nm else 'nullptr'))
drops = ['    {%s, %s, %s, CRef(), %s, %d, %sf, false},' % (a, b or 0, t, R(it), n, c) for (a, b, t, it, n, c) in DROPS]

# ---------------- the device table (header) ----------------
GK = {'ALWAYS': 'G_ALWAYS', 'MECH': 'G_MECH', 'WATER': 'G_WATER', 'SALT': 'G_SALT', 'WIND': 'G_WIND', 'SUN': 'G_SUN', 'HOT': 'G_HOT', 'WATERSKY': 'G_WATERSKY', 'ORBIT': 'G_ORBIT'}
devs = []
for e in E:
    k = e['kind']
    if k not in PLACE or k in ('blk', 'mkst', 'st'): continue
    dk = {'gen': 'D_GEN', 'fgen': 'D_FGEN', 'pgen': 'D_PGEN', 'bat': 'D_BAT', 'wire': 'D_WIRE', 'pole': 'D_POLE', 'switch': 'D_SWITCH', 'meter': 'D_METER',
          'lamp': 'D_LAMP', 'heat': 'D_LAMP', 'dev': 'D_USE', 'mst': 'D_USE', 'pst': 'D_USE', 'store': 'D_USE', 'ride': 'D_RIDE', 'conveyor': 'D_CONVEYOR',
          'telepad': 'D_TELEPAD', 'ship': 'D_SHIP', 'outpost': 'D_GEN', 'borer': 'D_BORER', 'pump': 'D_PUMP'}[k]
    amt = e.get('out', e.get('draw', 0)) or 0
    if k == 'bat': amt = e['rate']
    flags = []
    if e.get('night'): flags.append('F_NIGHT')
    if e.get('self') or e.get('selfpow') or e.get('nopower'): flags.append('F_SELF')
    if e.get('smart'): flags.append('F_SMART')
    if e.get('link'): flags.append('F_LINK')
    if k in ('mst', 'outpost'): flags.append('F_MAKE')
    if k in ('pst',): flags.append('F_PROC')
    if k == 'ride' and e.get('mode') == 'column': flags.append('F_COLUMN')
    if dk == 'D_USE' and not needs_power(e) and not (e.get('draw')): flags.append('F_SELF')
    devs.append('    {%d, %d, %s, %s, %s, %s, %d, %s, %s, %s},' % (e['block'], e.get('alt', -1), dk, GK.get(e.get('gk'), 'G_NONE'), fnum(amt), fnum(e.get('cap', 0)),
                e.get('reach', e.get('range', 0)), ' | '.join(flags) or '0', cstr(e.get('fx', '')), cstr(e['tree'])))

H = ['// Generated with the tables of src/content_b5.cpp (Builder 5: electricity, electronics, computing, chips, self-replication,',
     '// the interstellar mission, chemicals, power branches, the deep world). Ids for the world side (world_b5.cpp).',
     '#pragma once', '#include <cstdint>', '']
for e in E:
    H.append('constexpr int B5I_%s = %d;' % (e['tree'], e['id']))
    if 'block' in e: H.append('constexpr int B5B_%s = %d;' % (e['tree'], e['block']))
    if 'alt' in e: H.append('constexpr int B5B_%s_on = %d;' % (e['tree'], e['alt']))
H += ['',
      '// Power devices: what each placed block does on a network (world_b5.cpp).',
      'enum B5Kind : uint8_t { D_GEN, D_FGEN, D_PGEN, D_BAT, D_WIRE, D_POLE, D_SWITCH, D_METER, D_LAMP, D_USE, D_RIDE, D_CONVEYOR, D_TELEPAD, D_SHIP, D_BORER, D_PUMP };',
      '// generators: always; turned by a mechanical block beside it; water beside; salt water beside; open sky (more when high);',
      '// daylight under the sky; hot rock or lava beside; water beside or open sky; open sky once GPS satellites fly',
      'enum B5Gen : uint8_t { G_NONE, G_ALWAYS, G_MECH, G_WATER, G_SALT, G_WIND, G_SUN, G_HOT, G_WATERSKY, G_ORBIT };',
      'enum B5Flag : uint8_t { F_NIGHT = 1, F_SELF = 2, F_SMART = 4, F_LINK = 8, F_MAKE = 16, F_PROC = 32, F_COLUMN = 64 };',
      'struct B5Dev {',
      '    int block, alt;        // its block (lamps and switches: alt is the lit / closed block)',
      '    uint8_t kind, gen;',
      '    float amount, cap;     // generators: power out; users: power drawn; batteries: rate and capacity',
      '    int reach;             // poles: link distance; rides: range',
      '    uint8_t flags;',
      '    const char* fx;        // a user\'s right-click effect',
      '    const char* tree;',
      '};',
      'inline const B5Dev B5_DEVS[] = {'] + devs + ['};', '']
open(OUT + '/src/content_b5.h', 'w').write('\n'.join(H) + '\n')

C = ['// Tech tree chunk B5 (content.h): local DC, AC and control, electronics, computing, chips and construction,',
     '// self-replication, the interstellar mission, chemicals and materials, power branches, the deep world and wells.',
     '// Items 7400-7989, blocks 3800-3999. Generated by tools/b5gen/gen.py from its spec (edit the spec, not this file); the electricity rules and every',
     '// right-click effect live in world_b5.cpp. Ids are stable (saves): append, never renumber.',
     '#include "content.h"', '#include "content_b5.h"', '',
     'static const CItem ITEMS[] = {'] + items + ['};', '', 'static const CBlock BLOCKS_[] = {'] + blocks + ['};', '',
     'static const CRecipe RECIPES_[] = {'] + recipes + ['};', '', 'static const CStation STATIONS_[] = {'] + stations + ['};', '',
     'static const CProc PROCS_[] = {'] + procs + ['};', '', 'static const CDrop DROPS_[] = {'] + drops + ['};', '',
     'CONTENT_CHUNK(b5, CONTENT_ARR(ITEMS), CONTENT_ARR(BLOCKS_), CONTENT_ARR(RECIPES_), CONTENT_ARR(STATIONS_), CONTENT_ARR(PROCS_));',
     'CONTENT_DROPS(b5, DROPS_);', '']
open(OUT + '/src/content_b5.cpp', 'w').write('\n'.join(C))
print('items', len(E), 'last item', iid - 1, 'blocks', bid - 3800, 'recipes', len(recipes), 'procs', len(procs), 'stations', len(stations), 'devs', len(devs))

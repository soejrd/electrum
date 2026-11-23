"""Relocate the GND tie vias that violate native hole-to-hole spacing (0.3 mm).

Three vias added by 05_2_gnd_repair.py sit too close to another via (two of them
on existing GND vias, one on each other). Each is moved to a nearby legal site and
bridged back to its old position with a short GND track on layer 1, so the island
each one serves keeps exactly the same connectivity. Nothing else is touched.

Local analysis only; performs no edits.
"""
import importlib.util
import json
import math
from pathlib import Path

spec = importlib.util.spec_from_file_location('lib', Path(__file__).parent / '05_2_repair_lib.py')
lib = importlib.util.module_from_spec(spec)
spec.loader.exec_module(lib)

root = Path(__file__).parent
mm = .0254
HOLE = .30                    # native 'Hole to Hole' limit, mm
VIA_SIZES = ((.61, .305), (.5, .3))
SLOTS = [lib.Shape('slot', '', {1, 2}, 'USB_SHIELD_SLOT', box=(32.9, 97.35, 35.6, 99.1))]

cur = json.loads((root / '05_2_gndfix0_snapshot.json').read_text(encoding='utf-8-sig'))
base = json.loads((root / '05_2_gnd1_snapshot.json').read_text(encoding='utf-8-sig'))
my_vias = {v['id'] for v in cur['vias']} - {v['id'] for v in base['vias']}
my_tracks = {t['id'] for t in cur['tracks']} - {t['id'] for t in base['tracks']}
my_tracks = {i for i in my_tracks if next(t for t in cur['tracks'] if t['id'] == i)['net'] == 'GND'}
print('my repair:', len(my_vias), 'vias,', len(my_tracks), 'GND tracks')


def holes(rows):
    return [(r['id'], (r['x'] * mm, r['y'] * mm), r['drill'] * mm) for r in rows]


conflicts = []
V = holes(cur['vias'])
for i in range(len(V)):
    for j in range(i + 1, len(V)):
        gap = math.dist(V[i][1], V[j][1]) - V[i][2] / 2 - V[j][2] / 2
        if gap < HOLE and (V[i][0] in my_vias or V[j][0] in my_vias):
            conflicts.append((gap, V[i], V[j]))

move = {}                      # via id -> (partner id, gap)
for gap, a, b in conflicts:
    if a[0] in my_vias and b[0] in my_vias:
        pick = a if a[0] > b[0] else b        # keep the lower id, move the other
    else:
        pick = a if a[0] in my_vias else b
    move[pick[0]] = (b[0] if pick is a else a[0], round(gap, 3))
print('to relocate:', json.dumps(move))

# ------------------------------------------------------------------ world
def build(dropped=(), extra_vias=(), extra_tracks=()):
    shapes = []
    for c in cur['components']:
        for p in c['pads']:
            lay = {1, 2} if p['layer'] == 12 else {p['layer']}
            shapes.append(lib.Shape('pad', p['net'], lay, f"{c['designator']}_{p['n']}", box=lib.pad_box(p)))
    for t in cur['tracks']:
        if t['id'] in dropped:
            continue
        shapes.append(lib.Shape('track', t['net'], {t['layer']}, t['id'],
                                seg=((t['x1'] * mm, t['y1'] * mm), (t['x2'] * mm, t['y2'] * mm)),
                                r=t['width'] * mm / 2))
    for v in cur['vias']:
        if v['id'] in dropped:
            continue
        shapes.append(lib.Shape('via', v['net'], {1, 2}, v['id'],
                                pt=(v['x'] * mm, v['y'] * mm), r=v['diameter'] * mm / 2, hole=v['drill'] * mm))
    for sv in extra_vias:
        shapes.append(lib.Shape('via', 'GND', {1, 2}, 'PLANVIA', pt=(sv['x'], sv['y']), r=sv['d'] / 2,
                                hole=sv['drill']))
    for st in extra_tracks:
        shapes.append(lib.Shape('track', 'GND', {1, 2}, 'PLANTRACK', seg=(st['a'], st['b']), r=st['width'] / 2))
    return shapes + SLOTS


def hole_clear(shapes, pt, drill):
    for s in shapes:
        if s.kind != 'via' or not s.hole:
            continue
        if math.dist(pt, s.pt) - drill / 2 - s.hole / 2 < HOLE:
            return False
    return True


plan_vias, plan_tracks, notes, failures, merges = [], [], [], [], []
by_pt = {(round(v['x'] * mm, 4), round(v['y'] * mm, 4)): v['id'] for v in cur['vias']}

for vid, (partner, gap) in sorted(move.items()):
    src = next(v for v in cur['vias'] if v['id'] == vid)
    pt0 = (src['x'] * mm, src['y'] * mm)
    dropped = {vid}
    found = None
    for width in (.3, .25, .2, .15):
        for d, drill in VIA_SIZES:
            world = build(dropped, plan_vias, plan_tracks)
            for radius in [round(.45 + k * .12, 3) for k in range(28)]:
                for angle in range(0, 360, 6):
                    a = math.radians(angle)
                    cand = (round(pt0[0] + radius * math.cos(a), 4), round(pt0[1] + radius * math.sin(a), 4))
                    if not hole_clear(world, cand, drill):
                        continue
                    ok, why = lib.clear_at(world, cand, 'GND', d / 2, (1, 2))
                    if not ok:
                        continue
                    if not lib.clear_track(world, pt0, cand, 1, width, 'GND')[0]:
                        continue
                    found = (cand, d, drill, width)
                    break
                if found:
                    break
            if found:
                break
        if found:
            break
    if not found:
        # Two adjacent tie vias of mine can be merged instead: if this via sits
        # close enough that its escape track already overlaps the partner's via
        # annulus, deleting it leaves that island tied through the partner.
        par = next(v for v in cur['vias'] if v['id'] == partner)
        par_r = par['diameter'] * mm / 2
        ends = [t for t in cur['tracks'] if t['id'] in my_tracks
                and min(math.dist(pt0, (t['x1'] * mm, t['y1'] * mm)),
                        math.dist(pt0, (t['x2'] * mm, t['y2'] * mm))) < .02]
        if ends and math.dist(pt0, (par['x'] * mm, par['y'] * mm)) < par_r:
            merges.append({'via': vid, 'into': partner, 'gap_mm': gap,
                           'stranded': [e['id'] for e in ends]})
            plan_vias = [v for v in plan_vias]
            print('  merge', vid, [round(v, 2) for v in pt0], 'into', partner,
                  'd=%.3f < r=%.3f' % (math.dist(pt0, (par['x'] * mm, par['y'] * mm)), par_r))
            continue
        failures.append({'via': vid, 'reason': 'no legal relocation site'})
        continue
    cand, d, drill, width = found
    plan_vias.append({'x': cand[0], 'y': cand[1], 'd': d, 'drill': drill})
    plan_tracks.append({'layer': 1, 'width': width, 'a': pt0, 'b': cand})
    notes.append({'via': vid, 'was': [round(v, 3) for v in pt0], 'now': [round(v, 3) for v in cand],
                  'moved_mm': round(math.dist(pt0, cand), 3), 'd': d, 'drill': drill,
                  'width': width, 'conflict_with': partner, 'gap_mm': gap})
    print('  move', vid, [round(v, 2) for v in pt0], '->', [round(v, 2) for v in cand],
          'd=%.2f w=%.2f' % (d, width))

final = build(dropped=set(move), extra_vias=plan_vias, extra_tracks=plan_tracks)
bad = lib.violations(final)
# lib skips same-net pairs, so sweep hole-to-hole separately at the native 0.3 mm
holes_final = [(s.label, s.pt, s.hole) for s in final if s.kind == 'via' and s.hole]
for i in range(len(holes_final)):
    for j in range(i + 1, len(holes_final)):
        got = math.dist(holes_final[i][1], holes_final[j][1]) - holes_final[i][2] / 2 - holes_final[j][2] / 2
        if got < HOLE:
            bad.append({'planned': 'hole ' + holes_final[i][0], 'against': holes_final[j][0],
                        'need_mm': HOLE, 'got_mm': round(got, 3),
                        'at': [round(v, 3) for v in holes_final[i][1]]})
summary = {'conflicts': len(conflicts), 'relocated': len(notes), 'merged': len(merges),
           'failures': failures, 'violations': len(bad), 'notes': notes, 'merges': merges}
(root / '05_2_gnd_holefix_plan.json').write_text(
    json.dumps({**summary, 'delete_vias': sorted(move), 'vias': plan_vias, 'tracks': plan_tracks,
                'violation_detail': bad}, indent=2) + '\n', encoding='utf-8')
print(json.dumps({k: v for k, v in summary.items() if k not in ('notes', 'merges')}, indent=1))
for b in bad[:8]:
    print('  ', b)

rot = lambda v: round(v / mm, 6)
lines = [
    '// Relocate the three GND tie vias that break native hole-to-hole spacing.',
    "const board='4f1e3261a2e5879a';",
    "if((await eda.dmt_SelectControl.getCurrentDocumentInfo())?.uuid!==board)throw Error('Wrong PCB');",
    f"const del={json.dumps(sorted(move))};",
    f"const vias={json.dumps([[rot(v['x']), rot(v['y']), rot(v['d']), rot(v['drill'])] for v in plan_vias])};",
    f"const tracks={json.dumps([[1, rot(t['a'][0]), rot(t['a'][1]), rot(t['b'][0]), rot(t['b'][1]), rot(t['width'])] for t in plan_tracks])};",
    "const report={deleted:[],vias:[],tracks:[],errors:[],rebuilds:[]};",
    "if(del.length){if(await eda.pcb_PrimitiveVia.delete(del))report.deleted=del;else report.errors.push('via delete failed');}",
    "for(const [x,y,d,drill] of vias){try{const v=await eda.pcb_PrimitiveVia.create('GND',x,y,drill,d);"
    "if(v)report.vias.push(v.getState_PrimitiveId());else report.errors.push('via null '+x+','+y);}catch(e){report.errors.push('via '+x+','+y+': '+e.message);}}",
    "for(const [layer,x1,y1,x2,y2,w] of tracks){try{const p=await eda.pcb_PrimitiveLine.create('GND',layer,x1,y1,x2,y2,w);"
    "if(p)report.tracks.push(p.getState_PrimitiveId());else report.errors.push('line null '+x1+','+y1);}catch(e){report.errors.push('line '+x1+','+y1+': '+e.message);}}",
    "for(const p of await eda.pcb_PrimitivePour.getAll())report.rebuilds.push(!!await p.rebuildCopperRegion());",
    "const drc=await eda.pcb_Drc.check(true,false,true);",
    "return {report,drcSummary:drc.map(c=>({name:c.name,count:c.list.reduce((n,g)=>n+g.list.length,0)}))};",
]
(root / '05_2_gnd_holefix.js').write_text('\n'.join(lines) + '\n', encoding='utf-8')
print('emitted')

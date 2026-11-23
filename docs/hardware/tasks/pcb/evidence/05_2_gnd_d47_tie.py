"""Tie the D47_2 GND island to already-pour-connected GND copper by a track.

The D47_2 cluster (D47_2 pad, the chain of thin GND tracks west of it and its two
vias at 29.01/94.35 and 31.25/93.91) is an island: neither via reaches bottom
copper. Its neighbour C59_2 is tied by the via at (32.82, 91.20), so a GND track
from the island to C59_2's pad closes the island without adding any new hole.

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
HOLE = .30
VIA_SIZES = ((.61, .305), (.5, .3))
SLOTS = [lib.Shape('slot', '', {1, 2}, 'USB_SHIELD_SLOT', box=(32.9, 97.35, 35.6, 99.1))]
cur = json.loads((root / '05_2_gndfix3_snapshot.json').read_text(encoding='utf-8-sig'))


def build(extra_tracks=(), extra_vias=()):
    shapes = []
    for c in cur['components']:
        for p in c['pads']:
            lay = {1, 2} if p['layer'] == 12 else {p['layer']}
            shapes.append(lib.Shape('pad', p['net'], lay, f"{c['designator']}_{p['n']}", box=lib.pad_box(p)))
    for t in cur['tracks']:
        shapes.append(lib.Shape('track', t['net'], {t['layer']}, t['id'],
                                seg=((t['x1'] * mm, t['y1'] * mm), (t['x2'] * mm, t['y2'] * mm)),
                                r=t['width'] * mm / 2))
    for v in cur['vias']:
        shapes.append(lib.Shape('via', v['net'], {1, 2}, v['id'],
                                pt=(v['x'] * mm, v['y'] * mm), r=v['diameter'] * mm / 2, hole=v['drill'] * mm))
    for sv in extra_vias:
        shapes.append(lib.Shape('via', 'GND', {1, 2}, 'PLANVIA', pt=(sv['x'], sv['y']), r=sv['d'] / 2,
                                hole=sv['drill']))
    for st in extra_tracks:
        shapes.append(lib.Shape('track', 'GND', {1, 2}, 'PLANTRACK', seg=(st['a'], st['b']), r=st['width'] / 2))
    return shapes + SLOTS


world = build()

# island anchors: D47_2's own pad, and the west end of its GND chain
A1 = (31.501, 94.351)
A2 = (28.700, 94.351)
# targets: C59_2's pad (GND, already tied to the pour by the via at 32.82,91.20)
C59 = next(c for c in cur['components'] if c['designator'] == 'C59')
T = next(p for p in C59['pads'] if p['net'] == 'GND')
T_pt = (T['x'] * mm, T['y'] * mm)
T_box = lib.pad_box(T)
print('target C59_2 at %.3f,%.3f' % T_pt)

plan_tracks, notes, failures = [], [], []
for anchor in (A1, A2):
    got = None
    for width in (.3, .25, .2, .15):
        ok, why = lib.clear_track(world + build(plan_tracks), anchor, T_pt, 1, width, 'GND')
        if ok:
            got = (anchor, T_pt, width, 'straight')
            break
        win = (min(anchor[0], T_pt[0]) - 2.5, min(anchor[1], T_pt[1]) - 1.5,
               max(anchor[0], T_pt[0]) + 2.5, max(anchor[1], T_pt[1]) + 1.5)
        path = lib.maze(world + build(plan_tracks), (anchor[0] - .3, anchor[1] - .3, anchor[0] + .3, anchor[1] + .3),
                        lambda p: lib.pt_box(p, T_box) <= .05, 1, width, 'GND', win)
        if path:
            path = lib.simplify(path)
            if all(lib.clear_track(world + build(plan_tracks), a, b, 1, width, 'GND')[0]
                   for a, b in zip(path, path[1:])):
                got = (anchor, T_pt, width, 'maze')
                plan_tracks = [{'layer': 1, 'width': width, 'a': a, 'b': b} for a, b in zip(path, path[1:])]
                break
    if got:
        anchor, tgt, width, how = got
        if how == 'straight':
            plan_tracks = [{'layer': 1, 'width': width, 'a': anchor, 'b': tgt}]
        notes.append({'anchor': [round(v, 3) for v in anchor], 'target': [round(v, 3) for v in tgt],
                      'width': width, 'method': how, 'segments': len(plan_tracks)})
        print('  tie from', [round(v, 2) for v in anchor], '->', [round(v, 2) for v in tgt], width, how)
        break

final = build(plan_tracks)
bad = lib.violations(final)
summary = {'tie': len(plan_tracks) > 0, 'tracks': plan_tracks, 'notes': notes,
           'failures': failures, 'violations': len(bad)}
(root / '05_2_gnd_d47_tie_plan.json').write_text(
    json.dumps({**summary, 'violation_detail': bad}, indent=2) + '\n', encoding='utf-8')
print(json.dumps({k: v for k, v in summary.items() if k != 'tracks'}, indent=1))
for b in bad[:6]:
    print('  ', b)

rot = lambda v: round(v / mm, 6)
lines = [
    '// Tie the D47_2 GND island to C59_2 (already pour-connected).',
    "const board='4f1e3261a2e5879a';",
    "if((await eda.dmt_SelectControl.getCurrentDocumentInfo())?.uuid!==board)throw Error('Wrong PCB');",
    f"const tracks={json.dumps([[1, rot(t['a'][0]), rot(t['a'][1]), rot(t['b'][0]), rot(t['b'][1]), rot(t['width'])] for t in plan_tracks])};",
    "const report={tracks:[],errors:[],rebuilds:[]};",
    "for(const [layer,x1,y1,x2,y2,w] of tracks){try{const p=await eda.pcb_PrimitiveLine.create('GND',layer,x1,y1,x2,y2,w);"
    "if(p)report.tracks.push(p.getState_PrimitiveId());else report.errors.push('line null '+x1+','+y1);}catch(e){report.errors.push('line '+x1+','+y1+': '+e.message);}}",
    "for(const p of await eda.pcb_PrimitivePour.getAll())report.rebuilds.push(!!await p.rebuildCopperRegion());",
    "const drc=await eda.pcb_Drc.check(true,false,true);",
    "const gnd=drc.find(c=>c.name==='Connection Error')?.list.find(g=>g.name==='GND');",
    "return {report,gndOpen:gnd?gnd.list.map(i=>({obj:i.obj1.suffix,type:i.obj1.typeName,pos:[Math.round(i.pos.x*.254*100)/100,Math.round(i.pos.y*.254*100)/100]})):[]};",
]
(root / '05_2_gnd_d47_tie.js').write_text('\n'.join(lines) + '\n', encoding='utf-8')
print('emitted')

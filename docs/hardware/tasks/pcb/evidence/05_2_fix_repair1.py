"""Correct the clearance errors left by the first local-repair pass.

Keeps the good copper. Restores C56 to its original pose (so the original dVdt
wiring can return), replaces the eFuse OUT route with a verified route over the
top of U2, and drops the J1-shield-slot stitch. Emits 05_2_fix_repair1.js.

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
live = json.loads((root / '05_2_repair1_snapshot.json').read_text(encoding='utf-8-sig'))
base = json.loads((root / '05_2_postcleanup_snapshot.json').read_text(encoding='utf-8-sig'))
mm = .0254
C56_HOME = (22.0, 85.0)
SLOTS = [lib.Shape('slot', '', {1, 2}, 'USB_SHIELD_SLOT', box=(32.9, 96.9, 35.6, 99.1))]


def shapes_of(snapshot, include_slots=True):
    out = []
    for c in snapshot['components']:
        for p in c['pads']:
            layers = {1, 2} if p['layer'] == 12 else {p['layer']}
            out.append(lib.Shape('pad', p['net'], layers, f"{c['designator']}_{p['n']}", box=lib.pad_box(p)))
    for t in snapshot['tracks']:
        out.append(lib.Shape('track', t['net'], {t['layer']}, t['id'],
                             seg=((t['x1'] * mm, t['y1'] * mm), (t['x2'] * mm, t['y2'] * mm)),
                             r=t['width'] * mm / 2))
    for v in snapshot['vias']:
        out.append(lib.Shape('via', v['net'], {1, 2}, v['id'],
                             pt=(v['x'] * mm, v['y'] * mm), r=v['diameter'] * mm / 2))
    return out + (SLOTS if include_slots else [])


def c56_pads(centre, snapshot):
    delta = (centre[0] - C56_HOME[0], centre[1] - C56_HOME[1])
    out = []
    for c in snapshot['components']:
        if c['designator'] != 'C56':
            continue
        for p in c['pads']:
            out.append(lib.Shape('pad', p['net'], {p['layer']}, f"PLANC56_{p['n']}",
                                 box=lib.pad_box(p, delta)))
    return out


current = shapes_of(live)
new_tracks = {t['id'] for t in live['tracks']} - {t['id'] for t in base['tracks']}
old_dvdt = [t for t in base['tracks'] if t['net'] == 'EFUSE_DVDT']

REMOVE = [s.label for s in current if s.kind == 'track' and s.label in new_tracks
          and s.net == '5V_MAIN' and s.layers == {1}
          and all(19.0 <= p[0] <= 25.0 and 84.0 <= p[1] <= 90.0 for p in s.seg)]
REMOVE += [s.label for s in current if s.kind == 'track' and s.net == 'EFUSE_DVDT']
e35 = [s for s in current if s.kind == 'via' and s.net == 'GND' and math.dist(s.pt, (33.6804, 97.716)) < .05]
REMOVE += [s.label for s in e35]
if e35:
    REMOVE += [s.label for s in current if s.kind == 'track' and s.net == 'GND'
               and min(math.dist(s.seg[0], e35[0].pt), math.dist(s.seg[1], e35[0].pt)) < .05]
print('removals:', REMOVE)

keep = [s for s in current if s.label not in set(REMOVE) and not s.label.startswith('C56_')]

restore = [lib.Shape('track', t['net'], {t['layer']}, 'PLANRESTORE_' + t['id'],
                     seg=((t['x1'] * mm, t['y1'] * mm), (t['x2'] * mm, t['y2'] * mm)),
                     r=t['width'] * mm / 2) for t in old_dvdt]
print('restoring dVdt:', [(s.seg, round(s.r * 2, 3)) for s in restore])

OUT = [(20.7645, 87.0001), (20.7645, 88.95), (23.3, 88.95), (23.3, 87.0)]
out_shapes = [lib.Shape('track', '5V_MAIN', {1}, 'PLANOUT_5V', seg=(a, b), r=.127)
              for a, b in zip(OUT, OUT[1:])]

world = keep + restore + out_shapes + c56_pads(C56_HOME, live)
bad = lib.violations(world)
print('planned violations:', len(bad))
for v in bad[:12]:
    print('  ', v)

C55 = next(s for s in current if s.label == 'C55_1')
print('route ends inside C55_1:', C55.box[0] <= 23.3 <= C55.box[2], C55.box[1] <= 87.0 <= C55.box[3])
U2_6 = next(s for s in current if s.label == 'U2_6')
print('route starts inside U2_6:', U2_6.box[0] <= 20.7645 <= U2_6.box[2], U2_6.box[1] <= 87.0001 <= U2_6.box[3])

# The moved R28 must stay clear of the new route; report its current pose.
r28 = [s for s in current if s.label.startswith('R28_')]
print('R28 pads now:', [(s.label, [round(v, 3) for v in s.box]) for s in r28])

rot = lambda v: round(v / mm, 6)
expected_c56 = next([round(c['x'], 3), round(c['y'], 3)] for c in live['components']
                    if c['designator'] == 'C56')
rows_via = []
rows_line = [[net, 1, rot(a[0]), rot(a[1]), rot(b[0]), rot(b[1]), rot(w)]
             for net, a, b, w in
             [('EFUSE_DVDT', s.seg[0], s.seg[1], 10.0) for s in restore]
             + [('5V_MAIN', a, b, 10.0) for a, b in zip(OUT, OUT[1:])]]
lines = [
    '// Correct the clearance errors from the first local-repair pass.',
    "const board='4f1e3261a2e5879a';",
    "if((await eda.dmt_SelectControl.getCurrentDocumentInfo())?.uuid!==board)throw Error('Wrong PCB');",
    f"const removeIds={json.dumps(REMOVE)};",
    f"const target={json.dumps([rot(C56_HOME[0]), rot(C56_HOME[1])])};",
    f"const expectedC56={json.dumps(expected_c56)};",
    "const all=await eda.pcb_PrimitiveComponent.getAll();",
    "const c56=all.find(c=>c.getState_Designator()==='C56');",
    "if(!c56)throw Error('C56 missing');",
    "if(Math.abs(c56.getState_X()-expectedC56[0])>.1||Math.abs(c56.getState_Y()-expectedC56[1])>.1)"
    "throw Error('Unexpected C56 pose '+c56.getState_X()+','+c56.getState_Y());",
    "const lineAll=await eda.pcb_PrimitiveLine.getAll();",
    "const viaAll=await eda.pcb_PrimitiveVia.getAll();",
    "const report={removed:[],moved:[],vias:[],tracks:[],errors:[],rebuilds:[]};",
    "for(const id of removeIds){",
    " if(lineAll.some(p=>p.getState_PrimitiveId()===id)){if(await eda.pcb_PrimitiveLine.delete([id]))report.removed.push(id);else report.errors.push('line delete '+id);}",
    " else if(viaAll.some(p=>p.getState_PrimitiveId()===id)){if(await eda.pcb_PrimitiveVia.delete([id]))report.removed.push(id);else report.errors.push('via delete '+id);}}",
    "if(!await eda.pcb_PrimitiveComponent.modify(c56.getState_PrimitiveId(),{x:target[0],y:target[1]}))"
    "report.errors.push('C56 move failed');else report.moved.push('C56');",
    f"const vias={json.dumps(rows_via)};",
    "for(const [net,x,y] of vias){try{const v=await eda.pcb_PrimitiveVia.create(net,x,y,.305/.0254,.61/.0254);"
    "if(v)report.vias.push(v.getState_PrimitiveId());else report.errors.push('via null');}catch(e){report.errors.push('via '+e.message);}}",
    f"const tracks={json.dumps(rows_line)};",
    "for(const [net,layer,x1,y1,x2,y2,w] of tracks){try{const p=await eda.pcb_PrimitiveLine.create(net,layer,x1,y1,x2,y2,w);"
    "if(p)report.tracks.push(p.getState_PrimitiveId());else report.errors.push('line null '+net);}catch(e){report.errors.push('line '+net+' '+e.message);}}",
    "for(const p of await eda.pcb_PrimitivePour.getAll())report.rebuilds.push(!!await p.rebuildCopperRegion());",
    "const drc=await eda.pcb_Drc.check(true,false,true);",
    "return {report,drcSummary:drc.map(c=>({name:c.name,count:c.list.reduce((n,g)=>n+g.list.length,0)}))};",
]
(root / '05_2_fix_repair1.js').write_text('\n'.join(lines) + '\n', encoding='utf-8')
print('emitted 05_2_fix_repair1.js with', len(rows_line), 'tracks')

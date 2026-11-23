"""Emit the verified-clean subset of the local repairs (no clearance errors).

Drops the parts that produced native clearance errors: the eFuse OUT top route,
the C56 move (and its temporary dVdt rebuild) and the J1-shield-slot stitch.
"""
import importlib.util
import json
from pathlib import Path

spec = importlib.util.spec_from_file_location('lib', Path(__file__).parent / '05_2_repair_lib.py')
lib = importlib.util.module_from_spec(spec)
spec.loader.exec_module(lib)

root = Path(__file__).parent
plan = json.loads((root / '05_2_local_repair_plan.json').read_text())
mp = .0254

import math

drop_vias = {(33.6804, 97.716)}
vias = [v for v in plan['vias']
        if all(math.dist((v['x'], v['y']), d) > .01 for d in drop_vias)]
e35_via = (33.6804, 97.716)


def is_drop_track(t):
    if t['net'] == 'EFUSE_DVDT':
        return True
    if t['net'] == '5V_MAIN' and t['layer'] == 1 and all(19.0 <= p[0] <= 25.0 and 84.0 <= p[1] <= 90.0 for p in (t['a'], t['b'])):
        return True
    if t['net'] == 'GND' and min(abs(t['a'][0] - e35_via[0]) + abs(t['a'][1] - e35_via[1]),
                                 abs(t['b'][0] - e35_via[0]) + abs(t['b'][1] - e35_via[1])) < .2:
        return True
    return False


tracks = [t for t in plan['tracks'] if not is_drop_track(t)]
moves = {'R28': plan['moves']['R28']}

shapes = lib.build_world(moves={k: tuple(v) for k, v in moves.items()},
                         extra_vias=vias, extra_tracks=tracks)
bad = lib.violations(shapes)
print(json.dumps({'vias': len(vias), 'tracks': len(tracks), 'violations': len(bad)}, ensure_ascii=True))
for v in bad[:6]:
    print('  ', v)

rot = lambda v: round(v / mp, 6)
live = lib.live
expected = {c['designator']: [round(c['x'], 3), round(c['y'], 3)] for c in live['components']
            if c['designator'] in moves}
lines = [
    '// Verified-clean subset of the phase-5.2 local repairs.',
    "const board='4f1e3261a2e5879a';",
    "if((await eda.dmt_SelectControl.getCurrentDocumentInfo())?.uuid!==board)throw Error('Wrong PCB');",
    f"const moves={json.dumps({d: [rot(x), rot(y)] for d, (x, y) in moves.items()})};",
    f"const expected={json.dumps(expected)};",
    f"const vias={json.dumps([[v['net'], rot(v['x']), rot(v['y'])] for v in vias])};",
    f"const tracks={json.dumps([[t['net'], t['layer'], rot(t['a'][0]), rot(t['a'][1]), rot(t['b'][0]), rot(t['b'][1]), rot(t['width'])] for t in tracks])};",
    "const all=await eda.pcb_PrimitiveComponent.getAll();",
    "for(const [d,dv] of Object.entries(moves)){const c=all.find(x=>x.getState_Designator()===d);"
    "if(!c)throw Error('Missing '+d);const e=expected[d];"
    "if(Math.abs(c.getState_X()-e[0])>.1||Math.abs(c.getState_Y()-e[1])>.1)throw Error('Unexpected pose '+d);c.__delta=dv;}",
    "const report={moved:[],vias:[],tracks:[],errors:[],rebuilds:[]};",
    "for(const c of all){if(!c.__delta)continue;"
    "if(!await eda.pcb_PrimitiveComponent.modify(c.getState_PrimitiveId(),"
    "{x:c.getState_X()+c.__delta[0],y:c.getState_Y()+c.__delta[1]}))report.errors.push('move '+c.getState_Designator());"
    "else report.moved.push(c.getState_Designator());}",
    "for(const [net,x,y] of vias){try{const v=await eda.pcb_PrimitiveVia.create(net,x,y,.305/.0254,.61/.0254);"
    "if(v)report.vias.push(v.getState_PrimitiveId());else report.errors.push('via null '+net);}catch(e){report.errors.push('via '+net+': '+e.message);}}",
    "for(const [net,layer,x1,y1,x2,y2,w] of tracks){try{const p=await eda.pcb_PrimitiveLine.create(net,layer,x1,y1,x2,y2,w);"
    "if(p)report.tracks.push(p.getState_PrimitiveId());else report.errors.push('line null '+net);}catch(e){report.errors.push('line '+net+': '+e.message);}}",
    "for(const p of await eda.pcb_PrimitivePour.getAll())report.rebuilds.push(!!await p.rebuildCopperRegion());",
    "const drc=await eda.pcb_Drc.check(true,false,true);",
    "return {report,drcSummary:drc.map(c=>({name:c.name,count:c.list.reduce((n,g)=>n+g.list.length,0)}))};",
]
(root / '05_2_apply_clean_subset.js').write_text('\n'.join(lines) + '\n', encoding='utf-8')
print('emitted')

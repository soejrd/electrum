import json
import os

HERE = os.path.dirname(os.path.abspath(__file__))
plan = json.load(open(os.path.join(HERE, '05_3_gnd_repair_plan.json'), encoding='utf-8'))
violating = {(v['at'][0], v['at'][1]) for v in plan['violations']}
mm_to_mil = 1 / 0.0254

vias = []
tracks = []
skipped = []
for item in plan['plan']:
    vx, vy = item['via_mm']
    if (vx, vy) in violating:
        skipped.append(item['designator'])
        continue
    px, py = item['pad_center_mm']
    vias.append([round(vx * mm_to_mil, 4), round(vy * mm_to_mil, 4)])
    tracks.append([round(px * mm_to_mil, 4), round(py * mm_to_mil, 4), round(vx * mm_to_mil, 4), round(vy * mm_to_mil, 4)])

body = '''// Phase 5.3 GND stitch repair: bind disconnected GND pads to the continuous
// bottom pour with a beside-pad via and a short top track. Planned and
// clearance-checked in 05_3_gnd_repair.py; do not replay blindly.
const board='4f1e3261a2e5879a';
if((await eda.dmt_SelectControl.getCurrentDocumentInfo())?.uuid!==board)throw Error('Wrong PCB');
const vias=%s;
const tracks=%s;
const report={vias:[],tracks:[],errors:[],rebuilds:[]};
for(const [x,y] of vias){
  try{const v=await eda.pcb_PrimitiveVia.create('GND',x,y,%.6f,%.6f);
    if(v)report.vias.push(v.getState_PrimitiveId()); else report.errors.push('via null '+x+','+y);}
  catch(e){report.errors.push('via '+x+','+y+': '+e.message);}}
for(const [x1,y1,x2,y2] of tracks){
  try{const p=await eda.pcb_PrimitiveLine.create('GND',1,x1,y1,x2,y2,%.6f);
    if(p)report.tracks.push(p.getState_PrimitiveId()); else report.errors.push('line null '+x1+','+y1);}
  catch(e){report.errors.push('line '+x1+','+y1+': '+e.message);}}
for(const p of await eda.pcb_PrimitivePour.getAll())report.rebuilds.push(!!await p.rebuildCopperRegion());
const drc=await eda.pcb_Drc.check(true,false,true);
return {report,drcSummary:drc.map(c=>({name:c.name,count:c.list.reduce((n,g)=>n+g.list.length,0)}))};
''' % (json.dumps(vias), json.dumps(tracks), 0.305 / 0.0254, 0.61 / 0.0254, 0.254 / 0.0254)

out = os.path.join(HERE, '05_3_apply_gnd_repair.js')
open(out, 'w', encoding='utf-8').write(body)
print(json.dumps({'vias': len(vias), 'tracks': len(tracks), 'skipped_violating': skipped}))

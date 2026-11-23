import json, math, csv, random, functools, collections
import numpy as np
from scipy.sparse.csgraph import minimum_spanning_tree
from scipy.optimize import linear_sum_assignment
from pathlib import Path
root=Path('docs/hardware/tasks/pcb/evidence')
p=json.loads((root/'05_optimization_live.json').read_text())
overview=json.loads((root/'05_optimization_overview.json').read_text())
cs={c['designator']:c for c in p['components']}
def pos(p): return np.array([p['x'],p['y']])*.0254
mcu={p['net']:p for p in cs['U3']['pads'] if p['net']}
labels={(int(r['Row'])-1,int(r['Column'])-1):r['Control'] for r in csv.DictReader(open('docs/hardware/matrix-map.csv'))}
controls=[]
for c in cs.values():
 cp=next((p for p in c['pads'] if p['net'].startswith('MATRIX_COL')),None)
 if not cp or not c['designator'].startswith(('SW','ENC')): continue
 ds=[d for d in cs.values() if d['designator'].startswith('D') and any(x['net'].startswith('MATRIX_ROW') for x in d['pads']) and any(x['net'] and x['net'] in [q['net'] for q in c['pads']] and not x['net'].startswith('MATRIX') for x in d['pads'])]
 assert len(ds)==1,(c['designator'],len(ds))
 d=ds[0];rp=next(x for x in d['pads'] if x['net'].startswith('MATRIX_ROW'))
 r=int(rp['net'][-1])-1;k=int(cp['net'][-1])-1
 controls.append(dict(designator=c['designator'],diode=d['designator'],control=labels[r,k],row=r,column=k,rowPoint=pos(rp).tolist(),columnPoint=pos(cp).tolist()))
assert len(controls)==44
terminals=[]
for prefix,n in [('MATRIX_ROW',5),('MATRIX_COL',9)]:
 for i in range(n):
  net=prefix+str(i+1); pts=[pos(mcu[net])]
  pts += [pos(p) for c in cs.values() if c['designator'].startswith('R') for p in c['pads'] if p['net']==net]
  terminals.append(pts)
def mst(points):
 a=np.array(points); d=np.abs(a[:,None,:]-a[None,:,:]).sum(axis=2)
 return float(minimum_spanning_tree(d).sum())
@functools.lru_cache(maxsize=160000)
def cost(group,members):
 pts=list(terminals[group])+[np.array(controls[i]['rowPoint' if group<5 else 'columnPoint']) for i in members]
 return mst(pts)
def groups(a):
 return [tuple(sorted(a[r*9+c] for c in range(9) if a[r*9+c]>=0)) for r in range(5)]+[tuple(sorted(a[r*9+c] for r in range(5) if a[r*9+c]>=0)) for c in range(9)]
def score(a):return sum(cost(g,m) for g,m in enumerate(groups(a)))
a=[-1]*45
for i,c in enumerate(controls):a[c['row']*9+c['column']]=i
baseline=score(a);best=a[:];bestscore=baseline
rng=random.Random(20261115)
for run in range(3):
 cur=best[:] if run else a[:]; value=score(cur)
 for it in range(14000):
  i,j=rng.sample(range(45),2); before=groups(cur); affected={i//9,j//9,5+i%9,5+j%9}
  old=sum(cost(g,before[g]) for g in affected)
  cur[i],cur[j]=cur[j],cur[i];after=groups(cur)
  delta=sum(cost(g,after[g]) for g in affected)-old
  temp=10*(1-it/14000)**2+.04
  if delta<=0 or rng.random()<math.exp(-delta/temp):
   value+=delta
   if value<bestscore-1e-7:bestscore=value;best=cur[:]
  else:cur[i],cur[j]=cur[j],cur[i]
 print('run',run,'proxy',round(bestscore,2),flush=True)
# Permute pins only within the row pool and the column pool.
pin_assign=[]; newscore=0
for start,n in [(0,5),(5,9)]:
 gs=groups(best)[start:start+n]
 matrix=[]
 for local,g in enumerate(gs):
  pts=[np.array(controls[i]['rowPoint' if start==0 else 'columnPoint']) for i in g]
  # Column pullups remain fixed at their existing location for this comparison.
  fixed=terminals[start+local][1:]
  matrix.append([mst(pts+fixed+[terminals[start+other][0]]) for other in range(n)])
 rows,cols=linear_sum_assignment(matrix)
 for i,j in zip(rows,cols):
  prefix='MATRIX_ROW' if start==0 else 'MATRIX_COL';oldnet=prefix+str(j+1);net=prefix+str(i+1)
  pin_assign.append(dict(net=net,old_net_on_pad=oldnet,pad=mcu[oldnet]['n']))
  newscore+=matrix[i][j]
# Encoder signals, direct encoder push, and status LEDs: evaluate pin permutation
# with existing pullup/resistor pad positions included; no support relocation assumed.
flex=[n for n in mcu if n.startswith('ENC') or n in ['POWER_RED','PANEL_RUN_LED','SEED_LINK_LED']]
ends={n:[pos(p) for c in cs.values() if c['designator']!='U3' for p in c['pads'] if p['net']==n] for n in flex}
matrix=[[mst(ends[n]+[pos(mcu[target])]) for target in flex] for n in flex]
rows,cols=linear_sum_assignment(matrix)
encoder_assign=[dict(net=flex[i],old_net_on_pad=flex[j],pad=mcu[flex[j]]['n'],before_proxy=matrix[i][i],after_proxy=matrix[i][j]) for i,j in zip(rows,cols)]
candidate=[]
for slot,i in enumerate(best):
 if i<0:continue
 candidate.append({**controls[i], 'new_row':slot//9+1,'new_column':slot%9+1})
assert len({(c['new_row'],c['new_column']) for c in candidate})==44
def actual_stats(prefix):
 wires=[w for w in overview['wires'] if prefix(w['net'])]
 bylayer=[sum(math.hypot(t['x2']-t['x1'],t['y2']-t['y1'])*.0254 for t in p['tracks'] if t['layer']==layer and prefix(t['net'])) for layer in [1,2]]
 return dict(overview_length=sum(w['length'] for w in wires),vias=sum(w['vias'] for w in wires),top_lines=bylayer[0],bottom_lines=bylayer[1])
out=dict(model='Manhattan minimum spanning tree, obstacles ignored; fixed component pads, pullups and diode locations; not a routed length prediction',seed=20261115,iterations=42000,matrix_baseline_proxy=baseline,matrix_candidate_proxy=bestscore,matrix_candidate_permuted_pins_proxy=newscore,matrix_assignments=candidate,matrix_pin_assignments=pin_assign,encoder_status_assignments=encoder_assign,encoder_status_baseline_proxy=sum(matrix[i][i] for i in range(len(flex))),encoder_status_candidate_proxy=sum(matrix[i][j] for i,j in zip(rows,cols)),actual_matrix=actual_stats(lambda n:n.startswith('MATRIX')),actual_encoder=actual_stats(lambda n:n.startswith('ENC')),actual_status=actual_stats(lambda n:n in ['POWER_RED','PANEL_RUN_LED','SEED_LINK_LED']))
(root/'05_optimization_candidate.json').write_text(json.dumps(out,indent=2))
print(json.dumps({k:v for k,v in out.items() if 'assignments' not in k},indent=2))
print('MATRIX')
for r in range(5): print(r+1, [controls[best[r*9+c]]['designator'] if best[r*9+c]>=0 else 'SPARE' for c in range(9)])
print('PINS',pin_assign)
print('ENC',encoder_assign)

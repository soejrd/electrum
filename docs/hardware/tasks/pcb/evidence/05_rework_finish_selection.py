"""Move candidate vias off pads and validate the selected routing batch."""
import json
import math
from pathlib import Path

root = Path(__file__).parent
source = (root/'05_rework_select_routes.py').read_text(encoding='utf-8')
ns = {'__file__':str(root/'05_rework_select_routes.py'),'__name__':'selection'}
exec(compile(source,'selection','exec'),ns)
report, live, Shape, collision = ns['report'], ns['live'], ns['Shape'], ns['collision']
chosen = set(report['chosen_without_displacing_any_other_net'])
tracks = report['chosen_copper']['tracks']
vias = report['chosen_copper']['vias']
mm = .0254

def make_shapes():
    retained = [o for o in ns['current'] if o.kind=='pad' or o.net not in chosen]
    ts = [Shape('track',t['net'],{t['layer']},t['id'],
                seg=((t['x1']*mm,t['y1']*mm),(t['x2']*mm,t['y2']*mm)),r=t['width']*mm/2) for t in tracks]
    vs = [Shape('via',v['net'],{1,2},v['id'],pt=(v['x']*mm,v['y']*mm),r=v['diameter']*mm/2) for v in vias]
    return retained+ts+vs

for v in vias:
    if v['diameter']*mm < .5:
        v['diameter'] = .508/mm
    if v['drill']*mm < .3:
        v['drill'] = .3048/mm

relocations = []
for item in report['chosen_via_in_pad']:
    v = next(v for v in vias if v['id']==item['via'])
    net = v['net']
    old = (v['x']*mm,v['y']*mm)
    world = [o for o in make_shapes() if o.label!=v['id']]
    answer = None
    for width in [.254,.127]:
        for radius in [.6+i*.1 for i in range(25)]:
            for k in range(64):
                angle = k*math.pi/32
                pt = (round(old[0]+radius*math.cos(angle),4),round(old[1]+radius*math.sin(angle),4))
                newvia = Shape('via',net,{1,2},'MOVE',pt=pt,r=v['diameter']*mm/2)
                if any(o.kind=='pad' and o.net==net and ns['actual_pad_gap'](newvia,o)<.05 for o in world):continue
                pieces = [Shape('track',net,{layer},'DOGLEG',seg=(old,pt),r=width/2) for layer in [1,2]]
                if any(collision(newvia,o) or any(collision(t,o) for t in pieces) for o in world):continue
                if any(math.dist(pt,(q['x']*mm,q['y']*mm))-(v['drill']+q['drill'])*mm/2<.3 for q in vias+live['vias'] if q['id']!=v['id'] and not (q in live['vias'] and q['net'] in chosen)):continue
                answer=(pt,width);break
            if answer:break
        if answer:break
    assert answer,('No off-pad site',item)
    pt,width=answer
    relocations.append({'net':net,'via':v['id'],'from_mm':list(old),'to_mm':list(pt),'stub_width_mm':width})
    v['x'],v['y']=pt[0]/mm,pt[1]/mm
    for layer in [1,2]:
        tracks.append({'id':'OFFPAD_'+str(len(relocations))+'_'+str(layer),'net':net,'layer':layer,
                       'x1':old[0]/mm,'y1':old[1]/mm,'x2':pt[0]/mm,'y2':pt[1]/mm,'width':width/mm})

world=make_shapes()
proposed=[o for o in world if o.kind!='pad' and o.net in chosen]
bad=[]
for i,a in enumerate(proposed):
    for b in world:
        if a is b:continue
        if collision(a,b):bad.append((a.net,a.label,b.net,b.label))
assert not bad,bad[:10]

# Check actual pad connectivity again after moving each layer transition.
nc=ns['nc']
nc['live']={**live,'tracks':[t for t in live['tracks'] if t['net'] not in chosen]+tracks,
            'vias':[v for v in live['vias'] if v['net'] not in chosen]+vias}
objects=nc['build']()
groups={n:ns['pad_groups'](objects,n) for n in chosen}
assert all(len(v)==1 for v in groups.values()),groups
out={'baseline':report['baseline'],'nets':sorted(chosen),'tracks':tracks,'vias':vias,
     'via_relocations':relocations,'all_selected_pad_groups_connected':True,
     'foreign_copper_conflicts':[],'minimum_via_diameter_mm':min(v['diameter']*mm for v in vias),
     'minimum_drill_mm':min(v['drill']*mm for v in vias),
     'preservation':'No change to copper of any other net, component poses, footprints or native pad/net memberships.'}
(root/'05_rework_safe_batch_plan.json').write_text(json.dumps(out,indent=2),encoding='utf-8')
print('Verified batch:',len(chosen),'nets,',len(tracks),'tracks,',len(vias),'vias; off-pad relocations:',relocations)

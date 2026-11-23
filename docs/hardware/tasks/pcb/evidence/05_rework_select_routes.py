"""Select useful routed nets and identify exact remaining signal blockers."""
import json
import math
from pathlib import Path

root = Path(__file__).parent
read = lambda n: json.loads((root / n).read_text(encoding='utf-8'))
live = read('05_rework_after_exit_field_snapshot.json')
candidate = read('05_rework_route_candidate.json')
src = (root / '05_2_net_components.py').read_text(encoding='utf-8').replace(
    "'05_2_postcleanup_snapshot.json'", "'05_rework_after_exit_field_snapshot.json'")
nc = {'__file__': str(root / '05_2_net_components.py'), '__name__': 'connectivity'}
exec(compile(src, 'connectivity', 'exec'), nc)
src = (root / '05_2_repair_lib.py').read_text(encoding='utf-8').replace(
    "'05_2_postcleanup_snapshot.json'", "'05_rework_after_exit_field_snapshot.json'")
geo = {'__file__': str(root / '05_2_repair_lib.py'), '__name__': 'geometry'}
exec(compile(src, 'geometry', 'exec'), geo)
Shape = geo['Shape']
mm = .0254
copper = candidate['copper']['editable']
tracks, vias = [], []
for t in copper['tracks']:
    for i, (a, b) in enumerate(zip(t['points'], t['points'][1:])):
        tracks.append({'id': t.get('id', '')+':'+str(i), 'net': t['net'],
                       'layer': {'TOP': 1, 'BOTTOM': 2}[t['layer']],
                       'x1': a['x']/mm, 'y1': -a['y']/mm, 'x2': b['x']/mm, 'y2': -b['y']/mm,
                       'width': t['widthMm']/mm})
for v in copper['vias']:
    vias.append({'id': v.get('id', ''), 'net': v['net'], 'x': v['at']['x']/mm,
                 'y': -v['at']['y']/mm, 'diameter': v['diameterMm']/mm, 'drill': v['drillMm']/mm})
scope = {t['net'] for t in tracks} | {v['net'] for v in vias}
before_objects = nc['build']()
def pad_groups(objects, net):
    return [sorted(o.label for o in group if o.kind == 'pad')
            for group in nc['components'](objects, net) if any(o.kind == 'pad' for o in group)]
before = {n: pad_groups(before_objects, n) for n in scope}
nc['live'] = {**live, 'tracks': [t for t in live['tracks'] if t['net'] not in scope]+tracks,
              'vias': [v for v in live['vias'] if v['net'] not in scope]+vias}
after_objects = nc['build']()
after = {n: pad_groups(after_objects, n) for n in scope}
eligible = {n for n in candidate['improvement']['gained'] if len(after[n]) == 1 and len(before[n]) > 1}
print('Native-geometry pad groups:', {n: [len(before[n]), len(after[n])] for n in candidate['improvement']['gained']}, flush=True)

pad_records = {c['designator']+'_'+p['n']: p for c in live['components'] for p in c['pads']}
def actual_pad_gap(a, b):
    p = pad_records[b.label]
    shape = p['shape']
    if shape[0] in ['ELLIPSE', 'OVAL'] and (shape[0] == 'OVAL' or abs(shape[1]-shape[2]) < .01):
        w, h = shape[1]*mm, shape[2]*mm
        angle = math.radians(p['rot']+(0 if w >= h else 90))
        half = abs(w-h)/2
        center = (p['x']*mm, p['y']*mm)
        axis = ((center[0]-half*math.cos(angle), center[1]-half*math.sin(angle)),
                (center[0]+half*math.cos(angle), center[1]+half*math.sin(angle)))
        if a.kind == 'track': return geo['seg_seg'](a.seg, axis)-a.r-min(w,h)/2
        return geo['pt_seg'](a.pt, axis)-a.r-min(w,h)/2
    if a.kind == 'track': return geo['seg_box'](a.seg,b.box)-a.r
    return geo['pt_box'](a.pt,b.box)-a.r

def collision(a, b):
    if a.net == b.net or not a.layers & b.layers: return False
    if a.kind == 'track':
        if b.kind == 'pad': return actual_pad_gap(a,b) < .152-1e-6
        if b.kind == 'track': return geo['seg_seg'](a.seg, b.seg)-a.r-b.r < .102-1e-6
        if b.kind == 'via': return geo['pt_seg'](b.pt, a.seg)-a.r-b.r < .152-1e-6
    if a.kind == 'via':
        if b.kind == 'pad': return actual_pad_gap(a,b) < .152-1e-6
        if b.kind == 'track': return geo['pt_seg'](a.pt, b.seg)-a.r-b.r < .152-1e-6
        if b.kind == 'via': return math.dist(a.pt, b.pt)-a.r-b.r < .152-1e-6
    return False

def shapes_for(net):
    return [Shape('track', net, {t['layer']}, t['id'], seg=((t['x1']*mm,t['y1']*mm),(t['x2']*mm,t['y2']*mm)), r=t['width']*mm/2)
            for t in tracks if t['net']==net] + [Shape('via', net, {1,2}, v['id'], pt=(v['x']*mm,v['y']*mm), r=v['diameter']*mm/2)
            for v in vias if v['net']==net]

current = geo['build_world']()
new = {n: shapes_for(n) for n in eligible}
conflicts = {}
for net in sorted(eligible):
    bad = []
    for a in new[net]:
        for b in current:
            if b.kind != 'pad' and b.net in eligible: continue
            if collision(a, b):
                bad.append({'against_net': b.net, 'kind': b.kind, 'id': b.label,
                            'other_net_pad_groups': len(before.get(b.net, []))})
    conflicts[net] = list({(x['against_net'],x['kind'],x['id']):x for x in bad}.values())

report = {'baseline': '05_rework_after_exit_field_snapshot.json', 'eligible': sorted(eligible),
          'before_pad_groups': before, 'candidate_pad_groups': after, 'conflicts': conflicts,
          'tracks': tracks, 'vias': vias}
deferred_file = root/'05_rework_deferred_via_nets.json'
deferred = set(json.loads(deferred_file.read_text(encoding='utf-8'))) if deferred_file.exists() else set()
chosen = {n for n in eligible if not conflicts[n]}-deferred
rounds = []
while True:
    reject = {}
    for net in sorted(chosen):
        bad = []
        for a in new[net]:
            for b in current:
                if b.kind != 'pad' and b.net in chosen: continue
                if collision(a,b): bad.append({'net':b.net,'kind':b.kind,'id':b.label})
        if bad: reject[net] = list({(b['net'],b['kind'],b['id']):b for b in bad}.values())
    if not reject: break
    rounds.append(reject)
    chosen -= set(reject)
report['chosen_without_displacing_any_other_net'] = sorted(chosen)
report['selection_rounds'] = rounds
report['chosen_copper'] = {'tracks':[t for t in tracks if t['net'] in chosen],
                           'vias':[v for v in vias if v['net'] in chosen]}
proposed = [s for n in chosen for s in new[n]]
pair_conflicts = []
for i,a in enumerate(proposed):
    for b in proposed[i+1:]:
        if collision(a,b): pair_conflicts.append([a.net,a.label,b.net,b.label])
hole_conflicts = []
proposed_vias = [v for v in vias if v['net'] in chosen]
retained_vias = [v for v in live['vias'] if v['net'] not in chosen]
for i,a in enumerate(proposed_vias):
    for b in proposed_vias[i+1:]+retained_vias:
        gap = math.hypot(a['x']-b['x'],a['y']-b['y'])*mm-(a['drill']+b['drill'])*mm/2
        if gap < .3-1e-5: hole_conflicts.append({'a':a['id'],'b':b['id'],'gap_mm':gap})
via_in_pad = []
for a in proposed:
    if a.kind!='via': continue
    for b in current:
        if b.kind=='pad' and a.net==b.net and a.layers&b.layers and actual_pad_gap(a,b)<-.005:
            via_in_pad.append({'net':a.net,'via':a.label,'pad':b.label})
report['chosen_pair_conflicts']=pair_conflicts
report['chosen_hole_conflicts']=hole_conflicts
report['chosen_via_in_pad']=via_in_pad
(root/'05_rework_route_selection.json').write_text(json.dumps(report,indent=2),encoding='utf-8')
print('Eligible:', sorted(eligible))
print('Conflicts:', {n: v for n,v in conflicts.items() if v})
print('Chosen without changing any other net:', sorted(chosen),
      'tracks',len(report['chosen_copper']['tracks']),'vias',len(report['chosen_copper']['vias']))
print('Candidate checks:',len(pair_conflicts),'copper conflicts,',len(hole_conflicts),'hole conflicts;',len(via_in_pad),'via-in-pad cases')

"""Plan both layers of the U3 escape field, without editing CAD."""
import json
import math
from pathlib import Path

root = Path(__file__).parent
src = (root / '05_2_repair_lib.py').read_text(encoding='utf-8').replace(
    "'05_2_postcleanup_snapshot.json'", "'05_rework_after_CC_snapshot.json'")
ns = {'__file__': str(root / '05_2_repair_lib.py'), '__name__': 'geometry'}
exec(compile(src, 'geometry', 'exec'), ns)
live, Shape = ns['live'], ns['Shape']
u3 = next(c for c in live['components'] if c['designator'] == 'U3')
center = (u3['x']*.0254, u3['y']*.0254)
applied = json.loads((root / '05_rework_manual_fanout_apply.json').read_text(encoding='utf-8'))
made = [s for batch in applied['batches'] for s in batch]
owned = {s['via'] for s in made} | {s['track'] for s in made}
scope = {s['net'] for s in made}
allworld = ns['build_world']()
world = [s for s in allworld if s.kind == 'pad' or s.net not in scope]

pads = [p for p in u3['pads'] if p['net'] in scope]
def tangent(p):
    dx, dy = p['x']*.0254-center[0], p['y']*.0254-center[1]
    return dy if abs(dx) > abs(dy) else dx
# Reserve the corner escapes first.
pads.sort(key=lambda p: -abs(tangent(p)))
candidates, failed = {}, []
serial = 0
for pad in pads:
    start = (pad['x']*.0254, pad['y']*.0254)
    dx, dy = start[0]-center[0], start[1]-center[1]
    horizontal = abs(dx) > abs(dy)
    sign = 1 if (dx if horizontal else dy) > 0 else -1
    options, reasons = [], []
    for depth in ([0] if pad['net'] == 'EFUSE_FLT' else [1.0+i*.1 for i in range(26)]):
        if pad['net'] == 'EFUSE_FLT':
            prior = next(x for x in made if x['net'] == pad['net'])
            existing = next(v for v in live['vias'] if v['id'] == prior['via'])
            via = (existing['x']*.0254, existing['y']*.0254)
        else:
            via = (start[0]-sign*depth, start[1]) if horizontal else (start[0]+(.2 if sign < 0 else 0), start[1]-sign*depth)
        top = [{'layer': 1, 'a': list(start), 'b': list(via), 'width_mm': .127}]
        if not horizontal and sign < 0 and pad['net'] != 'EFUSE_FLT':
            k1, k2 = (start[0], start[1]+1.), (via[0], start[1]+1.)
            points = [start, k1, k2, via]
            top = [{'layer': 1, 'a': list(a), 'b': list(b), 'width_mm': .127} for a, b in zip(points, points[1:]) if math.dist(a, b) > .001]
        ok, why = ns['clear_at'](world, via, pad['net'], r=.254, clearance=.16)
        if not ok:
            reasons.append(why); continue
        checks = [ns['clear_track'](world, t['a'], t['b'], 1, .127, pad['net']) for t in top]
        if not all(ok for ok, _ in checks):
            reasons.extend(why for ok, why in checks if not ok); continue
        for radius in [5.4, 5.2, 5.6]:
            knee = (center[0]+sign*5., via[1]) if horizontal else (via[0], center[1]+sign*5.)
            end = (round(center[0]+sign*radius, 1), round(via[1], 1)) if horizontal else (round(via[0], 1), round(center[1]+sign*radius, 1))
            segments = top + [{'layer': 2, 'a': list(via), 'b': list(knee), 'width_mm': .127},
                        {'layer': 2, 'a': list(knee), 'b': list(end), 'width_mm': .254}]
            checks = [ns['clear_track'](world, x['a'], x['b'], x['layer'], x['width_mm'], pad['net']) for x in segments[len(top):]]
            if all(ok for ok, _ in checks):
                prior = next(x for x in made if x['net'] == pad['net'])
                options.append({'candidate_id': serial, 'net': pad['net'], 'pad': pad['n'],
                                'via_mm': list(via), 'segments': segments,
                                'via_id': prior['via'], 'top_track_id': prior['track']})
                serial += 1
                break  # Same inner escape geometry; prefer the first legal coarse terminal.
            reasons.extend(why for ok, why in checks if not ok)
    candidates[pad['net']] = options
    if not options: failed.append({'net': pad['net'], 'blockers': sorted(set(reasons))})

from functools import lru_cache
by_id = {x['candidate_id']: x for options in candidates.values() for x in options}
@lru_cache(None)
def compatible(i, j):
    a, b = by_id[i], by_id[j]
    if math.dist(a['via_mm'], b['via_mm']) < .508+.16: return False
    for s in a['segments']:
        if ns['pt_seg'](b['via_mm'], (s['a'], s['b'])) < .254+s['width_mm']/2+.16: return False
    for s in b['segments']:
        if ns['pt_seg'](a['via_mm'], (s['a'], s['b'])) < .254+s['width_mm']/2+.16: return False
    for x in a['segments']:
        for y in b['segments']:
            if x['layer'] == y['layer'] and ns['seg_seg']((x['a'], x['b']), (y['a'], y['b'])) < (x['width_mm']+y['width_mm'])/2+.12: return False
    return True

def solve(domains, chosen):
    if not domains: return chosen
    net = min(domains, key=lambda n: len(domains[n]))
    rest = {n: opts for n, opts in domains.items() if n != net}
    for i in domains[net]:
        narrowed = {n: [j for j in opts if compatible(min(i, j), max(i, j))] for n, opts in rest.items()}
        if any(not opts for opts in narrowed.values()): continue
        answer = solve(narrowed, chosen+[i])
        if answer is not None: return answer
    return None
print('Legal options per net:', {n: len(v) for n, v in candidates.items()}, flush=True)
chosen = None if failed else solve({n: [x['candidate_id'] for x in v] for n, v in candidates.items()}, [])
plan = [by_id[i] for i in chosen] if chosen is not None else []
if not plan and not failed: failed = [{'reason': 'No joint assignment from the generated legal candidates'}]
print('Compatibility checks:', compatible.cache_info(), flush=True)

# Identify only the old ordinary signal copper that the coupled escape plan replaces.
delete_lines, delete_vias = set(), set()
for s in plan:
    via = tuple(s['via_mm'])
    for old in allworld:
        if old.label in owned or old.net not in scope or old.kind not in ['track', 'via']:
            continue
        if old.kind == 'via':
            if math.dist(via, old.pt) < .3048/2+(old.hole or .305)/2+.30:
                delete_vias.add(old.label)
            if old.net != s['net']:
                if math.dist(via, old.pt)-.254-old.r < .16:
                    delete_vias.add(old.label)
                for trace in s['segments']:
                    if ns['pt_seg'](old.pt, (trace['a'], trace['b']))-trace['width_mm']/2-old.r < .16:
                        delete_vias.add(old.label)
        elif old.net != s['net']:
            if ns['pt_seg'](via, old.seg)-.254-old.r < .16:
                delete_lines.add(old.label)
            for trace in s['segments']:
                if trace['layer'] in old.layers and ns['seg_seg']((trace['a'], trace['b']), old.seg)-trace['width_mm']/2-old.r < .12:
                    delete_lines.add(old.label)

report = {'baseline': '05_rework_after_CC_snapshot.json', 'plan': plan, 'failed': failed,
          'delete_lines': sorted(delete_lines), 'delete_vias': sorted(delete_vias),
          'method': 'Both-layer joint planning; .508/.3048 mm vias, .127 mm short package escapes, .254 mm coarse-grid exit terminals. Existing power/GND, pads and fixed hardware retained.'}
(root / '05_rework_exit_field_plan.json').write_text(json.dumps(report, indent=2), encoding='utf-8')
print(json.dumps({'planned': len(plan), 'failed': failed,
                  'old_signal_lines_replaced': len(delete_lines), 'old_signal_vias_replaced': len(delete_vias)}))

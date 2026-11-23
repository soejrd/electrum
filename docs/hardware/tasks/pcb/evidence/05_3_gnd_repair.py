"""Plan phase-5.3 GND stitch repairs from the current board snapshot.

For every GND pad that native DRC reports disconnected, find a legal via site
within a small window beside the pad and connect it with a short GND track.
Checks hole/clearance/edge rules against all existing copper before emitting
a plan. Local analysis only; performs no edits.
"""
import json
import math
import os
from importlib import util

HERE = os.path.dirname(__file__)
SNAP = os.path.join(HERE, '05_3_current_snapshot.json')
DRC = os.path.join(HERE, '05_3_current_drc.json')
REPORT = os.path.join(HERE, '05_3_gnd_repair_plan.json')

# Load the 5.2 repair library with our snapshot patched in.
lib_path = os.path.join(HERE, '05_2_repair_lib.py')
src = open(lib_path, encoding='utf-8').read()
src = src.replace(
    "live = json.loads((root / '05_2_postcleanup_snapshot.json').read_text(encoding='utf-8-sig'))",
    "live = json.loads((root / '05_3_current_snapshot.json').read_text(encoding='utf-8-sig'))",
)
ns = {'__file__': lib_path, '__name__': 'repairlib'}
exec(compile(src, lib_path, 'exec'), ns)

Shape = ns['Shape']
build_world = ns['build_world']
clear_at = ns['clear_at']
clear_track = ns['clear_track']
violations = ns['violations']
pad_box = ns['pad_box']

live = json.load(open(SNAP, encoding='utf-8'))
drc = json.load(open(DRC, encoding='utf-8'))

gnd_ids = []
for cat in drc:
    if cat.get('name') != 'Connection Error':
        continue
    for group in cat.get('list', []):
        if group.get('name') != 'GND':
            continue
        for item in group.get('list', []):
            gnd_ids.extend(item.get('objs', []))
            err = (item.get('explanation') or {}).get('errData') or {}
            if err.get('obj1'):
                gnd_ids.append(err['obj1'])
gnd_ids = sorted(set(gnd_ids))

pads = {}
for c in live['components']:
    for p in c['pads']:
        pads[p['id']] = (c['designator'], p)

base_world = build_world()
plan = []
skipped = []

for pid in gnd_ids:
    if pid not in pads:
        skipped.append({'id': pid, 'reason': 'pad not in snapshot'})
        continue
    des, p = pads[pid]
    box = pad_box(p)
    cx, cy = (box[0] + box[2]) / 2, (box[1] + box[3]) / 2
    half = max(box[2] - box[0], box[3] - box[1]) / 2
    best = None
    for step in range(6, 31):
        radius = step * 0.1
        for k in range(32):
            ang = 2 * math.pi * k / 32
            vx, vy = cx + radius * math.cos(ang), cy + radius * math.sin(ang)
            ok, _ = clear_at(base_world, (vx, vy), 'GND', r=.305)
            if not ok:
                continue
            ok2, _ = clear_track(base_world, (cx, cy), (vx, vy), 1, 0.254, 'GND')
            if not ok2:
                continue
            cost = radius
            if best is None or cost < best[0]:
                best = (cost, (vx, vy))
        if best is not None and radius > best[0] + 0.4:
            break
    if best is None:
        skipped.append({'id': pid, 'designator': des, 'pad': p['n'], 'reason': 'no legal via site'})
        continue
    cost, site = best
    plan.append({
        'id': pid, 'designator': des, 'pad': p['n'],
        'pad_center_mm': [round(cx, 3), round(cy, 3)],
        'via_mm': [round(site[0], 3), round(site[1], 3)],
        'length_mm': round(cost, 3),
    })

final_world = build_world(
    extra_vias=[{'net': 'GND', 'x': it['via_mm'][0], 'y': it['via_mm'][1]} for it in plan],
    extra_tracks=[{'net': 'GND', 'layer': 1, 'a': tuple(it['pad_center_mm']), 'b': tuple(it['via_mm']), 'width': 0.254} for it in plan],
)
bad = violations(final_world)

report = {
    'gnd_disconnected_pads': len(gnd_ids),
    'planned': len(plan),
    'skipped': skipped,
    'violation_count': len(bad),
    'violations': bad[:60],
    'plan': plan,
}
json.dump(report, open(REPORT, 'w', encoding='utf-8'), indent=2)
print(json.dumps({k: report[k] for k in ('gnd_disconnected_pads', 'planned', 'violation_count')}))

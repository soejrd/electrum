"""Design, verify and emit the focused local phase-5.2 repairs.

Emits 05_2_local_repairs.js (guarded execute_js) and 05_2_local_repair_plan.json.
Local analysis only; performs no edits.
"""
import json
import math
from pathlib import Path

import importlib.util

spec = importlib.util.spec_from_file_location('lib', Path(__file__).parent / '05_2_repair_lib.py')
lib = importlib.util.module_from_spec(spec)
spec.loader.exec_module(lib)

root = Path(__file__).parent
mm = .0254
DRC_MM = .254
live = lib.live

MOVES = {'R28': (24.0 - 20.5, 91.0 - 89.0), 'C56': (23.6 - 22.0, 84.2 - 85.0)}

vias = [
    {'net': 'PWR_IN', 'x': 20.2641, 'y': 88.9, 'why': 'eFuse IN pad-end escape, bottom trunk entry'},
    {'net': '5V_MAIN', 'x': 21.9, 'y': 85.15, 'why': 'eFuse OUT pad-end escape, pair A'},
    {'net': '5V_MAIN', 'x': 22.2, 'y': 85.15, 'why': 'eFuse OUT pad-end escape, pair B'},
]
tracks = [
    {'net': 'PWR_IN', 'layer': 1, 'width': .254, 'a': (20.2641, 87.0), 'b': (20.2641, 88.9),
     'why': 'U2 pad 5 (IN) escape to via'},
    {'net': 'PWR_IN', 'layer': 2, 'width': 1.0, 'a': (20.2641, 88.9), 'b': (18.5, 86.8),
     'why': 'bottom trunk from eFuse IN via to existing PWR_IN body (C54 pad 1 / via)'},
    {'net': '5V_MAIN', 'layer': 1, 'width': .254, 'a': (20.7645, 87.0), 'b': (20.7645, 85.15),
     'why': 'U2 pad 6 (OUT) escape to via pair'},
    {'net': '5V_MAIN', 'layer': 1, 'width': .254, 'a': (20.7645, 85.15), 'b': (22.2, 85.15),
     'why': 'U2 pad 6 escape to via pair B'},
    {'net': '5V_MAIN', 'layer': 2, 'width': 1.0, 'a': (21.9, 85.15), 'b': (22.2, 85.15),
     'why': 'bottom link across the eFuse OUT via pair'},
    {'net': '5V_MAIN', 'layer': 2, 'width': 1.0, 'a': (22.2, 85.15), 'b': (23.3, 87.0),
     'why': 'bottom trunk from eFuse OUT vias to C55 pad 1 / 5V_MAIN trunk'},
    {'net': 'EFUSE_DVDT', 'layer': 1, 'width': .254, 'a': (21.4147, 86.1009), 'b': (21.4147, 86.6),
     'why': 'dVdt rebuild from U2 pad 7'},
    {'net': 'EFUSE_DVDT', 'layer': 1, 'width': .254, 'a': (21.4147, 86.6), 'b': (23.2, 86.6),
     'why': 'dVdt rebuild over the 5V_M flag pad'},
    {'net': 'EFUSE_DVDT', 'layer': 1, 'width': .254, 'a': (23.2, 86.6), 'b': (23.2, 84.2011),
     'why': 'dVdt rebuild down to the relocated C56'},
    {'net': 'EFUSE_DVDT', 'layer': 1, 'width': .254, 'a': (23.2, 84.2011), 'b': (22.9004, 84.2011),
     'why': 'dVdt rebuild into C56 pad 1'},
]

world = lib.build_world(moves=MOVES, extra_vias=vias, extra_tracks=tracks)

# --- U7 supply: nearest same-net copper for each open supply pad -------------
GND_ORPHAN_VIAS = {(101.55, 52.72): 'e389', (101.55, 59.67): 'e390', (111.94, 77.14): 'e397'}

# Authoritative open-object list, from the native DRC report.
gnd_opens = []
for category in live['drc']:
    if category['name'] != 'Connection Error':
        continue
    for group in category['list']:
        if group['name'] != 'GND':
            continue
        for item in group['list']:
            gnd_opens.append({'obj': item['obj1']['suffix'], 'type': item['obj1']['typeName'],
                              'x': item['pos']['x'] * DRC_MM, 'y': item['pos']['y'] * DRC_MM})


def gnd_pad_near(x, y, tol=1.2):
    best = (1e9, None, None)
    for c in live['components']:
        for p in c['pads']:
            if p['net'] != 'GND':
                continue
            d = math.dist((x, y), (p['x'] * mm, p['y'] * mm))
            if d < best[0]:
                best = (d, p, c)
    return best if best[0] <= tol else (None, None, None)


def pad_of(label):
    d, n = label.rsplit('_', 1)
    for c in live['components']:
        if c['designator'] == d:
            for p in c['pads']:
                if str(p['n']) == n:
                    return p, c
    return None, None


def centre(p):
    return (p['x'] * mm, p['y'] * mm)


def nearest_same_net(shapes, pt, net, exclude_labels=()):
    best = (1e9, None)
    for s in shapes:
        if s.net != net or s.label in exclude_labels or s.label.startswith('PLAN'):
            continue
        if s.kind == 'pad':
            d = lib.pt_box(pt, s.box)
        elif s.kind == 'track':
            d = lib.pt_seg(pt, s.seg)
        else:
            d = math.dist(pt, s.pt)
        if d < best[0]:
            best = (d, s)
    return best


gnd_added_vias, gnd_added_tracks, failures, notes = [], [], [], []


def add_via_and_track(net, pad_pt, pad_box, tag, width=.3):
    """Place a stitching via beside a pad and connect it."""
    half = math.hypot(pad_box[2] - pad_box[0], pad_box[3] - pad_box[1]) / 2
    for radius in [round(half + .16 + i * .05, 3) for i in range(26)]:
        for angle in range(0, 360, 5):
            a = math.radians(angle)
            pt = (round(pad_pt[0] + radius * math.cos(a), 4), round(pad_pt[1] + radius * math.sin(a), 4))
            ok, why = lib.clear_at(world, pt, net)
            if not ok:
                continue
            seg_ok, why2 = lib.clear_track(world, pad_pt, pt, 1, width, net)
            if not seg_ok:
                continue
            gnd_added_vias.append({'net': net, 'x': pt[0], 'y': pt[1], 'why': tag})
            gnd_added_tracks.append({'net': net, 'layer': 1, 'width': width, 'a': pad_pt, 'b': pt,
                                     'why': tag + ' stitch'})
            return True, f'via at {pt} r={radius}'
    return False, 'no clear via site'


# GND stitching for the open pads
for o in gnd_opens:
    if o['type'] == 'Via':
        continue
    dist, p, c = gnd_pad_near(o['x'], o['y'])
    if p is None:
        failures.append({'object': o['obj'], 'reason': 'no GND pad within 1.2 mm of the reported position'})
        continue
    if p['layer'] == 12:
        notes.append({'object': o['obj'], 'note': 'through-hole GND pad, no stitch needed/attempted'})
        continue
    label = f"{c['designator']}_{p['n']}"
    pt = (p['x'] * mm, p['y'] * mm)
    box = lib.pad_box(p)
    ok, why = add_via_and_track('GND', pt, box, f'return stitch for {o["obj"]} ({label})')
    if not ok:
        failures.append({'object': o['obj'], 'reason': why})
    else:
        notes.append({'object': o['obj'], 'note': f'{label}: {why}'})

# GND orphan vias: short track to the nearest pour-connected GND pad or via
for (vx, vy), tag in GND_ORPHAN_VIAS.items():
    best = (1e9, None)
    for s in world:
        if s.net != 'GND' or s.label.startswith('PLAN'):
            continue
        if s.kind == 'pad':
            lbl = s.label
            d = lib.pt_box((vx, vy), s.box)
        elif s.kind == 'track':
            d = lib.pt_seg((vx, vy), s.seg)
        else:
            continue
        if d < best[0]:
            best = (d, s)
    if best[1] is None:
        failures.append({'object': tag, 'reason': 'no same-net neighbour'})
        continue
    target = best[1]
    tpt = ((target.box[0] + target.box[2]) / 2, (target.box[1] + target.box[3]) / 2) if target.kind == 'pad' else target.seg[0]
    ok, why = lib.clear_track(world, (vx, vy), tpt, 1, .3, 'GND')
    if ok:
        gnd_added_tracks.append({'net': 'GND', 'layer': 1, 'width': .3, 'a': (vx, vy), 'b': tpt,
                                 'why': f'{tag} return tie to {target.label}'})
        notes.append({'object': tag, 'note': f'tied to {target.label} at {best[0]:.2f} mm'})
    else:
        failures.append({'object': tag, 'reason': f'track to {target.label}: {why}'})

# --- U7 supply pads ---------------------------------------------------------
u7_local = []
for label in ['U7_6', 'U7_14']:
    p, c = pad_of(label)
    pt = centre(p)
    box = lib.pad_box(p)
    dist, target = nearest_same_net(world, pt, '5V_MAIN', exclude_labels=(label,))
    u7_local.append({'pad': label, 'centre': [round(v, 3) for v in pt],
                     'nearest_5V_MAIN': None if target is None else target.label,
                     'distance_mm': round(dist, 3)})
    notes.append({'object': label, 'note': f'nearest 5V_MAIN {target.label} at {dist:.2f} mm'})

plan = {'moves': MOVES, 'vias': vias, 'tracks': tracks,
        'gnd_stitch_vias': gnd_added_vias, 'gnd_stitch_tracks': gnd_added_tracks,
        'u7_supply': u7_local, 'failures': failures, 'notes': notes,
        'clearance_model': {'copper_mm': lib.CL, 'track_mm': lib.CL_TRACK, 'hole_mm': lib.HOLE,
                            'native_limits': {'trackTrack': .102, 'trackPad': .152, 'trackVia': .152,
                                              'trackCopper': .254, 'trackHole': .176}}}

all_vias = vias + gnd_added_vias
all_tracks = tracks + gnd_added_tracks
world2 = lib.build_world(moves=MOVES, extra_vias=all_vias, extra_tracks=all_tracks)
bad = lib.violations(world2)
plan['verified_violations'] = bad
plan['counts'] = {'moves': len(MOVES), 'vias': len(all_vias), 'tracks': len(all_tracks),
                  'gnd_stitch_vias': len(gnd_added_vias), 'gnd_stitch_tracks': len(gnd_added_tracks)}
(root / '05_2_local_repair_plan.json').write_text(json.dumps(plan, indent=2) + '\n', encoding='utf-8')
print(json.dumps({'counts': plan['counts'], 'failures': failures, 'violations': bad[:12],
                  'violation_count': len(bad), 'u7_supply': u7_local}, indent=1))

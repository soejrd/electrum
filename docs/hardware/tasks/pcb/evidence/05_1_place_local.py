"""Provisional native-coordinate placement using CAD bodies and actual live pads.

Read-only local calculation. Outputs must be reviewed before any CAD application.
"""
import csv
import json
import math
import re
from collections import defaultdict
from pathlib import Path
from PIL import Image, ImageDraw

root = Path(__file__).parent
read = lambda name: json.loads((root / name).read_text(encoding='utf-8-sig'))
reference_name = '05_1_native_reference_with_owner_led.json' if (root / '05_1_native_reference_with_owner_led.json').exists() else '05_1_live_native_geometry.json'
live = {c['designator']: c for c in read(reference_name)['result']}
footprints = read('05_1_resolved_geometry.json')
footprints.update(read('05_1_actual_floorplan.js.footprints.json'))
fixed = set((root / '05_1_fixed_list.txt').read_text().strip().split(','))
if (root / '05_1_owner_led_position.json').exists():
    fixed.add('D50')
proposal = read('05_1_floorplan_positions.json')
proposal.update({
    'U3': {'x': 109.5, 'y': 55, 'rot': 0},
    'U2': {'x': 20.5, 'y': 87, 'rot': 0},
    'U6': {'x': 32.5, 'y': 88, 'rot': 0},
    'U4': {'x': 110, 'y': 66, 'rot': 0},
    'U7': {'x': 43, 'y': 84, 'rot': 0},
    'U8': {'x': 110, 'y': 84.5, 'rot': 0},
    'C73': {'x': 5.5, 'y': 30.5, 'rot': 0},
    'J2': {'x': 81, 'y': 84, 'rot': 0},
    'Q1': {'x': 117.5, 'y': 87.5, 'rot': 0},
})
poses = {n: {'x': c['x'] * .0254, 'y': c['y'] * .0254, 'rot': c['rotation']} for n, c in live.items() if n in fixed}
local = {}
for n, c in live.items():
    angle = math.radians(c['rotation'])
    co, si = math.cos(angle), math.sin(angle)
    pads = []
    for p in c['pads']:
        dx, dy = (p['x'] - c['x']) * .0254, (p['y'] - c['y']) * .0254
        item = {**p, 'lx': dx * co + dy * si, 'ly': -dx * si + dy * co, 'angle': p['rotation'] - c['rotation']}
        if p['shape'][0] == 'POLYGON':
            path = p['shape'][1]
            assert all(isinstance(v, (int, float)) or v == 'L' for v in path)
            values = [v for v in path if isinstance(v, (int, float))]
            assert len(values) % 2 == 0
            polygon = []
            for x, y in zip(values[::2], values[1::2]):
                px, py = (x - c['x']) * .0254, (y - c['y']) * .0254
                polygon.append((px * co + py * si, -px * si + py * co))
            item['polygon'] = polygon
        pads.append(item)
    local[n] = pads

def rotate(x, y, degrees):
    angle = math.radians(degrees)
    return (x * math.cos(angle) - y * math.sin(angle), x * math.sin(angle) + y * math.cos(angle))

def pad_point(n, number, pose):
    p = next(p for p in local[n] if p['pad'] == str(number))
    dx, dy = rotate(p['lx'], p['ly'], pose['rot'])
    return pose['x'] + dx, pose['y'] + dy

def body_areas(n):
    f = footprints[n]
    if n == 'OLED1':
        circles = [g for g in f['graphics'] if g['kind'] == 'circle' and g['layer'] == 'document' and .7 < g['radius'] < .8]
        return [(g['x'] - 3, g['y'] - 3, g['x'] + 3, g['y'] + 3) for g in circles]
    if n == 'J2':
        return []  # Owner-selected pins only; housing is not fitted.
    graphics = [g for g in f.get('graphics', []) if g['layer'] == 'body']
    areas = []
    for g in graphics:
        if g['kind'] == 'circle':
            areas.append((g['x'] - g['radius'], g['y'] - g['radius'], g['x'] + g['radius'], g['y'] + g['radius']))
        elif g['kind'] == 'path' and g.get('points'):
            xs, ys = [p['x'] for p in g['points']], [p['y'] for p in g['points']]
            areas.append((min(xs), min(ys), max(xs), max(ys)))
    if not areas and f.get('bodyBox'):
        b = f['bodyBox']
        areas.append((b['left'], b['top'], b['right'], b['bottom']))
    return areas

areas = {n: body_areas(n) for n in live}

def boxes(n, pose, via=True):
    result = []
    offset = footprints[n].get('sourceOriginOffset', {'x': 0, 'y': 0})
    for left, top, right, bottom in areas[n]:
        points = [rotate(offset['x'] - x, y - offset['y'], pose['rot']) for x, y in [(left, top), (right, top), (right, bottom), (left, bottom)]]
        xs, ys = [p[0] + pose['x'] for p in points], [p[1] + pose['y'] for p in points]
        result.append((min(xs), min(ys), max(xs), max(ys), 'body'))
    for p in local[n]:
        x, y = pad_point(n, p['pad'], pose)
        shape = p['shape']
        if shape[0] == 'POLYGON':
            points = [rotate(x, y, pose['rot']) for x, y in p['polygon']]
            xs = [x + pose['x'] for x, y in points]
            ys = [y + pose['y'] for x, y in points]
            result.append((min(xs), min(ys), max(xs), max(ys), 'pad'))
            continue
        assert shape[0] in ('RECT', 'OVAL', 'ELLIPSE'), (n, shape)
        width, height = shape[1] * .0254, shape[2] * .0254
        a = math.radians(pose['rot'] + p['angle'])
        half_x = (abs(math.cos(a)) * width + abs(math.sin(a)) * height) / 2
        half_y = (abs(math.sin(a)) * width + abs(math.cos(a)) * height) / 2
        result.append((x - half_x, y - half_y, x + half_x, y + half_y, 'pad'))
    if via and n.startswith('C') and n not in fixed and len(local[n]) == 2 and all(p['layer'] == 1 for p in local[n]):
        ground = [p for p in local[n] if p.get('net') == 'GND']
        if len(ground) == 1:
            g = ground[0]
            other = next(p for p in local[n] if p is not g)
            gx, gy = pad_point(n, g['pad'], pose)
            px, py = pad_point(n, other['pad'], pose)
            length = math.hypot(gx - px, gy - py)
            vx, vy = gx + (gx - px) / length, gy + (gy - py) / length
            result.append((vx - .5, vy - .5, vx + .5, vy + .5, 'via_reserve'))
    return result

index = defaultdict(list)
obstacles = []

def cells(box, margin=.36):
    return [(x, y) for x in range(math.floor((box[0] - margin) / 5), math.floor((box[2] + margin) / 5) + 1)
            for y in range(math.floor((box[1] - margin) / 5), math.floor((box[3] + margin) / 5) + 1)]

def add(n, pose):
    occupied = boxes(n, pose)
    if n == 'U3':
        pads = [b for b in occupied if b[4] == 'pad']
        # Keep movable support outside a 0.8 mm ring around the lead field.
        # This is reserved fan-out space, not a fabricated route or copper keepout.
        occupied.append((min(b[0] for b in pads) - .8, min(b[1] for b in pads) - .8,
                         max(b[2] for b in pads) + .8, max(b[3] for b in pads) + .8, 'escape_reserve'))
    for box in occupied:
        entry = (n, box)
        obstacles.append(entry)
        for cell in cells(box):
            index[cell].append(entry)

def overlap(a, b, gap):
    return a[0] < b[2] + gap - 1e-7 and a[2] > b[0] - gap + 1e-7 and a[1] < b[3] + gap - 1e-7 and a[3] > b[1] - gap + 1e-7

def legal(n, pose):
    for box in boxes(n, pose):
        if box[0] < .3 or box[1] < .3 or box[2] > 207.7 or box[3] > 102.7:
            return False
        seen = set()
        for cell in cells(box):
            for owner, other in index[cell]:
                key = (owner, other)
                if key in seen:
                    continue
                seen.add(key)
                gap = .152 if box[4] == other[4] == 'pad' else .25 if 'pad' in (box[4], other[4]) else .35
                if overlap(box, other, gap):
                    return False
    return True

for n, pose in poses.items():
    add(n, pose)

# Preserve an empty service approach at the Seed's USB/recovery end.
# This is a provisional access reserve, not proof of the actual cable/plug fit.
service_box = (80.5, 60, 94.25, 78.5, 'service_reserve')
obstacles.append(('Seed_service', service_box))
for cell in cells(service_box):
    index[cell].append(('Seed_service', service_box))

text = (root / '05_1_actual_floorplan.js').read_text(encoding='utf-8-sig')
pattern = r'veryNear\(pin\("([^"]+)",\s*(?:"([^"]+)"|(\d+))\),\s*pin\("([^"]+)",\s*(?:"([^"]+)"|(\d+))\),\s*"([^"]+)"'
relations = defaultdict(list)
for n, a, b, owner, c, d, priority in re.findall(pattern, text):
    relations[n].append((a or b, owner, c or d, {'low': .3, 'normal': 1, 'high': 3, 'critical': 8}[priority]))

def targets(n):
    local_owners = {
        'C27': [('1', 'U3', '8', 8)],
        'R48': [('1', 'U8', '4', 8)],
        'R51': [('2', 'Q1', '1', 8)],
        'R42': [('2', 'D50', '1', 8)],
        'D49': [('1', 'J1', 'A6', 12), ('3', 'J1', 'A7', 12), ('5', 'J1', 'A4B9', .5)],
        'RX': [('1', 'U3', '19', 3)],
        'TX': [('1', 'U3', '20', 3)],
        '3V3_P': [('1', 'U3', '8', 3)],
        'GND': [('1', 'U3', '9', 1)],
        'GND1': [('1', 'U3', '9', 1)],
        'GND2': [('1', 'U7', '15', 1)],
        'GND3': [('1', 'J1', 'A1B12', 1)],
        'GND4': [('1', 'LED_END', '1', 1)],
        'GND5': [('1', 'CN5', '5', 1)],
        'GND6': [('1', 'U5', '40', 1)],
        'GND7': [('1', 'SW29', '2', 1)],
    }
    if n in local_owners:
        return local_owners[n]
    found = [(p, owner, q, w) for p, owner, q, w in relations[n] if owner in poses]
    if found:
        return found
    # Place pull-ups and reservoirs at their receiving IC pin, ignoring shared rails.
    for p in local[n]:
        if not p.get('net') or p['net'] in ('GND', '5V_MAIN', 'PWR_IN', 'VBUS_PORT', '3V3_PANEL', '3V3_SEED'):
            continue
        for owner in ('U3', 'U7', 'U8', 'U2', 'U6', 'U4', 'U1', 'Q1', 'U5', 'J1'):
            if owner in poses:
                for q in local[owner]:
                    if q.get('net') == p['net']:
                        found.append((p['pad'], owner, q['pad'], 2))
    if n in ('C28', 'C30'):
        found.append(('1', 'U3', '8' if n == 'C28' else '7', 3))
    return found

order = ['U3', 'U2', 'U6', 'U4', 'U7', 'U8', 'U1', 'Q1', 'C73', 'J2']
order += ['C27', 'C29', 'C31', 'C33', 'C54', 'C55', 'C56', 'C57', 'C58', 'C59', 'C71', 'C70', 'C68', 'C67', 'C69', 'C63', 'C64', 'C65', 'C66', 'C72', 'C50', 'C60', 'C61', 'C62', 'C32', 'C28', 'C30']
order += ['D46', 'D47', 'D48', 'D49', 'D51', 'D52', 'D54', 'D55', 'D56', 'D57']
order += ['R19', 'R28', 'R29', 'R30', 'R31', 'R32', 'R45', 'R46', 'R20', 'R43', 'R44', 'R47', 'R48', 'R49', 'R50', 'R51', 'R52', 'R1', 'R2']
order += [f'C{i}' for i in range(1, 27)]
order += [n for n in live if n.startswith('R') and n not in fixed and n not in order]
order += [n for n in live if n not in fixed and n not in order]
assert len(order) == len(set(order)) == 277 - len(fixed)
offsets = sorted([(dx / 2, dy / 2) for dx in range(-32, 33) for dy in range(-32, 33)], key=lambda p: p[0] ** 2 + p[1] ** 2)
failures = []
for n in order:
    seed = proposal[n]
    refs = [] if n in ('U3', 'U2', 'U6', 'U4', 'U7', 'U8', 'U1', 'Q1', 'C73', 'J2') else targets(n)
    best = None
    for angle in (seed['rot'], (seed['rot'] + 90) % 360, (seed['rot'] + 180) % 360, (seed['rot'] + 270) % 360):
        anchors = []
        for p, owner, q, weight in refs:
            tx, ty = pad_point(owner, q, poses[owner])
            dx, dy = pad_point(n, p, {'x': 0, 'y': 0, 'rot': angle})
            anchors.append((tx - dx, ty - dy, weight))
        if anchors:
            total = sum(w for _, _, w in anchors)
            cx = sum(x * w for x, _, w in anchors) / total
            cy = sum(y * w for _, y, w in anchors) / total
        else:
            cx, cy = seed['x'], seed['y']
        cx, cy = round(cx * 2) / 2, round(cy * 2) / 2
        for dx, dy in offsets:
            distance = dx * dx + dy * dy
            if best and distance > best[0] + 4:
                break
            pose = {'x': cx + dx, 'y': cy + dy, 'rot': angle}
            if not legal(n, pose):
                continue
            score = distance + (0 if angle == seed['rot'] else .15)
            if refs:
                score += sum(w * math.dist(pad_point(n, p, pose), pad_point(owner, q, poses[owner])) ** 2 for p, owner, q, w in refs) / sum(w for _, _, _, w in refs)
            if best is None or score < best[0]:
                best = score, pose
    if not best:
        failures.append(n)
        continue
    poses[n] = best[1]
    add(n, best[1])
    print(n, best[1], flush=True)

distances = []
for n in order:
    if n not in poses:
        continue
    for p, owner, q, w in targets(n):
        distances.append({'component': n, 'pad': p, 'owner': owner, 'owner_pad': q, 'distance_mm': math.dist(pad_point(n, p, poses[n]), pad_point(owner, q, poses[owner]))})
result = {'coordinate_frame': 'native PCB mm, positive Y upward', 'poses': poses, 'placed': len(poses), 'failures': failures,
          'fixed': sorted(fixed), 'ground_via_reservations': True, 'cad_edits_performed_by_generator': False,
          'live_application_record': '05_1_final_checks.json',
          'u3_candidate': 'central transition; native 109.5,55 mm starting region', 'pad_distances': distances}
(root / '05_1_local_candidate.json').write_text(json.dumps(result, indent=2) + '\n')
image = Image.new('RGB', (2120, 1110), '#101720')
draw = ImageDraw.Draw(image)
point = lambda x, y: (20 + x * 10, 1050 - y * 10)
draw.rectangle([point(0, 103), point(208, 0)], outline='#cf83ee', width=2)
for n, pose in poses.items():
    for box in boxes(n, pose):
        color = '#506477' if n in fixed else '#be8a41'
        if box[4] == 'pad':
            color = '#d0b884'
        elif box[4] == 'via_reserve':
            color = '#366c56'
        draw.rectangle([point(box[0], box[3]), point(box[2], box[1])], outline=color, width=1)
    draw.text(point(pose['x'] + .5, pose['y'] - .7), n, fill='#96bdde' if n in fixed else '#fff2c9')
draw.text((20, 1070), 'PHASE 5.1 FLOORPLAN MODEL — CAD body/pad boxes and green ground-via reservations; owner 30 mm height assumption; application verified separately', fill='white')
image.save(root / '05_1_local_candidate.png')
print(json.dumps({'placed': len(poses), 'failures': failures, 'largest_support_distances': sorted(distances, key=lambda d: -d['distance_mm'])[:12]}))

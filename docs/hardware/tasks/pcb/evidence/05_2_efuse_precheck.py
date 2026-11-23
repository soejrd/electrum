"""Answer the geometry questions the prepared eFuse script depends on.

Local snapshot analysis only; performs no edits.
"""
import json
import math
from pathlib import Path

root = Path(__file__).parent
live = json.loads((root / '05_2_postcleanup_snapshot.json').read_text(encoding='utf-8-sig'))
mm = .0254
components = {c['designator']: c for c in live['components']}


def pad_boxes(designator):
    out = []
    for p in components[designator]['pads']:
        shape = p['shape']
        x, y = p['x'] * mm, p['y'] * mm
        if shape[0] == 'POLYGON':
            nums = [v * mm for v in shape[1] if isinstance(v, (int, float))]
            xs, ys = nums[::2], nums[1::2]
            box = (min(xs), min(ys), max(xs), max(ys))
        else:
            w, h = shape[1] * mm, shape[2] * mm
            if round(p['rot']) % 180:
                w, h = h, w
            box = (x - w / 2, y - h / 2, x + w / 2, y + h / 2)
        out.append({'n': p['n'], 'net': p['net'], 'box': [round(v, 4) for v in box],
                    'center': [round(x, 4), round(y, 4)]})
    return out


def near_point(x, y, radius=.7):
    hits = []
    for d, c in components.items():
        for p in pad_boxes(d):
            px, py = p['center']
            if math.dist((x, y), (px, py)) <= radius:
                hits.append(f'PAD {d}.{p["n"]} net={p["net"] or "<none>"} center={p["center"]}')
        cx, cy = c['x'] * mm, c['y'] * mm
        if math.dist((x, y), (cx, cy)) <= radius:
            hits.append(f'BODY {d} center={[round(cx, 4), round(cy, 4)]}')
    for v in live['vias']:
        vx, vy = v['x'] * mm, v['y'] * mm
        if math.dist((x, y), (vx, vy)) <= radius:
            hits.append(f'VIA {v["id"]} net={v["net"]} at={[round(vx, 4), round(vy, 4)]} d={round(v["diameter"] * mm, 4)}')
    for t in live['tracks']:
        for px, py in ((t['x1'] * mm, t['y1'] * mm), (t['x2'] * mm, t['y2'] * mm)):
            if math.dist((x, y), (px, py)) <= radius:
                hits.append(f'TRACK-END {t["id"]} net={t["net"]} l={t["layer"]} w={round(t["width"] * mm, 4)} at={[round(px, 4), round(py, 4)]}')
                break
    return hits


targets = {
    'PWR_IN_bottom_far_end': (10.541, 96.7058),
    'PWR_IN_bottom_corner': (15.5592, 96.7058),
    'PWR_IN_bottom_top': (20.265, 92),
    'PWR_IN_via_a': (20.265, 88.8),
    'PWR_IN_via_b': (20.9, 88.8),
    '5V_MAIN_via_a': (20.875, 85.33),
    '5V_MAIN_via_b': (21.51, 85.33),
    '5V_MAIN_bottom_corner': (22.545, 87),
    '5V_MAIN_bottom_end': (23.3, 87),
}

bottom_region = [{'id': t['id'], 'net': t['net'], 'w': round(t['width'] * mm, 4),
                  'a': [round(t['x1'] * mm, 3), round(t['y1'] * mm, 3)],
                  'b': [round(t['x2'] * mm, 3), round(t['y2'] * mm, 3)]}
                 for t in live['tracks'] if t['layer'] == 2 and 8 <= t['x1'] * mm <= 34 and 78 <= t['y1'] * mm <= 102]

power_vias = [{'net': v['net'], 'x': round(v['x'] * mm, 3), 'y': round(v['y'] * mm, 3),
               'id': v['id']} for v in live['vias'] if v['net'] in ('PWR_IN', '5V_MAIN')]

gnd_opens = []
for category in live['drc']:
    if category['name'] != 'Connection Error':
        continue
    for group in category['list']:
        if group['name'] == 'GND':
            gnd_opens = [item['obj1']['suffix'] for item in group['list']]

report = {
    'nearest_objects': {k: near_point(*v) for k, v in targets.items()},
    'C55_pads': pad_boxes('C55'), 'C53_pads': pad_boxes('C53'), 'C54_pads': pad_boxes('C54'),
    'R29_pads': pad_boxes('R29'), 'R30_pads': pad_boxes('R30'), 'R31_pads': pad_boxes('R31'),
    'R32_pads': pad_boxes('R32'), 'U6_pads': pad_boxes('U6'),
    'flag_components': {d: pad_boxes(d) for d in components if d in ('5V_M', 'EFUSE_EN')},
    'power_vias': power_vias,
    'bottom_tracks_in_window': bottom_region,
    'gnd_open_suffixes': gnd_opens,
}
(root / '05_2_efuse_precheck.json').write_text(json.dumps(report, indent=2) + '\n', encoding='utf-8')
print(json.dumps({k: report[k] for k in ['nearest_objects', 'C55_pads', 'flag_components',
                                         'power_vias', 'gnd_open_suffixes']}, ensure_ascii=True, indent=1))
print('bottom tracks in window:', len(bottom_region))

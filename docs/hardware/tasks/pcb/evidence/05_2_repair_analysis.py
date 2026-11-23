"""Inspect the live revision's local geometry around the eFuse and U7.

Reads the post-cleanup snapshot only; performs no edits.
"""
import json
from pathlib import Path

root = Path(__file__).parent
live = json.loads((root / '05_2_postcleanup_snapshot.json').read_text(encoding='utf-8-sig'))
mm = .0254
components = {c['designator']: c for c in live['components']}


def pads(designator):
    out = []
    for p in components[designator]['pads']:
        shape = p['shape']
        if shape[0] == 'POLYGON':
            nums = [v * mm for v in shape[1] if isinstance(v, (int, float))]
            xs, ys = nums[::2], nums[1::2]
            w, h = max(xs) - min(xs), max(ys) - min(ys)
        else:
            w, h = shape[1] * mm, shape[2] * mm
            if round(p['rot']) % 180:
                w, h = h, w
        out.append({'n': p['n'], 'net': p['net'], 'x': round(p['x'] * mm, 4), 'y': round(p['y'] * mm, 4),
                    'w': round(w, 4), 'h': round(h, 4), 'layer': p['layer'], 'rot': round(p['rot'], 2)})
    return out


def window(x0, y0, x1, y1):
    found = []
    for d, c in components.items():
        if x0 <= c['x'] * mm <= x1 and y0 <= c['y'] * mm <= y1:
            found.append({'designator': d, 'x': round(c['x'] * mm, 4), 'y': round(c['y'] * mm, 4),
                          'rot': c['rotation'], 'layer': c['layer'], 'locked': c['locked']})
    return sorted(found, key=lambda c: c['designator'])


def local_copper(nets, x0, y0, x1, y1):
    out = {}
    for t in live['tracks']:
        if t['net'] not in nets:
            continue
        pts = [(t['x1'] * mm, t['y1'] * mm), (t['x2'] * mm, t['y2'] * mm)]
        if any(x0 <= x <= x1 and y0 <= y <= y1 for x, y in pts):
            out.setdefault(t['net'], []).append({'id': t['id'], 'l': t['layer'], 'w': round(t['width'] * mm, 4),
                                                 'a': [round(v, 4) for v in pts[0]], 'b': [round(v, 4) for v in pts[1]]})
    return out


def local_vias(nets, x0, y0, x1, y1):
    out = {}
    for v in live['vias']:
        if v['net'] not in nets:
            continue
        x, y = v['x'] * mm, v['y'] * mm
        if x0 <= x <= x1 and y0 <= y <= y1:
            out.setdefault(v['net'], []).append({'id': v['id'], 'x': round(x, 4), 'y': round(y, 4),
                                                 'd': round(v['diameter'] * mm, 4), 'drill': round(v['drill'] * mm, 4)})
    return out


region = (14, 82, 30, 98)
nets = ['PWR_IN', '5V_MAIN', 'EFUSE_DVDT', 'EFUSE_ILM', 'EFUSE_OVLO', 'EFUSE_FLT', 'EFUSE_EN',
        'VBUS_PORT', 'G0_PB12_EFUSE_EN', 'USB_CC1', 'USB_CC2', 'VBUS_SENSE', '3V3_PANEL']

report = {
    'efuse_window_components': window(*region),
    'efuse_window_pads': {d: pads(d) for d in ['U2', 'R28', 'C56'] if d in components},
    'efuse_window_copper': local_copper(nets, *region),
    'efuse_window_vias': local_vias(nets, *region),
    'U7_pads': pads('U7'),
    'U7_components': window(40, 80, 47, 89),
    'U7_copper': local_copper(['HEADPHONE_HPVDD', 'HEADPHONE_HPVSS', 'HEADPHONE_CAP_PLUS', 'HEADPHONE_CAP_MINUS',
                               'HEADPHONE_EN', '3V3_PANEL', '5V_MAIN'], 40, 80, 47, 89),
    'U7_vias': local_vias(['HEADPHONE_HPVDD', 'HEADPHONE_HPVSS', 'HEADPHONE_CAP_PLUS', 'HEADPHONE_CAP_MINUS',
                           'HEADPHONE_EN', '3V3_PANEL', '5V_MAIN'], 40, 80, 47, 89),
    'selftest_notes': [
        'R28 and C56 must still be at their script precondition poses for the prepared eFuse script to run.',
        'U2 pad geometry decides whether the prepared 0.254 mm escapes are the only option at the pads.',
    ],
}

# Connection-error detail, to attribute the 32 open GND objects.
opens = {}
gnd = []
for category in live['drc']:
    if category['name'] != 'Connection Error':
        continue
    for group in category['list']:
        opens[group['name']] = len(group['list'])
        if group['name'] == 'GND':
            gnd = group['list']
report['open_counts'] = opens
report['gnd_open_objects'] = gnd[:40]

(root / '05_2_repair_analysis.json').write_text(json.dumps(report, indent=2) + '\n', encoding='utf-8')
print(json.dumps({
    'efuse_components': report['efuse_window_components'],
    'efuse_pads': report['efuse_window_pads'],
    'U7_pads': report['U7_pads'],
    'U7_neighbours': report['U7_components'],
    'open_GND_sample': gnd[:3],
}, ensure_ascii=True, indent=1))

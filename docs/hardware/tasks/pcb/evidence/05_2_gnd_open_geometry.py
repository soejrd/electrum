"""Measure how far each open GND object is from actual filled GND copper.

Local snapshot analysis only; performs no edits.
"""
import json
import math
from pathlib import Path

root = Path(__file__).parent
live = json.loads((root / '05_2_postcleanup_snapshot.json').read_text(encoding='utf-8-sig'))
mm = .0254
DRC_MM = .254

print('fill region structure sample:')
f0 = live['filled'][0]['fills']
print('  regions:', len(f0), 'region type:', type(f0[0]).__name__)
print('  region 0 head:', str(f0[0])[:300])


def rings(fill):
    """Yield coordinate rings from a fill region of unknown nesting."""
    if isinstance(fill, dict):
        for key in ('points', 'polygon', 'path', 'ring', 'outline'):
            if key in fill:
                yield from rings(fill[key])
        return
    if isinstance(fill, list) and fill and isinstance(fill[0], (int, float)):
        nums = [v * mm for v in fill if isinstance(v, (int, float))]
        yield list(zip(nums[::2], nums[1::2]))
        return
    if isinstance(fill, list):
        for item in fill:
            yield from rings(item)


def segments(ring):
    for a, b in zip(ring, ring[1:] + ring[:1]):
        yield a, b


def distance_to_ring(x, y, ring):
    best = float('inf')
    for (x1, y1), (x2, y2) in segments(ring):
        dx, dy = x2 - x1, y2 - y1
        length2 = dx * dx + dy * dy
        t = 0 if length2 == 0 else max(0, min(1, ((x - x1) * dx + (y - y1) * dy) / length2))
        best = min(best, math.dist((x, y), (x1 + t * dx, y1 + t * dy)))
    return best


def inside(x, y, ring):
    hit = False
    for (x1, y1), (x2, y2) in segments(ring):
        if (y1 > y) != (y2 > y):
            xin = x1 + (y - y1) * (x2 - x1) / (y2 - y1)
            if xin > x:
                hit = not hit
    return hit


fills = {}
for entry in live['filled']:
    layer = next(p['layer'] for p in live['pours'] if p['id'] == entry['pour'])
    all_rings = [r for fill in entry['fills'] for r in rings(fill)]
    fills[layer] = all_rings
    print(f"  pour {entry['pour']} layer {layer}: {len(entry['fills'])} regions, {len(all_rings)} rings, "
          f"{sum(len(r) for r in all_rings)} points")

opens = []
for category in live['drc']:
    if category['name'] != 'Connection Error':
        continue
    for group in category['list']:
        if group['name'] != 'GND':
            continue
        for item in group['list']:
            opens.append({'obj': item['obj1']['suffix'], 'type': item['obj1']['typeName'],
                          'x': item['pos']['x'] * DRC_MM, 'y': item['pos']['y'] * DRC_MM})

gnd_vias = [(v['x'] * mm, v['y'] * mm, v['id']) for v in live['vias'] if v['net'] == 'GND']
gnd_pads = []
for c in live['components']:
    for p in c['pads']:
        if p['net'] == 'GND':
            gnd_pads.append((p['x'] * mm, p['y'] * mm, f"{c['designator']}_{p['n']}"))

print('--- open GND object distance to filled copper (top / bottom) ---')
rows = []
for o in opens:
    dat = {}
    for layer in (1, 2):
        best, where = float('inf'), None
        for ring in fills.get(layer, []):
            d = distance_to_ring(o['x'], o['y'], ring)
            if d < best:
                best, where = d, ring
        dat[layer] = (best, where)
    inside_top = any(inside(o['x'], o['y'], r) for r in fills.get(1, []))
    inside_bottom = any(inside(o['x'], o['y'], r) for r in fills.get(2, []))
    nearest_via = min(((math.dist((o['x'], o['y']), (x, y)), vid) for x, y, vid in gnd_vias), default=(None, None))
    rows.append({'obj': o['obj'], 'type': o['type'], 'x': round(o['x'], 2), 'y': round(o['y'], 2),
                 'dist_top_mm': round(dat[1][0], 3) if dat.get(1) else None,
                 'dist_bottom_mm': round(dat[2][0], 3) if dat.get(2) else None,
                 'inside_top_fill': inside_top, 'inside_bottom_fill': inside_bottom,
                 'nearest_gnd_via_mm': round(nearest_via[0], 3) if nearest_via[0] is not None else None,
                 'nearest_gnd_via_id': nearest_via[1]})
for r in sorted(rows, key=lambda r: (r['dist_top_mm'] if r['dist_top_mm'] is not None else 9e9)):
    print(f"  {r['obj']:<18} {r['type']:<8} ({r['x']:7.2f},{r['y']:6.2f}) "
          f"top={r['dist_top_mm']:>6} inTop={str(r['inside_top_fill']):<5} "
          f"bot={r['dist_bottom_mm']:>6} inBot={str(r['inside_bottom_fill']):<5} via={r['nearest_gnd_via_mm']}")

(root / '05_2_gnd_open_geometry.json').write_text(json.dumps({'open_objects': rows, 'gnd_vias': len(gnd_vias)}, indent=2) + '\n', encoding='utf-8')
print('GND vias:', len(gnd_vias), 'GND pads:', len(gnd_pads))

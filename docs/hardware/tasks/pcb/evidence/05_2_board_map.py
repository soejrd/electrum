"""Map the board: outline, copper extents, and where the open GND objects sit.

Local analysis only; performs no edits.
"""
import collections
import json
from pathlib import Path

root = Path(__file__).parent
live = json.loads((root / '05_2_postcleanup_snapshot.json').read_text(encoding='utf-8-sig'))
mm = .0254
DRC_MM = .254  # DRC/DRCTab positions are reported in 10-mil units


def records(name):
    out = []
    for line in (root / name).read_text(encoding='utf-8-sig').splitlines():
        if not line.strip():
            continue
        header, body = line.split('||', 1)
        out.append((json.loads(header), json.loads(body.rstrip('|'))))
    return out


source = records('05_2_postcleanup_source.txt')
print('record types:', dict(collections.Counter(h['type'] for h, _ in source)))

print('--- POLY records (outline candidates) ---')
for h, b in source:
    if h['type'] != 'POLY':
        continue
    nums = [v for v in (b.get('polygon') or []) if isinstance(v, (int, float))]
    if not nums:
        print(' ', h['id'], {k: b[k] for k in list(b)[:8]})
        continue
    xs, ys = [v * mm for v in nums[::2]], [v * mm for v in nums[1::2]]
    print(f"  {h['id']} layer={b.get('layer')} net={b.get('net')!r} bbox={[round(min(xs),2),round(min(ys),2),round(max(xs),2),round(max(ys),2)]} pts={len(nums)//2}")

print('--- component spread ---')
xs = [c['x'] * mm for c in live['components']]
ys = [c['y'] * mm for c in live['components']]
print(f"  {len(xs)} components; x {min(xs):.1f}..{max(xs):.1f}; y {min(ys):.1f}..{max(ys):.1f}")
print('  components with x > 90 mm:')
for c in sorted(live['components'], key=lambda c: c['x']):
    if c['x'] * mm > 90:
        print(f"    {c['designator']:<8} ({c['x'] * mm:7.2f},{c['y'] * mm:7.2f}) rot={c['rotation']:>7.1f} layer={c['layer']} locked={c['locked']}")

print('--- pour fill regions ---')
for f in live['filled']:
    fills = f['fills']
    print(f"  pour={f['pour']} regions={len(fills)}")
    for region in fills[:6]:
        nums = [v for v in region if isinstance(v, (int, float))] if isinstance(region, list) else []
        if nums:
            xs2, ys2 = [v * mm for v in nums[::2]], [v * mm for v in nums[1::2]]
            print(f"      region pts={len(nums)//2} bbox={[round(min(xs2),2),round(min(ys2),2),round(max(xs2),2),round(max(ys2),2)]}")

print('--- open GND objects in millimetres ---')
for category in live['drc']:
    if category['name'] != 'Connection Error':
        continue
    for group in category['list']:
        if group['name'] != 'GND':
            continue
        for item in group['list']:
            print(f"  {item['obj1']['typeName']:<8} {item['obj1']['suffix']:<18} "
                  f"({item['pos']['x'] * DRC_MM:7.2f},{item['pos']['y'] * DRC_MM:7.2f})")

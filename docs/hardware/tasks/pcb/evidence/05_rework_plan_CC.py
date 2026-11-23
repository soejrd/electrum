"""Plan a local CC escape repair; no CAD edits."""
import json
import math
from pathlib import Path

root = Path(__file__).parent
src = (root / '05_2_repair_lib.py').read_text(encoding='utf-8').replace(
    "'05_2_postcleanup_snapshot.json'", "'05_rework_after_fanout_snapshot.json'")
ns = {'__file__': str(root / '05_2_repair_lib.py'), '__name__': 'geometry'}
exec(compile(src, 'geometry', 'exec'), ns)
live, Shape = ns['live'], ns['Shape']
old = next(t for t in live['tracks'] if t['id'] == '1a90903a6d34149d')
assert old['net'] == '3V3_PANEL' and old['layer'] == 1
short = next(t for t in live['tracks'] if t['id'] == '3673175e86715a3b')
delete_ids = {old['id'], short['id']}
world = [s for s in ns['build_world']() if s.label not in delete_ids]
cc = json.loads((root / '05_rework_CC_escape_plan.json').read_text(encoding='utf-8'))
assert not cc['failed']
cc = [s for s in cc['plan'] if s['net'] != 'USB_CC1']
u6 = next(c for c in live['components'] if c['designator'] == 'U6')
p1 = next(p for p in u6['pads'] if p['n'] == '1')
for s in cc:
    pt = tuple(s['via_mm'])
    a = tuple(s['start_mm'])
    ok, reason = ns['clear_at'](world, pt, s['net'], r=.254, clearance=.16)
    assert ok, (s['net'], reason)
    ok, reason = ns['clear_track'](world, a, pt, 1, s['width_mm'], s['net'])
    assert ok, (s['net'], reason)
    world.append(Shape('via', s['net'], {1, 2}, 'NEW_'+s['net'], pt=pt, r=.254, hole=.3048))
    world.append(Shape('track', s['net'], {1}, 'NEW_'+s['net'], seg=(a, pt), r=s['width_mm']/2))

start = (p1['x']*.0254, p1['y']*.0254)
site = None
for radius in [.6+i*.1 for i in range(25)]:
    for k in range(64):
        angle = k*math.pi/32
        pt = (round(start[0]+radius*math.cos(angle), 4), round(start[1]+radius*math.sin(angle), 4))
        if ns['pt_box'](pt, ns['pad_box'](p1)) < .304:
            continue
        if ns['clear_at'](world, pt, 'USB_CC1', r=.254, clearance=.16)[0] and ns['clear_track'](world, start, pt, 1, .127, 'USB_CC1')[0]:
            site = pt; break
    if site: break
assert site, 'CC1 still has no legal escape after the local branch removal'
cc.append({'net': 'USB_CC1', 'designator': 'U6', 'pad': '1', 'start_mm': list(start),
           'via_mm': list(site), 'width_mm': .127, 'via_diameter_mm': .508, 'via_drill_mm': .3048})
world.append(Shape('via', 'USB_CC1', {1, 2}, 'NEW_USB_CC1', pt=site, r=.254, hole=.3048))
world.append(Shape('track', 'USB_CC1', {1}, 'NEW_USB_CC1', seg=(start, site), r=.0635))

# Keepout polygons are exported in the routing frame (positive native Y is negative router Y).
board = json.loads((root / '05_rework_router_input.json').read_text(encoding='utf-8'))['board']
for i, k in enumerate(board['keepouts']):
    pts = k['polygon']['outer']
    xs, ys = [p['x'] for p in pts], [-p['y'] for p in pts]
    world.append(Shape('slot', '', {1, 2}, 'SLOT_'+str(i),
                       box=(min(xs), min(ys), max(xs), max(ys))))

window = (24, 82, 34, 93)
def near(s):
    if s.box:
        return s.box[0] < window[2]+1 and s.box[2] > window[0]-1 and s.box[1] < window[3]+1 and s.box[3] > window[1]-1
    if s.pt:
        return window[0]-1 < s.pt[0] < window[2]+1 and window[1]-1 < s.pt[1] < window[3]+1
    if s.seg:
        a, b = s.seg
        return min(a[0], b[0]) < window[2]+1 and max(a[0], b[0]) > window[0]-1 and min(a[1], b[1]) < window[3]+1 and max(a[1], b[1]) > window[1]-1
    return False
local = [s for s in world if near(s)]
a = (old['x2']*.0254, old['y2']*.0254)
b = (short['x1']*.0254, short['y1']*.0254)
path = ns['maze'](local, (a[0]-.03, a[1]-.03, a[0]+.03, a[1]+.03),
                  lambda p: math.dist(p, b) < .13 and ns['clear_track'](local, p, b, 1, .5, '3V3_PANEL')[0],
                  1, .5, '3V3_PANEL', window)
assert path, 'No local 0.5 mm branch detour'
path = [a] + path + [b]
# Use visibility-tested straight sections instead of hundreds of grid steps.
simple, i = [path[0]], 0
while i < len(path)-1:
    for j in range(len(path)-1, i, -1):
        if ns['clear_track'](local, path[i], path[j], 1, .5, '3V3_PANEL')[0]:
            simple.append(path[j]); i = j; break
    else:
        raise AssertionError('Maze path could not be joined safely')
report = {'baseline': '05_rework_after_fanout_snapshot.json', 'delete_lines': [old, short],
          'power_detour': {'net': '3V3_PANEL', 'layer': 1, 'width_mm': .5, 'points_mm': simple},
          'plan': cc, 'failed': [], 'local_geometry_checked': True,
          'old_length_mm': sum(math.hypot(t['x2']-t['x1'], t['y2']-t['y1'])*.0254 for t in [old, short]),
          'new_length_mm': sum(math.dist(a, b) for a, b in zip(simple, simple[1:]))}
(root / '05_rework_CC_local_plan.json').write_text(json.dumps(report, indent=2), encoding='utf-8')
print(json.dumps({'segments': len(simple)-1, 'old_length_mm': report['old_length_mm'],
                  'new_length_mm': report['new_length_mm'], 'CC_escapes': len(cc)}))

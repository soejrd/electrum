"""Tie the isolated GND islands to the continuous bottom plane.

For every GND object native DRC reports open, reach the bottom pour with a via:
beside the pad when there is room, otherwise reached by a maze escape track, and
only as a last resort inside a pad whose neighbours leave clearance. Orphan GND
vias get a maze route to connected ground. Everything is clearance-verified.

Local analysis only; performs no edits.
"""
import importlib.util
import json
import math
from collections import deque
from pathlib import Path

spec = importlib.util.spec_from_file_location('lib', Path(__file__).parent / '05_2_repair_lib.py')
lib = importlib.util.module_from_spec(spec)
spec.loader.exec_module(lib)

root = Path(__file__).parent
live = json.loads((root / '05_2_gnd1_snapshot.json').read_text(encoding='utf-8-sig'))
mm = .0254
DRC_MM = .254
STEP = .15
VIA_SIZES = ((.61, .305), (.5, .3))
SLOTS = [lib.Shape('slot', '', {1, 2}, 'USB_SHIELD_SLOT', box=(32.9, 97.35, 35.6, 99.1))]


def build(extra_vias=(), extra_tracks=()):
    shapes = []
    for c in live['components']:
        for p in c['pads']:
            layers = {1, 2} if p['layer'] == 12 else {p['layer']}
            shapes.append(lib.Shape('pad', p['net'], layers, f"{c['designator']}_{p['n']}", box=lib.pad_box(p)))
    for t in live['tracks']:
        shapes.append(lib.Shape('track', t['net'], {t['layer']}, t['id'],
                                seg=((t['x1'] * mm, t['y1'] * mm), (t['x2'] * mm, t['y2'] * mm)),
                                r=t['width'] * mm / 2))
    for v in live['vias']:
        shapes.append(lib.Shape('via', v['net'], {1, 2}, v['id'],
                                pt=(v['x'] * mm, v['y'] * mm), r=v['diameter'] * mm / 2))
    for sv in extra_vias:
        shapes.append(lib.Shape('via', 'GND', {1, 2}, 'PLANVIA', pt=(sv['x'], sv['y']), r=sv['d'] / 2))
    for st in extra_tracks:
        shapes.append(lib.Shape('track', 'GND', {st['layer']}, 'PLANTRACK', seg=(st['a'], st['b']),
                                r=st['width'] / 2))
    return shapes + SLOTS


opens = []
for cat in live['drc']:
    if cat['name'] != 'Connection Error':
        continue
    for grp in cat['list']:
        if grp['name'] != 'GND':
            continue
        for it in grp['list']:
            opens.append({'obj': it['obj1']['suffix'], 'type': it['obj1']['typeName'],
                          'x': it['pos']['x'] * DRC_MM, 'y': it['pos']['y'] * DRC_MM})
open_labels = {o['obj'] for o in opens}

plan_vias, plan_tracks, notes, failures = [], [], [], []
world = build()


HOLE_SPACING = 0.3      # native 'Hole to Hole' limit, mm
GND_DRILL = 0.305       # existing GND via drill


def holes_clear(pt, drill, ignore=None):
    """Hole-to-hole spacing also applies between same-net (GND) vias."""
    for s in world:
        if s.kind == 'via' and s.net == 'GND':
            if ignore is not None and s.pt == ignore:
                continue
            if math.dist(pt, s.pt) - drill / 2 - GND_DRILL / 2 < HOLE_SPACING:
                return False
    for v in plan_vias:
        if math.dist(pt, (v['x'], v['y'])) - drill / 2 - v['drill'] / 2 < HOLE_SPACING:
            return False
    return True


def via_clear(pt, r, ignore_box=None, drill=None):
    if drill is not None and not holes_clear(pt, drill):
        return False
    for s in world:
        if s.net == 'GND':
            continue
        if s.kind == 'slot':
            if lib.pt_box(pt, s.box) - r < lib.EDGE:
                return False
        elif s.kind == 'pad':
            if ignore_box is not None and s.box == ignore_box:
                continue
            if lib.pt_box(pt, s.box) - r < lib.CL:
                return False
        elif s.kind == 'track':
            if lib.pt_seg(pt, s.seg) - r - s.r < lib.CL:
                return False
        else:
            if math.dist(pt, s.pt) - r - s.r < lib.CL:
                return False
    return True


def path_clear(pts, width=.3):
    for a, b in zip(pts, pts[1:]):
        if math.dist(a, b) <= .001:
            continue
        if not lib.clear_track(world, a, b, 1, width, 'GND')[0]:
            return False
    return True


def maze(start_pt, window, goal_test, width=.3):
    x0, y0, x1, y1 = window
    nx, ny = int((x1 - x0) / STEP) + 1, int((y1 - y0) / STEP) + 1
    grid = {}
    for i in range(nx):
        for j in range(ny):
            pt = (round(x0 + i * STEP, 3), round(y0 + j * STEP, 3))
            grid[(i, j)] = lib.clear_track(world, pt, pt, 1, width, 'GND')[0]

    def pt_of(i, j):
        return (round(x0 + i * STEP, 3), round(y0 + j * STEP, 3))

    starts = [(i, j) for i in range(nx) for j in range(ny)
              if grid[(i, j)] and math.dist(pt_of(i, j), start_pt) <= STEP * 1.6]
    if not starts:
        return None
    prev = {c: None for c in starts}
    queue = deque(starts)
    goal = None
    while queue:
        cur = queue.popleft()
        if goal_test(pt_of(*cur)):
            goal = cur
            break
        for di, dj in ((1, 0), (-1, 0), (0, 1), (0, -1), (1, 1), (1, -1), (-1, 1), (-1, -1)):
            nxt = (cur[0] + di, cur[1] + dj)
            if nxt in prev or not grid.get(nxt):
                continue
            if di and dj and not (grid.get((cur[0] + di, cur[1])) and grid.get((cur[0], cur[1] + dj))):
                continue
            prev[nxt] = cur
            queue.append(nxt)
    if goal is None:
        return None
    path, node = [], goal
    while node is not None:
        path.append(pt_of(*node))
        node = prev[node]
    path = path[::-1]
    out = [start_pt]
    i = 0
    while i < len(path) - 1:
        j = len(path) - 1
        while j > i + 1 and not lib.clear_track(world, path[i], path[j], 1, width, 'GND')[0]:
            j -= 1
        out.append(path[j])
        i = j
    return out


def place_pad(o, pad):
    global world
    cx, cy = (pad.box[0] + pad.box[2]) / 2, (pad.box[1] + pad.box[3]) / 2
    half = math.hypot(pad.box[2] - pad.box[0], pad.box[3] - pad.box[1]) / 2
    for width in (.3, .2, .15):
        for d, drill in VIA_SIZES:
            r = d / 2
            for radius in [round(half + .22 + k * .1, 3) for k in range(24)]:
                for angle in range(0, 360, 8):
                    a = math.radians(angle)
                    cand = (round(cx + radius * math.cos(a), 4), round(cy + radius * math.sin(a), 4))
                    if not via_clear(cand, r, drill=drill):
                        continue
                    if any(math.dist(cand, (v['x'], v['y'])) < .7 for v in plan_vias):
                        continue
                    if path_clear([(cx, cy), cand], width):
                        return ('beside-pad', cand, d, drill, [(cx, cy), cand], width)
        # maze escape to a clear via site further out
        win = (cx - 4.2, cy - 4.2, cx + 4.2, cy + 4.2)
        for d, drill in VIA_SIZES:
            r = d / 2
            path = maze((cx, cy), win,
                        lambda p, _r=r, _d=drill: half + .2 <= math.dist(p, (cx, cy)) <= half + 3.8
                        and via_clear(p, _r, drill=_d),
                        width)
            if path and via_clear(path[-1], r, drill=drill) and path_clear(path, width):
                return ('maze-escape', path[-1], d, drill, path, width)
    # last resort: on the pad itself
    for d, drill in VIA_SIZES:
        if via_clear((cx, cy), d / 2, ignore_box=pad.box, drill=drill):
            return ('on-pad', (cx, cy), d, drill, [(cx, cy)], .3)
    return None


for o in opens:
    if o['type'] == 'Via':
        continue
    pad = None
    for s in world:
        if s.kind != 'pad' or s.net != 'GND':
            continue
        pcx, pcy = (s.box[0] + s.box[2]) / 2, (s.box[1] + s.box[3]) / 2
        if math.dist((o['x'], o['y']), (pcx, pcy)) < .35:
            pad = s
            break
    if pad is None:
        failures.append({'obj': o['obj'], 'reason': 'no GND pad at the reported position'})
        continue
    got = place_pad(o, pad)
    if not got:
        failures.append({'obj': o['obj'], 'reason': 'no beside-pad site, no maze escape, pad blocked'})
        continue
    method, cand, d, drill, path, width = got
    plan_vias.append({'x': cand[0], 'y': cand[1], 'd': d, 'drill': drill, 'why': f'{o["obj"]} {method}'})
    for a, b in zip(path, path[1:]):
        if math.dist(a, b) > .001:
            plan_tracks.append({'layer': 1, 'width': width, 'a': a, 'b': b, 'why': f'{o["obj"]} {method}'})
    notes.append({'obj': o['obj'], 'method': method, 'via': [round(v, 3) for v in cand], 'd': d,
                  'track_width': width})
    world = build(plan_vias, plan_tracks)

solved = [s for s in world if s.net == 'GND' and not (s.kind == 'pad' and s.label in open_labels)]
for o in opens:
    if o['type'] != 'Via':
        continue
    win = (o['x'] - 8, o['y'] - 8, o['x'] + 8, o['y'] + 8)
    local = [s for s in solved if s.kind in ('pad', 'via')
             and win[0] - 2 <= (s.box[0] if s.kind == 'pad' else s.pt[0]) <= win[2] + 2
             and win[1] - 2 <= (s.box[1] if s.kind == 'pad' else s.pt[1]) <= win[3] + 2]
    if not local:
        failures.append({'obj': o['obj'], 'reason': 'no connected GND copper nearby'})
        continue

    def goal(p, _local=local):
        for s in _local:
            if s.kind == 'pad' and lib.pt_box(p, s.box) <= .06:
                return True
            if s.kind == 'via' and math.dist(p, s.pt) <= .06:
                return True
        return False

    path = maze((o['x'], o['y']), win, goal)
    if not path or not path_clear(path):
        failures.append({'obj': o['obj'], 'reason': 'no maze path to connected GND copper'})
        continue
    for a, b in zip(path, path[1:]):
        if math.dist(a, b) > .001:
            plan_tracks.append({'layer': 1, 'width': .3, 'a': a, 'b': b, 'why': f'{o["obj"]} tie'})
    notes.append({'obj': o['obj'], 'method': 'maze tie', 'segments': len(path) - 1})
    world = build(plan_vias, plan_tracks)

bad = lib.violations(world)
summary = {'opens_before': len(opens), 'vias': len(plan_vias), 'tracks': len(plan_tracks),
           'by_method': {m: sum(1 for n in notes if n['method'] == m)
                         for m in ('beside-pad', 'maze-escape', 'on-pad', 'maze tie')},
           'failures': failures, 'violations': len(bad)}
(root / '05_2_gnd_repair_plan.json').write_text(
    json.dumps({**summary, 'notes': notes, 'vias': plan_vias, 'tracks': plan_tracks,
                'violation_detail': bad}, indent=2) + '\n', encoding='utf-8')
print(json.dumps(summary, indent=1))
for v in bad[:6]:
    print('  ', v)

rot = lambda v: round(v / mm, 6)
lines = [
    '// Tie isolated GND islands to the continuous bottom plane.',
    "const board='4f1e3261a2e5879a';",
    "if((await eda.dmt_SelectControl.getCurrentDocumentInfo())?.uuid!==board)throw Error('Wrong PCB');",
    f"const vias={json.dumps([[rot(v['x']), rot(v['y']), rot(v['d']), rot(v['drill'])] for v in plan_vias])};",
    f"const tracks={json.dumps([[1, rot(t['a'][0]), rot(t['a'][1]), rot(t['b'][0]), rot(t['b'][1]), rot(t['width'])] for t in plan_tracks])};",
    "const report={vias:[],tracks:[],errors:[],rebuilds:[]};",
    "for(const [x,y,d,drill] of vias){try{const v=await eda.pcb_PrimitiveVia.create('GND',x,y,drill,d);"
    "if(v)report.vias.push(v.getState_PrimitiveId());else report.errors.push('via null '+x+','+y);}catch(e){report.errors.push('via '+x+','+y+': '+e.message);}}",
    "for(const [layer,x1,y1,x2,y2,w] of tracks){try{const p=await eda.pcb_PrimitiveLine.create('GND',layer,x1,y1,x2,y2,w);"
    "if(p)report.tracks.push(p.getState_PrimitiveId());else report.errors.push('line null '+x1+','+y1);}catch(e){report.errors.push('line '+x1+','+y1+': '+e.message);}}",
    "for(const p of await eda.pcb_PrimitivePour.getAll())report.rebuilds.push(!!await p.rebuildCopperRegion());",
    "const drc=await eda.pcb_Drc.check(true,false,true);",
    "return {report,drcSummary:drc.map(c=>({name:c.name,count:c.list.reduce((n,g)=>n+g.list.length,0)}))};",
]
(root / '05_2_gnd_repair.js').write_text('\n'.join(lines) + '\n', encoding='utf-8')
print('emitted')

"""Plan, verify and emit the focused local phase-5.2 repairs (maze-based).

Routes each required local connection through a clearance-checked maze over the
real copper, models the planned deletions and component moves, verifies every
element against all foreign copper, and emits a guarded execute_js file.

Local analysis only; performs no edits.
"""
import importlib.util
import json
import math
import sys
from collections import deque
from pathlib import Path

spec = importlib.util.spec_from_file_location('lib', Path(__file__).parent / '05_2_repair_lib.py')
lib = importlib.util.module_from_spec(spec)
spec.loader.exec_module(lib)

root = Path(__file__).parent
live = lib.live
mm = .0254
DRC_MM = .254

MOVE_C56 = '--no-c56' not in sys.argv
MOVES = {'R28': (24.0 - 20.5, 91.0 - 89.0)}
if MOVE_C56:
    MOVES['C56'] = (23.6 - 22.0, 84.2 - 85.0)
DELETE_NETS = {'EFUSE_DVDT'} if MOVE_C56 else set()   # dVdt is only rebuilt when C56 moves

WIDTH_PAD = .254
WIDTH_PWR = 1.0
STEP = .1


def filter_shapes(shapes, window, pad=1.5):
    """Keep only copper that can affect the window; makes map building tractable."""
    x0, y0, x1, y1 = window
    out = []
    for s in shapes:
        if s.kind == 'pad':
            xs, ys = (s.box[0], s.box[2]), (s.box[1], s.box[3])
        elif s.kind == 'track':
            xs, ys = (s.seg[0][0], s.seg[1][0]), (s.seg[0][1], s.seg[1][1])
        elif s.kind == 'via':
            xs, ys = (s.pt[0], s.pt[0]), (s.pt[1], s.pt[1])
        else:
            continue
        if max(xs) < x0 - pad or min(xs) > x1 + pad or max(ys) < y0 - pad or min(ys) > y1 + pad:
            continue
        out.append(s)
    return out


def build(moves=None, extra_vias=(), extra_tracks=(), delete_nets=()):
    shapes = lib.build_world(moves=moves or {}, extra_vias=extra_vias, extra_tracks=extra_tracks)
    if delete_nets:
        shapes = [s for s in shapes if not (s.kind == 'track' and s.net in delete_nets)]
    _WORLD_VERSION[0] += 1
    return shapes


_MAP_CACHE = {}
_WORLD_VERSION = [0]


def free_map(shapes, net, layer, width, window):
    key = (_WORLD_VERSION[0], net, layer, round(width, 4), window)
    if key in _MAP_CACHE:
        return _MAP_CACHE[key]
    x0, y0, x1, y1 = window
    nx, ny = int((x1 - x0) / STEP) + 1, int((y1 - y0) / STEP) + 1
    local = filter_shapes(shapes, window)
    cache = {}
    for i in range(nx):
        for j in range(ny):
            pt = (round(x0 + i * STEP, 3), round(y0 + j * STEP, 3))
            cache[(i, j)] = lib.clear_track(local, pt, pt, layer, width, net)[0]
    _MAP_CACHE[key] = (cache, (x0, y0, nx, ny))
    if len(_MAP_CACHE) > 300:
        _MAP_CACHE.clear()
        _MAP_CACHE[key] = (cache, (x0, y0, nx, ny))
    return _MAP_CACHE[key]


def maze(shapes, net, layer, width, window, starts, goal_test):
    grid, (x0, y0, nx, ny) = free_map(shapes, net, layer, width, window)

    def pt(i, j):
        return (round(x0 + i * STEP, 3), round(y0 + j * STEP, 3))

    live_starts = [c for c in starts if grid.get(c)]
    if not live_starts:
        return None
    prev = {c: None for c in live_starts}
    queue = deque(live_starts)
    goal = None
    while queue:
        cur = queue.popleft()
        if goal_test(pt(*cur)):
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
        path.append(pt(*node))
        node = prev[node]
    return lib.simplify(path[::-1])


def cells_in(box, window):
    x0, y0, x1, y1 = window
    nx, ny = int((x1 - x0) / STEP) + 1, int((y1 - y0) / STEP) + 1
    out = []
    for i in range(nx):
        for j in range(ny):
            x, y = x0 + i * STEP, y0 + j * STEP
            if box[0] - STEP <= x <= box[2] + STEP and box[1] - STEP <= y <= box[3] + STEP:
                out.append((i, j))
    return out


def smooth_path(path, net, layer, width):
    """Greedy line-of-sight compaction of a maze path."""
    if len(path) <= 2:
        return path
    out = [path[0]]
    i = 0
    while i < len(path) - 1:
        j = len(path) - 1
        while j > i + 1 and not lib.clear_track(shapes_now, path[i], path[j], layer, width, net)[0]:
            j -= 1
        out.append(path[j])
        i = j
    return out


def near_shape(pt, shapes, net, tol, skip=()):
    for s in shapes:
        if s.net != net or s.label in skip or s.label.startswith('PLAN'):
            continue
        if s.kind == 'pad':
            if lib.pt_box(pt, s.box) <= tol:
                return True
        elif s.kind == 'track':
            if lib.pt_seg(pt, s.seg) <= tol + s.r:
                return True
        elif s.kind == 'via':
            if math.dist(pt, s.pt) <= tol + s.r:
                return True
    return False


plan_vias, plan_tracks, report = [], [], {'steps': []}


def try_route(net, start_pt, start_box, layer, width, window, goal_test, tag):
    path = maze(shapes_now, net, layer, width, window, cells_in(start_box, window), goal_test)
    if not path:
        return None
    path = smooth_path([start_pt] + path, net, layer, width)
    segs = [{'net': net, 'layer': layer, 'width': width, 'a': a, 'b': b, 'why': tag}
            for a, b in zip(path, path[1:]) if math.dist(a, b) > .001]
    for s in segs:
        if not lib.clear_track(shapes_now, s['a'], s['b'], layer, width, net)[0]:
            return None
    return segs


failures = []


def connect_via(net, start_pt, start_box, goal_test, window, width_top=WIDTH_PAD, width_bot=WIDTH_PWR,
                label=''):
    """Try direct top routing, then an escape via with a bottom route."""
    direct = try_route(net, start_pt, start_box, 1, width_top, window, goal_test, label + ' top route')
    if direct:
        report['steps'].append({'target': label, 'method': 'top-only', 'segments': len(direct)})
        plan_tracks.extend(direct)
        return True
    half = math.hypot(start_box[2] - start_box[0], start_box[3] - start_box[1]) / 2
    tried = 0
    for radius in [round(half + .18 + i * .06, 3) for i in range(22)]:
        for angle in range(0, 360, 6):
            a = math.radians(angle)
            pt = (round(start_pt[0] + radius * math.cos(a), 4), round(start_pt[1] + radius * math.sin(a), 4))
            ok, why = lib.clear_at(shapes_now, pt, net)
            if not ok:
                continue
            if any(v['net'] != net and math.dist(pt, (v['x'], v['y'])) < .762 for v in plan_vias):
                continue
            tried += 1
            if tried > 90:
                break
            if not lib.clear_track(shapes_now, start_pt, pt, 1, width_top, net)[0]:
                continue
            bottom = try_route(net, pt, (pt[0] - .05, pt[1] - .05, pt[0] + .05, pt[1] + .05), 2, width_bot,
                               window, goal_test, label + ' bottom route')
            if not bottom:
                continue
            plan_vias.append({'net': net, 'x': pt[0], 'y': pt[1], 'why': label + ' escape via'})
            plan_tracks.append({'net': net, 'layer': 1, 'width': width_top, 'a': start_pt, 'b': pt,
                                'why': label + ' pad escape'})
            plan_tracks.extend(bottom)
            report['steps'].append({'target': label, 'method': f'via r={radius} + bottom route',
                                    'via': list(pt), 'bottom_segments': len(bottom)})
            return True
        if tried > 90:
            break
    return False


def pad_box_of(label):
    d, n = label.rsplit('_', 1)
    for c in live['components']:
        if c['designator'] == d:
            for p in c['pads']:
                if str(p['n']) == n:
                    return lib.pad_box(p, MOVES.get(d)), (p['x'] * mm + (MOVES.get(d) or (0, 0))[0],
                                                          p['y'] * mm + (MOVES.get(d) or (0, 0))[1])
    raise KeyError(label)


# ------------------------------------------------------------------ eFuse
shapes_now = build(MOVES, plan_vias, plan_tracks, DELETE_NETS)
window_efuse = (14.0, 80.0, 30.0, 96.0)
window_right = (14.0, 80.0, 30.0, 96.0)

u2_5 = pad_box_of('U2_5')
u2_6 = pad_box_of('U2_6')
u2_7 = pad_box_of('U2_7')
c56_1 = pad_box_of('C56_1')
c55_1 = pad_box_of('C55_1')

pwr_goal_box = (18.0492, 86.3994, 18.9484, 87.1995)   # C54 pad 1 on the existing PWR_IN body

# dVdt first: it is the only already-connected net here, so it keeps its corridor.
if 'C56' in MOVES:
    ok = connect_via('EFUSE_DVDT', u2_7[1], u2_7[0],
                     lambda p: lib.pt_box(p, c56_1[0]) <= .05, window_efuse,
                     width_top=.254, width_bot=.254, label='U2 pad 7 (dVdt)')
    if not ok:
        failures.append({'target': 'U2_7', 'reason': 'no dVdt route found after moving C56'})
    shapes_now = build(MOVES, plan_vias, plan_tracks, DELETE_NETS)

ok = connect_via('PWR_IN', u2_5[1], u2_5[0],
                 lambda p: lib.pt_box(p, pwr_goal_box) <= .05, window_efuse, label='U2 pad 5 (PWR_IN)')
if not ok:
    failures.append({'target': 'U2_5', 'reason': 'no PWR_IN route found'})

shapes_now = build(MOVES, plan_vias, plan_tracks, DELETE_NETS)
ok = connect_via('5V_MAIN', u2_6[1], u2_6[0],
                 lambda p: lib.pt_box(p, c55_1[0]) <= .05, window_efuse, label='U2 pad 6 (5V_MAIN)')
if not ok:
    failures.append({'target': 'U2_6', 'reason': 'no 5V_MAIN route found'})

# ------------------------------------------------------------------ GND stitches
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


def stitch(net, pt, box, tag, window, width=.3):
    half = math.hypot(box[2] - box[0], box[3] - box[1]) / 2
    for radius in [round(half + .16 + i * .05, 3) for i in range(30)]:
        for angle in range(0, 360, 5):
            a = math.radians(angle)
            cand = (round(pt[0] + radius * math.cos(a), 4), round(pt[1] + radius * math.sin(a), 4))
            if not lib.clear_at(shapes_now, cand, net)[0]:
                continue
            if any(v['net'] != net and math.dist(cand, (v['x'], v['y'])) < .762 for v in plan_vias):
                continue
            if lib.clear_track(shapes_now, pt, cand, 1, width, net)[0]:
                _accept(cand, [{'a': pt, 'b': cand}], tag)
                return True, f'via {cand} r={radius} straight'
            for mid in [(cand[0], pt[1]), (pt[0], cand[1])]:
                if (lib.clear_track(shapes_now, pt, mid, 1, width, net)[0]
                        and lib.clear_track(shapes_now, mid, cand, 1, width, net)[0]):
                    _accept(cand, [{'a': pt, 'b': mid}, {'a': mid, 'b': cand}], tag)
                    return True, f'via {cand} r={radius} L-route'
        path = maze(shapes_now, net, 1, width, window, cells_in(box, window),
                    lambda p, _r=radius, _p=pt: abs(math.dist(p, _p) - _r) <= .06)
        if path:
            end = path[-1]
            if lib.clear_at(shapes_now, end, net)[0] and not any(
                    v['net'] != net and math.dist(end, (v['x'], v['y'])) < .762 for v in plan_vias):
                full = smooth_path([pt] + path, 'GND', 1, width)
                segs = [{'a': a2, 'b': b2} for a2, b2 in zip(full, full[1:]) if math.dist(a2, b2) > .001]
                if segs and all(lib.clear_track(shapes_now, s['a'], s['b'], 1, width, net)[0] for s in segs):
                    _accept(end, segs, tag)
                    return True, f'via {end} r={radius} maze ({len(segs)} segments)'
    return False, 'no clear via site'


def _accept(cand, segs, tag):
    plan_vias.append({'net': 'GND', 'x': cand[0], 'y': cand[1], 'why': tag})
    for s in segs:
        plan_tracks.append({'net': 'GND', 'layer': 1, 'width': .3, 'a': s['a'], 'b': s['b'], 'why': tag})


shapes_now = build(MOVES, plan_vias, plan_tracks, DELETE_NETS)

open_gnd_labels = set()
for o in gnd_opens:
    dist, p, c = gnd_pad_near(o['x'], o['y'])
    if p is not None:
        open_gnd_labels.add(f"{c['designator']}_{p['n']}")

solved_shapes = [s for s in shapes_now
                 if s.net == 'GND' and s.kind == 'pad' and s.label not in open_gnd_labels]


def anchor(label):
    """Pad box and centre with any planned component move applied."""
    d, n = label.rsplit('_', 1)
    for c in live['components']:
        if c['designator'] == d:
            for p in c['pads']:
                if str(p['n']) == n:
                    delta = MOVES.get(d, (0, 0))
                    box = lib.pad_box(p, delta)
                    return box, ((box[0] + box[2]) / 2, (box[1] + box[3]) / 2)
    raise KeyError(label)


def connect_to_solved(pt, box, window, tag, width=.3):
    local = filter_shapes(solved_shapes, window)
    if not local:
        return None
    path = maze(shapes_now, 'GND', 1, width, window, cells_in(box, window),
                lambda p: any((lib.pt_box(p, s.box) <= .06 if s.kind == 'pad'
                               else lib.pt_seg(p, s.seg) <= .06) for s in local))
    if not path:
        return None
    full = smooth_path([pt] + path, 'GND', 1, width)
    segs = [{'net': 'GND', 'layer': 1, 'width': width, 'a': a, 'b': b, 'why': tag}
            for a, b in zip(full, full[1:]) if math.dist(a, b) > .001]
    for s in segs:
        if not lib.clear_track(shapes_now, s['a'], s['b'], 1, width, 'GND')[0]:
            return None
    return segs


def solved_pad(label, box):
    return lib.Shape('pad', 'GND', {1}, label, box=box)


jobs = []
for o in gnd_opens:
    if o['type'] == 'Via':
        continue
    dist, p, c = gnd_pad_near(o['x'], o['y'])
    if p is None:
        failures.append({'target': o['obj'], 'reason': 'no GND pad within 1.2 mm'})
        continue
    if p['layer'] == 12:
        continue
    jobs.append((o, f"{c['designator']}_{p['n']}"))
jobs.sort(key=lambda j: (j[0]['x'], j[0]['y']))

for o, label in jobs:
    box, pt = anchor(label)
    win = (pt[0] - 5, pt[1] - 5, pt[0] + 5, pt[1] + 5)
    segs = connect_to_solved(pt, box, win, f'{o["obj"]} return tie to solved ground')
    if segs:
        plan_tracks.extend(segs)
        solved_shapes.append(solved_pad(label, box))
        report['steps'].append({'target': o['obj'], 'method': 'chain to solved ground',
                                'segments': len(segs)})
        continue
    ok, why = stitch('GND', pt, box, f'return stitch for {o["obj"]} ({label})', win)
    report['steps'].append({'target': o['obj'], 'method': 'gnd stitch', 'result': why})
    if not ok:
        failures.append({'target': o['obj'], 'reason': why})
    else:
        solved_shapes.append(solved_pad(label, box))

# orphan GND vias: tie to the nearest connected GND copper
for (vx, vy), tag in {(101.55, 52.72): 'e389', (101.55, 59.67): 'e390', (111.94, 77.14): 'e397'}.items():
    win = (vx - 4, vy - 4, vx + 4, vy + 4)
    local = filter_shapes(solved_shapes + [s for s in shapes_now if s.kind == 'track' and s.net == 'GND'], win)
    if not local:
        failures.append({'target': tag, 'reason': 'no connected GND copper in the window'})
        continue
    path = maze(shapes_now, 'GND', 1, .3, win, cells_in((vx - .05, vy - .05, vx + .05, vy + .05), win),
                lambda p: any((lib.pt_box(p, s.box) <= .06 if s.kind == 'pad'
                               else lib.pt_seg(p, s.seg) <= .06) for s in local))
    if not path:
        failures.append({'target': tag, 'reason': 'no maze path to connected GND copper'})
        continue
    full = smooth_path([(vx, vy)] + path, 'GND', 1, .3)
    segs = [{'net': 'GND', 'layer': 1, 'width': .3, 'a': a, 'b': b, 'why': f'{tag} return tie'}
            for a, b in zip(full, full[1:]) if math.dist(a, b) > .001]
    if not all(lib.clear_track(shapes_now, s['a'], s['b'], 1, .3, 'GND')[0] for s in segs):
        failures.append({'target': tag, 'reason': 'maze path failed re-verification'})
        continue
    plan_tracks.extend(segs)
    report['steps'].append({'target': tag, 'method': 'tied to connected GND copper', 'segments': len(segs)})

# ------------------------------------------------------------------ U7 supply
u7_report = []
for label in ['U7_6', 'U7_14']:
    box, pt = pad_box_of(label)
    routed = False
    for wt, wb, span in ((.4, .6, 6), (.254, .5, 9), (.254, .4, 12)):
        shapes_now = build(MOVES, plan_vias, plan_tracks, DELETE_NETS)
        win = (pt[0] - span, pt[1] - span, pt[0] + span, pt[1] + span)
        if connect_via('5V_MAIN', pt, box,
                       lambda p: near_shape(p, shapes_now, '5V_MAIN', .02, skip=(label,)),
                       win, width_top=wt, width_bot=wb, label=f'{label} (5V_MAIN) w={wt}'):
            routed = True
            break
    u7_report.append({'pad': label, 'routed': routed})
    if not routed:
        failures.append({'target': label, 'reason': 'no 5V_MAIN route found at .4/.254 mm'})

# ------------------------------------------------------------------ verify
all_vias = plan_vias
all_tracks = plan_tracks
world = build(MOVES, all_vias, all_tracks, DELETE_NETS)
bad = lib.violations(world)

out = {'moves': MOVES, 'delete_nets': sorted(DELETE_NETS), 'failures': failures,
       'u7_supply': u7_report, 'steps': report['steps'],
       'counts': {'vias': len(all_vias), 'tracks': len(all_tracks),
                  'track_length_mm': round(sum(math.dist(t['a'], t['b']) for t in all_tracks), 2)},
       'verified_violations': bad}
(root / '05_2_local_repair_plan.json').write_text(json.dumps({**out, 'vias': all_vias, 'tracks': all_tracks}, indent=2) + '\n', encoding='utf-8')


# ------------------------------------------------------------------ emit JS
def emit_js():
    board = '4f1e3261a2e5879a'
    rot = lambda v: round(v / mm, 6)
    lines = [
        "// Focused local phase-5.2 repairs: eFuse escapes, U7 supply, GND return stitching.",
        "// Planned and clearance-verified against the live copper; do not replay blindly.",
        f"const board='{board}';",
        "if((await eda.dmt_SelectControl.getCurrentDocumentInfo())?.uuid!==board)throw Error('Wrong PCB');",
        f"const moves={json.dumps({d: [rot(x), rot(y)] for d, (x, y) in MOVES.items()})};",
        f"const expected={json.dumps({c['designator']: [round(c['x'], 3), round(c['y'], 3)] for c in live['components'] if c['designator'] in MOVES})};",
        "const all=await eda.pcb_PrimitiveComponent.getAll();",
        "for(const [d,dv] of Object.entries(moves)){const c=all.find(x=>x.getState_Designator()===d);"
        "if(!c)throw Error('Missing '+d);"
        "const e=expected[d];if(Math.abs(c.getState_X()-e[0])>.1||Math.abs(c.getState_Y()-e[1])>.1)"
        "throw Error('Unexpected pose for '+d+': '+c.getState_X()+','+c.getState_Y());"
        "c.__delta=dv;}",
        f"const oldDVDT={json.dumps([t['id'] for t in live['tracks'] if t['net'] == 'EFUSE_DVDT'])};",
        "const existing=new Set((await eda.pcb_PrimitiveLine.getAll()).map(p=>p.getState_PrimitiveId()));",
        "const toDelete=oldDVDT.filter(id=>existing.has(id));",
        f"const vias={json.dumps([[v['net'], rot(v['x']), rot(v['y'])] for v in all_vias])};",
        f"const tracks={json.dumps([[t['net'], t['layer'], rot(t['a'][0]), rot(t['a'][1]), rot(t['b'][0]), rot(t['b'][1]), rot(t['width'])] for t in all_tracks])};",
        "const report={deletedDVDT:[],moved:[],vias:[],tracks:[],errors:[],rebuilds:[]};",
        "if(toDelete.length&&!await eda.pcb_PrimitiveLine.delete(toDelete))report.errors.push('old dVdt delete failed');",
        "else report.deletedDVDT=toDelete;",
        "for(const c of all){if(!c.__delta)continue;",
        " const nx=c.getState_X()+c.__delta[0], ny=c.getState_Y()+c.__delta[1];",
        " if(!await eda.pcb_PrimitiveComponent.modify(c.getState_PrimitiveId(),{x:nx,y:ny}))report.errors.push('move failed '+c.getState_Designator());",
        " else report.moved.push(c.getState_Designator());}",
        "for(const [net,x,y] of vias){",
        " try{const v=await eda.pcb_PrimitiveVia.create(net,x,y,.305/.0254,.61/.0254);",
        "  if(v)report.vias.push(v.getState_PrimitiveId()); else report.errors.push('via null '+net+' '+x+','+y);}",
        " catch(e){report.errors.push('via '+net+' '+x+','+y+': '+e.message);}}",
        "for(const [net,layer,x1,y1,x2,y2,w] of tracks){",
        " try{const p=await eda.pcb_PrimitiveLine.create(net,layer,x1,y1,x2,y2,w);",
        "  if(p)report.tracks.push(p.getState_PrimitiveId()); else report.errors.push('line null '+net+' '+x1+','+y1);}",
        " catch(e){report.errors.push('line '+net+' '+x1+','+y1+': '+e.message);}}",
        "for(const p of await eda.pcb_PrimitivePour.getAll())report.rebuilds.push(!!await p.rebuildCopperRegion());",
        "const drc=await eda.pcb_Drc.check(true,false,true);",
        "return {report,drcSummary:drc.map(c=>({name:c.name,count:c.list.reduce((n,g)=>n+g.list.length,0)}))};",
    ]
    (root / '05_2_local_repairs.js').write_text('\n'.join(lines) + '\n', encoding='utf-8')


emit_js()
print(json.dumps({k: out[k] for k in ['counts', 'failures', 'u7_supply']}, indent=1))
print('violations:', len(bad))
for v in bad[:10]:
    print('  ', v)
print('steps:')
for s in report['steps']:
    print('  ', s)

"""Plan and verify the local phase-5.2 repairs before any editor edit.

Designs focused local copper (eFuse escapes, U7 supply, GND stitching),
checks every proposed element against all existing foreign copper with the
native DRC clearances, and emits a guarded execute_js file plus a report.

Local analysis only; performs no edits.
"""
import json
import math
from collections import deque
from pathlib import Path

root = Path(__file__).parent
live = json.loads((root / '05_2_postcleanup_snapshot.json').read_text(encoding='utf-8-sig'))
mm = .0254
DRC_MM = .254

CL = .16          # copper-to-copper clearance used for planning (native DRC minimum is .152)
CL_TRACK = .12    # track-to-track minimum is .102
HOLE = .20        # hole-to-hole minimum is .176
EDGE = .40
BOARD = (0.0, 0.0, 208.0, 103.0)


def pad_box(p, delta=None):
    x, y = p['x'] * mm, p['y'] * mm
    if delta:
        x, y = x + delta[0], y + delta[1]
    shape = p['shape']
    if shape[0] == 'POLYGON':
        nums = [v * mm for v in shape[1] if isinstance(v, (int, float))]
        xs, ys = nums[::2], nums[1::2]
        return (min(xs), min(ys), max(xs), max(ys))
    w, h = shape[1] * mm, shape[2] * mm
    if round(p['rot']) % 180:
        w, h = h, w
    return (x - w / 2, y - h / 2, x + w / 2, y + h / 2)


# ---------------------------------------------------------------- geometry
def pt_seg(p, s):
    (x1, y1), (x2, y2) = s
    dx, dy = x2 - x1, y2 - y1
    l2 = dx * dx + dy * dy
    t = 0.0 if l2 == 0 else max(0.0, min(1.0, ((p[0] - x1) * dx + (p[1] - y1) * dy) / l2))
    return math.dist(p, (x1 + t * dx, y1 + t * dy))


def seg_seg(s1, s2):
    pts = [s1[0], s1[1], s2[0], s2[1]]
    if segs_intersect(s1[0], s1[1], s2[0], s2[1]):
        return 0.0
    return min(pt_seg(pts[0], s2), pt_seg(pts[1], s2), pt_seg(pts[2], s1), pt_seg(pts[3], s1))


def segs_intersect(a, b, c, d):
    def cross(o, p, q):
        return (p[0] - o[0]) * (q[1] - o[1]) - (p[1] - o[1]) * (q[0] - o[0])
    d1, d2 = cross(c, d, a), cross(c, d, b)
    d3, d4 = cross(a, b, c), cross(a, b, d)
    return ((d1 > 0) != (d2 > 0)) and ((d3 > 0) != (d4 > 0))


def pt_box(p, b):
    dx = max(b[0] - p[0], p[0] - b[2], 0.0)
    dy = max(b[1] - p[1], p[1] - b[3], 0.0)
    return math.hypot(dx, dy)


def box_box(a, b):
    return math.hypot(max(a[0] - b[2], b[0] - a[2], 0.0), max(a[1] - b[3], b[1] - a[3], 0.0))


def seg_box(s, b):
    corners = [(b[0], b[1]), (b[2], b[1]), (b[0], b[3]), (b[2], b[3])]
    for p in (s[0], s[1]):
        if b[0] <= p[0] <= b[2] and b[1] <= p[1] <= b[3]:
            return 0.0
    best = min(pt_seg(c, s) for c in corners)
    edges = [(corners[0], corners[1]), (corners[1], corners[3]), (corners[3], corners[2]), (corners[2], corners[0])]
    for e in edges:
        if segs_intersect(s[0], s[1], e[0], e[1]):
            return 0.0
        best = min(best, pt_seg(s[0], e), pt_seg(s[1], e))
    return best


class Shape:
    __slots__ = ('net', 'layers', 'box', 'seg', 'pt', 'r', 'label', 'kind', 'hole')

    def __init__(self, kind, net, layers, label, box=None, seg=None, pt=None, r=0.0, hole=None):
        self.kind, self.net, self.layers, self.label = kind, net, layers, label
        self.box, self.seg, self.pt, self.r, self.hole = box, seg, pt, r, hole


def build_world(moves=None, extra_vias=(), extra_tracks=()):
    """Existing copper, with moved components re-placed and planned copper added."""
    moves = moves or {}
    shapes = []
    for c in live['components']:
        delta = moves.get(c['designator'])
        for p in c['pads']:
            layers = {1, 2} if p['layer'] == 12 else {p['layer']}
            box = pad_box(p, delta)
            hole = min(box[2] - box[0], box[3] - box[1]) * .6 if p['layer'] == 12 else None
            shapes.append(Shape('pad', p['net'], layers, f"{c['designator']}_{p['n']}", box=box, hole=hole))
    for t in live['tracks']:
        shapes.append(Shape('track', t['net'], {t['layer']}, t['id'],
                            seg=((t['x1'] * mm, t['y1'] * mm), (t['x2'] * mm, t['y2'] * mm)),
                            r=t['width'] * mm / 2))
    for v in live['vias']:
        shapes.append(Shape('via', v['net'], {1, 2}, v['id'],
                            pt=(v['x'] * mm, v['y'] * mm), r=v['diameter'] * mm / 2,
                            hole=v['drill'] * mm))
    for spec in extra_vias:
        shapes.append(Shape('via', spec['net'], {1, 2}, 'PLANVIA_' + spec['net'],
                            pt=(spec['x'], spec['y']), r=.305, hole=.305))
    for spec in extra_tracks:
        shapes.append(Shape('track', spec['net'], {spec['layer']}, 'PLANTRACK_' + spec['net'],
                            seg=(tuple(spec['a']), tuple(spec['b'])), r=spec['width'] / 2))
    return shapes


def violations(shapes, kinds=('via', 'track')):
    """Clearance failures among planned elements (any pair where one is planned)."""
    bad = []
    planned = [s for s in shapes if s.label.startswith('PLAN')]
    for i, a in enumerate(planned):
        for b in shapes:
            if a is b or b.label.startswith('PLAN') and shapes.index(b) <= shapes.index(a):
                continue
            if b.net == a.net and b.net:
                continue
            if not (a.layers & b.layers):
                continue
            if b.kind == 'slot':
                need = EDGE
                if a.kind == 'via':
                    got = pt_box(a.pt, b.box) - a.r
                elif a.kind == 'track':
                    got = seg_box(a.seg, b.box) - a.r
                else:
                    got = box_box(a.box, b.box)
                if got < need:
                    bad.append({'planned': f'{a.kind} {a.net}', 'against': f'slot keepout {b.label}',
                                'need_mm': round(need, 3), 'got_mm': round(got, 3),
                                'at': [round(v, 3) for v in (a.pt or a.seg[0])]})
                continue
            if a.kind == 'via' and b.kind == 'via':
                need, got = CL, math.dist(a.pt, b.pt) - a.r - b.r
            elif a.kind == 'via' and b.kind == 'track':
                need, got = CL, pt_seg(a.pt, b.seg) - a.r - b.r
            elif a.kind == 'via' and b.kind == 'pad':
                need, got = CL, pt_box(a.pt, b.box) - a.r
            elif a.kind == 'track' and b.kind == 'pad':
                need, got = CL, seg_box(a.seg, b.box) - a.r
            elif a.kind == 'track' and b.kind == 'track':
                need, got = CL_TRACK, seg_seg(a.seg, b.seg) - a.r - b.r
            elif a.kind == 'track' and b.kind == 'via':
                need, got = CL, pt_seg(b.pt, a.seg) - b.r - a.r
            else:
                continue
            if got < need:
                bad.append({'planned': f'{a.kind} {a.net}', 'against': f'{b.kind} {b.net} {b.label}',
                            'need_mm': round(need, 3), 'got_mm': round(got, 3),
                            'at': [round(v, 3) for v in (a.pt or a.seg[0])]})
            if a.hole and b.hole and a.kind == 'via' and b.kind == 'via':
                got2 = math.dist(a.pt, b.pt) - a.hole / 2 - b.hole / 2
                if got2 < HOLE:
                    bad.append({'planned': f'hole {a.net}', 'against': f'hole {b.label}',
                                'need_mm': HOLE, 'got_mm': round(got2, 3),
                                'at': [round(v, 3) for v in a.pt]})
    return bad


def clear_at(shapes, pt, net, r=.305, layers=(1, 2), clearance=CL):
    for b in shapes:
        if b.net == net:
            continue
        if b.kind == 'slot':
            if pt_box(pt, b.box) - r < EDGE:
                return False, f'slot keepout {b.label}'
            continue
        if not (set(layers) & b.layers):
            continue
        if b.kind == 'pad':
            got = pt_box(pt, b.box) - r
        elif b.kind == 'track':
            got = pt_seg(pt, b.seg) - r - b.r
        elif b.kind == 'via':
            got = math.dist(pt, b.pt) - r - b.r
            if b.hole and math.dist(pt, b.pt) - .305 / 2 - b.hole / 2 < HOLE:
                return False, f'hole {b.label}'
        else:
            continue
        if got < clearance:
            return False, f'{b.kind} {b.net} {b.label} gap {got:.3f}'
    return True, ''


def clear_track(shapes, a, b, layer, width, net):
    r = width / 2
    seg = (tuple(a), tuple(b))
    if min(a[0], b[0]) - r < EDGE or min(a[1], b[1]) - r < EDGE:
        return False, 'board edge'
    if max(a[0], b[0]) + r > BOARD[2] - EDGE or max(a[1], b[1]) + r > BOARD[3] - EDGE:
        return False, 'board edge'
    for o in shapes:
        if o.net == net or layer not in o.layers:
            continue
        if o.kind == 'slot':
            if seg_box(seg, o.box) - r < EDGE:
                return False, f'slot keepout {o.label}'
            continue
        if o.kind == 'pad':
            need, got = CL, seg_box(seg, o.box) - r
        elif o.kind == 'track':
            need, got = CL_TRACK, seg_seg(seg, o.seg) - r - o.r
        elif o.kind == 'via':
            need, got = CL, pt_seg(o.pt, seg) - r - o.r
        else:
            continue
        if got < need:
            return False, f'{o.kind} {o.net} {o.label} gap {got:.3f}'
    return True, ''


# ---------------------------------------------------------------- maze fallback
def maze(shapes, start_box, goal_test, layer, width, net, window):
    x0, y0, x1, y1 = window
    step = .1
    nx, ny = int((x1 - x0) / step) + 1, int((y1 - y0) / step) + 1
    free = {}
    for i in range(nx):
        for j in range(ny):
            pt = (x0 + i * step, y0 + j * step)
            ok, _ = clear_track(shapes, pt, pt, layer, width, net)
            free[(i, j)] = ok
    def cells_in(box):
        return [(i, j) for i in range(nx) for j in range(ny)
                if box[0] - step <= x0 + i * step <= box[2] + step
                and box[1] - step <= y0 + j * step <= box[3] + step]
    starts = [c for c in cells_in(start_box) if free[c]]
    if not starts:
        return None
    prev = {c: None for c in starts}
    queue = deque(starts)
    goal = None
    while queue:
        cur = queue.popleft()
        pt = (x0 + cur[0] * step, y0 + cur[1] * step)
        if goal_test(pt):
            goal = cur
            break
        for di, dj in ((1, 0), (-1, 0), (0, 1), (0, -1), (1, 1), (1, -1), (-1, 1), (-1, -1)):
            nxt = (cur[0] + di, cur[1] + dj)
            if nxt in prev or not free.get(nxt):
                continue
            if di and dj:
                if not (free.get((cur[0] + di, cur[1])) and free.get((cur[0], cur[1] + dj))):
                    continue
            prev[nxt] = cur
            queue.append(nxt)
    if goal is None:
        return None
    path, node = [], goal
    while node is not None:
        path.append((round(x0 + node[0] * step, 3), round(y0 + node[1] * step, 3)))
        node = prev[node]
    return path[::-1]


def simplify(path):
    """Collapse collinear runs in a maze path."""
    res = [path[0]]
    for p in path[1:]:
        if len(res) >= 2:
            a, b = res[-2], res[-1]
            if (a[0] == b[0] == p[0]) or (a[1] == b[1] == p[1]):
                res[-1] = p
                continue
        res.append(p)
    return res

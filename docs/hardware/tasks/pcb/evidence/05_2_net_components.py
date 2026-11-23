"""Extract same-net copper components from the live snapshot.

Tracks, pads and vias only. Ground pours are not modelled, so GND results are
reported separately and a GND pad absent from the open list is pour-connected.
Local analysis only; performs no edits.
"""
import json
import math
from pathlib import Path

root = Path(__file__).parent
live = json.loads((root / '05_2_postcleanup_snapshot.json').read_text(encoding='utf-8-sig'))
mm = .0254
TOL = .01


def pad_box(p):
    x, y = p['x'] * mm, p['y'] * mm
    shape = p['shape']
    if shape[0] == 'POLYGON':
        nums = [v * mm for v in shape[1] if isinstance(v, (int, float))]
        xs, ys = nums[::2], nums[1::2]
        return (min(xs), min(ys), max(xs), max(ys))
    w, h = shape[1] * mm, shape[2] * mm
    if round(p['rot']) % 180:
        w, h = h, w
    return (x - w / 2, y - h / 2, x + w / 2, y + h / 2)


class Obj:
    __slots__ = ('kind', 'net', 'layers', 'box', 'seg', 'pt', 'r', 'id', 'label')

    def __init__(self, kind, net, layers, id, label, box=None, seg=None, pt=None, r=0.0):
        self.kind, self.net, self.layers, self.id, self.label = kind, net, layers, id, label
        self.box, self.seg, self.pt, self.r = box, seg, pt, r


def build():
    objects = []
    for c in live['components']:
        for p in c['pads']:
            layers = {1, 2} if p['layer'] == 12 else {p['layer']}
            objects.append(Obj('pad', p['net'], layers, p['id'], f"{c['designator']}_{p['n']}", box=pad_box(p)))
    for t in live['tracks']:
        objects.append(Obj('track', t['net'], {t['layer']}, t['id'], t['id'],
                           seg=((t['x1'] * mm, t['y1'] * mm), (t['x2'] * mm, t['y2'] * mm)),
                           r=t['width'] * mm / 2))
    for v in live['vias']:
        objects.append(Obj('via', v['net'], {1, 2}, v['id'], v['id'],
                           pt=(v['x'] * mm, v['y'] * mm), r=v['diameter'] * mm / 2))
    return objects


def box_box(a, b):
    dx = max(a[0] - b[2], b[0] - a[2], 0.0)
    dy = max(a[1] - b[3], b[1] - a[3], 0.0)
    return math.hypot(dx, dy)


def pt_box(p, b):
    dx = max(b[0] - p[0], p[0] - b[2], 0.0)
    dy = max(b[1] - p[1], p[1] - b[3], 0.0)
    return math.hypot(dx, dy)


def pt_seg(p, s):
    (x1, y1), (x2, y2) = s
    dx, dy = x2 - x1, y2 - y1
    l2 = dx * dx + dy * dy
    t = 0.0 if l2 == 0 else max(0.0, min(1.0, ((p[0] - x1) * dx + (p[1] - y1) * dy) / l2))
    return math.dist(p, (x1 + t * dx, y1 + t * dy))


def seg_seg(s1, s2):
    a, b = s1
    c, d = s2
    if segs_intersect(a, b, c, d):
        return 0.0
    return min(pt_seg(a, s2), pt_seg(b, s2), pt_seg(c, s1), pt_seg(d, s1))


def segs_intersect(a, b, c, d):
    def cross(o, p, q):
        return (p[0] - o[0]) * (q[1] - o[1]) - (p[1] - o[1]) * (q[0] - o[0])
    d1, d2 = cross(c, d, a), cross(c, d, b)
    d3, d4 = cross(a, b, c), cross(a, b, d)
    return ((d1 > 0) != (d2 > 0)) and ((d3 > 0) != (d4 > 0))


def gap(o1, o2):
    """Copper-surface separation between two same-layer objects (0 when touching)."""
    if not (o1.layers & o2.layers):
        return float('inf')
    if o1.kind == 'pad' and o2.kind == 'pad':
        return box_box(o1.box, o2.box)
    if o1.kind == 'pad' and o2.kind == 'track':
        return track_box_gap(o2, o1.box)
    if o1.kind == 'track' and o2.kind == 'pad':
        return track_box_gap(o1, o2.box)
    if o1.kind == 'track' and o2.kind == 'track':
        return max(0.0, seg_seg(o1.seg, o2.seg) - o1.r - o2.r)
    if o1.kind == 'pad' and o2.kind == 'via':
        return max(0.0, pt_box(o2.pt, o1.box) - o2.r)
    if o1.kind == 'via' and o2.kind == 'pad':
        return max(0.0, pt_box(o1.pt, o2.box) - o1.r)
    if o1.kind == 'track' and o2.kind == 'via':
        return max(0.0, pt_seg(o2.pt, o1.seg) - o1.r - o2.r)
    if o1.kind == 'via' and o2.kind == 'track':
        return max(0.0, pt_seg(o1.pt, o2.seg) - o1.r - o2.r)
    if o1.kind == 'via' and o2.kind == 'via':
        return max(0.0, math.dist(o1.pt, o2.pt) - o1.r - o2.r)
    return float('inf')


def track_box_gap(t, box):
    """Gap between a track centreline (less half width) and a pad box."""
    corners = [(box[0], box[1]), (box[2], box[1]), (box[0], box[3]), (box[2], box[3])]
    if box[0] <= t.seg[0][0] <= box[2] and box[1] <= t.seg[0][1] <= box[3]:
        return 0.0
    if box[0] <= t.seg[1][0] <= box[2] and box[1] <= t.seg[1][1] <= box[3]:
        return 0.0
    best = min(pt_seg(c, t.seg) for c in corners)
    for edge in ((corners[0], corners[1]), (corners[1], corners[3]), (corners[3], corners[2]), (corners[2], corners[0])):
        if segs_intersect(t.seg[0], t.seg[1], edge[0], edge[1]):
            return 0.0
        best = min(best, min(pt_seg(t.seg[0], edge), pt_seg(t.seg[1], edge)))
    return max(0.0, best - t.r)


def components(objects, net):
    subset = [o for o in objects if o.net == net]
    parent = list(range(len(subset)))

    def find(i):
        while parent[i] != i:
            parent[i] = parent[parent[i]]
            i = parent[i]
        return i

    def union(i, j):
        ri, rj = find(i), find(j)
        if ri != rj:
            parent[max(ri, rj)] = min(ri, rj)

    for i in range(len(subset)):
        for j in range(i + 1, len(subset)):
            if gap(subset[i], subset[j]) <= TOL:
                union(i, j)
    groups = {}
    for i, o in enumerate(subset):
        groups.setdefault(find(i), []).append(o)
    return sorted(groups.values(), key=len, reverse=True)


if __name__ == '__main__':
    objects = build()
    nets = ['PWR_IN', '5V_MAIN', '3V3_PANEL', 'VBUS_PORT', 'USB_DP', 'USB_DN', 'USB_SHIELD', 'EFUSE_DVDT',
            'EFUSE_ILM', 'EFUSE_OVLO', 'EFUSE_EN', 'G0_PB12_EFUSE_EN', '3V3_SEED']
    report = {}
    for net in nets:
        groups = components(objects, net)
        report[net] = [{'members': len(g), 'labels': sorted(o.label for o in g)[:14],
                        'anchors_mm': [[round(v, 2) for v in (o.pt or (o.seg[0] if o.seg else o.box[:2]))]
                                       for o in g[:6]]}
                       for g in groups]
        print(f"=== {net}: {len(groups)} component(s) of sizes {[len(g) for g in groups]}")
        for gi, g in enumerate(groups[:4]):
            print(f"   [{gi}] n={len(g)}: " + ', '.join(sorted(o.label for o in g)[:16]))
    (root / '05_2_net_components.json').write_text(json.dumps(report, indent=2) + '\n', encoding='utf-8')

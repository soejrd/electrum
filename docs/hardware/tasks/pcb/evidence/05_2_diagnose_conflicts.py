"""Diagnose the native clearance errors after the local repair.

Checks the newly added copper and the two moved components against all other
copper with the native DRC limits, including pad/via/hole cases the first
planner pass did not model.

Local analysis only; performs no edits.
"""
import json
import math
from pathlib import Path

root = Path(__file__).parent
before = json.loads((root / '05_2_postcleanup_snapshot.json').read_text(encoding='utf-8-sig'))
after = json.loads((root / '05_2_repair1_snapshot.json').read_text(encoding='utf-8-sig'))
plan = json.loads((root / '05_2_local_repair_plan.json').read_text())
mm = .0254

NEW_TRACKS = {t['id'] for t in after['tracks']} - {t['id'] for t in before['tracks']}
NEW_VIAS = {v['id'] for v in after['vias']} - {v['id'] for v in before['vias']}
MOVED = {'C56', 'R28'}
print(f'new tracks {len(NEW_TRACKS)}, new vias {len(NEW_VIAS)}')


def pad_box(p):
    x, y = p['x'] * mm, p['y'] * mm
    s = p['shape']
    if s[0] == 'POLYGON':
        nums = [v * mm for v in s[1] if isinstance(v, (int, float))]
        xs, ys = nums[::2], nums[1::2]
        return (min(xs), min(ys), max(xs), max(ys))
    w, h = s[1] * mm, s[2] * mm
    if round(p['rot']) % 180:
        w, h = h, w
    return (x - w / 2, y - h / 2, x + w / 2, y + h / 2)


def pt_seg(p, s):
    (x1, y1), (x2, y2) = s
    dx, dy = x2 - x1, y2 - y1
    l2 = dx * dx + dy * dy
    t = 0.0 if l2 == 0 else max(0.0, min(1.0, ((p[0] - x1) * dx + (p[1] - y1) * dy) / l2))
    return math.dist(p, (x1 + t * dx, y1 + t * dy))


def seg_seg(s1, s2):
    def cross(o, p, q):
        return (p[0] - o[0]) * (q[1] - o[1]) - (p[1] - o[1]) * (q[0] - o[0])
    a, b = s1
    c, d = s2
    if ((cross(c, d, a) > 0) != (cross(c, d, b) > 0)) and ((cross(a, b, c) > 0) != (cross(a, b, d) > 0)):
        return 0.0
    return min(pt_seg(a, s2), pt_seg(b, s2), pt_seg(c, s1), pt_seg(d, s1))


def pt_box(p, b):
    return math.hypot(max(b[0] - p[0], p[0] - b[2], 0.0), max(b[1] - p[1], p[1] - b[3], 0.0))


def seg_box(s, b):
    corners = [(b[0], b[1]), (b[2], b[1]), (b[0], b[3]), (b[2], b[3])]
    if any(b[0] <= p[0] <= b[2] and b[1] <= p[1] <= b[3] for p in s):
        return 0.0
    best = min(pt_seg(c, s) for c in corners)
    for e in [(corners[0], corners[1]), (corners[1], corners[3]), (corners[3], corners[2]), (corners[2], corners[0])]:
        if seg_seg(s, e) == 0.0:
            return 0.0
        best = min(best, pt_seg(s[0], e), pt_seg(s[1], e))
    return best


# Obstacles: everything, with the moved components placed at their new poses.
obstacles = []
for c in after['components']:
    for p in c['pads']:
        obstacles.append(('pad', p['net'], f"{c['designator']}_{p['n']}",
                          pad_box(p), None, None,
                          {1, 2} if p['layer'] == 12 else {p['layer']}))
for t in after['tracks']:
    obstacles.append(('track', t['net'], t['id'], None,
                      ((t['x1'] * mm, t['y1'] * mm), (t['x2'] * mm, t['y2'] * mm)),
                      t['width'] * mm / 2, {t['layer']}))
for v in after['vias']:
    obstacles.append(('via', v['net'], v['id'], None, (v['x'] * mm, v['y'] * mm),
                      v['diameter'] * mm / 2, {1, 2}))

new_tracks = {t['id']: t for t in after['tracks'] if t['id'] in NEW_TRACKS}
new_vias = {v['id']: v for v in after['vias'] if v['id'] in NEW_VIAS}

CL = {'trackTrack': .102, 'padTrack': .152, 'viaPad': .152, 'holeCopper': .176, 'copper': .254, 'edge': .3}
violations = []


def check(kind, net, label, box, seg, r, layers):
    for okind, onet, olabel, obox, oseg, orr, olayers in obstacles:
        if olabel == label:
            continue
        if onet == net and onet:
            continue
        if not (layers & olayers):
            continue
        if kind == 'track' and okind == 'track':
            need, got = CL['trackTrack'], seg_seg(seg, oseg) - r - orr
            note = 'track-track'
        elif kind == 'track' and okind == 'pad':
            need, got = CL['padTrack'], seg_box(seg, obox) - r
            note = 'track-pad'
        elif kind == 'pad' and okind == 'track':
            need, got = CL['padTrack'], seg_box(oseg, box)
            note = 'pad-track'
        elif kind == 'track' and okind == 'via':
            need, got = CL['viaPad'], pt_seg(oseg, seg) - r - orr
            note = 'track-via'
        elif kind == 'via' and okind == 'track':
            need, got = CL['viaPad'], pt_seg(seg, oseg) - r - orr
            note = 'via-track'
        elif kind == 'via' and okind == 'pad':
            need, got = CL['viaPad'], pt_box(seg, obox) - r
            note = 'via-pad'
        elif kind == 'pad' and okind == 'via':
            need, got = CL['viaPad'], pt_box(oseg, box) - r
            note = 'pad-via'
        elif kind == 'via' and okind == 'via':
            need, got = CL['viaPad'], math.dist(seg, oseg) - r - orr
            note = 'via-via'
        else:
            continue
        if got < need - 1e-9:
            where = [round((box[0] + box[2]) / 2, 3), round((box[1] + box[3]) / 2, 3)] if kind == 'pad' \
                else [round(v, 3) for v in (seg if kind == 'via' else seg[0])]
            violations.append({'new': label, 'net': net, 'kind': kind, 'against_kind': okind,
                               'against': olabel, 'rule': note, 'need': round(need, 3),
                               'got': round(got, 3), 'at': where})


for tid, t in new_tracks.items():
    check('track', t['net'], tid, None, ((t['x1'] * mm, t['y1'] * mm), (t['x2'] * mm, t['y2'] * mm)),
          t['width'] * mm / 2, {t['layer']})
for vid, v in new_vias.items():
    check('via', v['net'], vid, None, (v['x'] * mm, v['y'] * mm), v['diameter'] * mm / 2, {1, 2})
for c in after['components']:
    if c['designator'] not in MOVED:
        continue
    for p in c['pads']:
        check('pad', p['net'], p['id'], pad_box(p), None, 0,
              {1, 2} if p['layer'] == 12 else {p['layer']})

print(f'violations: {len(violations)}')
for v in sorted(violations, key=lambda v: v['got'])[:25]:
    print('  ', json.dumps(v, ensure_ascii=True))
(root / '05_2_repair1_conflicts.json').write_text(json.dumps(violations, indent=2) + '\n', encoding='utf-8')

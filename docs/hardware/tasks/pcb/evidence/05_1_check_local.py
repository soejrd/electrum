"""Check the complete candidate against all other components before applying it."""
import contextlib
import hashlib
import io
import itertools
import json
import runpy
from pathlib import Path

root = Path(__file__).parent
with contextlib.redirect_stdout(io.StringIO()):
    model = runpy.run_path(str(root / '05_1_place_local.py'))
poses, fixed = model['poses'], model['fixed']
assert len(poses) == 277
geometry = {n: model['boxes'](n, p) for n, p in poses.items()}
findings, existing = [], []
for a, b in itertools.combinations(poses, 2):
    for x, y in itertools.product(geometry[a], geometry[b]):
        gap = .152 if x[4] == y[4] == 'pad' else .25 if 'pad' in (x[4], y[4]) else .35
        if model['overlap'](x, y, gap):
            entry = {'a': a, 'b': b, 'a_kind': x[4], 'b_kind': y[4], 'required_gap_mm': gap}
            (existing if a in fixed and b in fixed else findings).append(entry)
outside = []
for n in poses.keys() - fixed:
    for box in geometry[n]:
        if box[0] < .3 or box[1] < .3 or box[2] > 207.7 or box[3] > 102.7:
            outside.append(n)
result = {
    'complete': True, 'components': len(poses), 'fixed_components': len(fixed),
    'movable_components': len(poses) - len(fixed), 'all_proposed_on_top': True,
    'new_clearance_findings': findings, 'movable_outside_outline': outside,
    'existing_fixed_pair_findings': existing,
    'clearances_mm': {'pad_to_pad': .152, 'body_to_pad': .25, 'body_to_body': .35},
    'ground_via_reserved_square_mm': 1,
    'u3_lead_field_escape_ring_mm': .8,
    'candidate_sha256': hashlib.sha256((root / '05_1_local_candidate.json').read_bytes()).hexdigest(),
    'limitations': [
        'Body and pad bounding boxes are conservative CAD screening; native DRC/readback remains required.',
        'Existing fixed geometry and provisional OLED fastener envelopes are reported separately.',
        'Height 30 mm and OLED fastener envelope 6 mm are provisional; cable fit is unmeasured.',
        'No routing or current/thermal/impedance result is implied.',
    ],
}
(root / '05_1_local_clearance_checks.json').write_text(json.dumps(result, indent=2) + '\n')
print(json.dumps(result))
assert not findings and not outside

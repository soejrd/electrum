"""Compare catalogue solver geometry with live PCB pad coordinates; no CAD edits."""
import json
import math
import statistics
from pathlib import Path

root = Path(__file__).parent
live = json.loads((root / '05_1_live_native_geometry.json').read_text())['result']
footprints = json.loads((root / '05_1_resolved_geometry.json').read_text())
records = []
for component in live:
    footprint = footprints[component['designator']]
    by_number = {}
    for pad in footprint['pads']:
        by_number.setdefault(str(pad['pin_number']), []).append(pad)
    offsets = []
    unmatched = []
    angle = math.radians(component['rotation'])
    cosine, sine = math.cos(angle), math.sin(angle)
    for pad in component['pads']:
        candidates = by_number.get(pad['pad'], [])
        if len(candidates) != 1:
            unmatched.append(pad['pad'])
            continue
        target = candidates[0]
        dx = (pad['x'] - component['x']) * 0.0254
        dy = (pad['y'] - component['y']) * 0.0254
        local_x = dx * cosine + dy * sine
        local_y = -dx * sine + dy * cosine
        # Installed backend parser mirrors local X and shifts to its bbox centre.
        offsets.append((target['x'] + local_x, target['y'] - local_y))
    assert offsets, component['designator']
    implied = [statistics.median(row[axis] for row in offsets) for axis in range(2)]
    spread = max(max(row[axis] for row in offsets) - min(row[axis] for row in offsets) for axis in range(2))
    provided = footprint.get('sourceOriginOffset', {'x': 0, 'y': 0})
    mismatch = max(abs(implied[axis] - provided[key]) for axis, key in enumerate(('x', 'y')))
    status = 'PAD_PATTERN_MISMATCH' if spread > 0.005 else 'ORIGIN_MISMATCH' if mismatch > 0.05 else 'PAD_CENTRES_MATCH'
    records.append({
        'designator': component['designator'], 'live_footprint': component['footprint'],
        'solver_footprint_name': footprint['name'], 'status': status,
        'provided_source_origin_offset_mm': provided,
        'implied_source_origin_offset_mm': dict(zip(('x', 'y'), implied)),
        'max_offset_spread_mm': spread, 'max_origin_difference_mm': mismatch,
        'unmatched_or_ambiguous_pad_numbers': unmatched,
    })
result = {
    'pcb_uuid': '4f1e3261a2e5879a', 'checkpoint': '1r9ipbv7ahc1b6e0',
    'components_checked': len(live), 'pads_read': sum(len(c['pads']) for c in live),
    'source': 'Native readback mutation:56cf6a9e versus installed backend resolver',
    'notes': [
        'The live PCB and supplier catalogue can use different footprint origins or geometry.',
        'Encoder pads 6/7 cannot match a catalogue footprint containing duplicate pad number 6.',
        'C73 native pads are 3.5 mm apart; its catalogue device resolves a different SMD footprint.',
        'OLED catalogue MH1..MH4 are absent from native carrier pads; they must not be described as drilled carrier holes.',
        'Matching pad centres does not verify bodies, mechanical access, pad shapes, routing, or fabrication.',
        'Correct affected solver metadata before calculating or assembling another full candidate.',
    ],
    'records': records,
}
(root / '05_1_geometry_checks.json').write_text(json.dumps(result, indent=2) + '\n')
print(json.dumps({'components': len(live), 'pads': result['pads_read'], 'findings': [
    {'designator': r['designator'], 'status': r['status']} for r in records if r['status'] != 'PAD_CENTRES_MATCH'
]}))

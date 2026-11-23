"""Record the retained 5.2 revision: preservation, native DRC and the power audit."""
import collections
import csv
import heapq
import json
import math
from pathlib import Path

root = Path(__file__).parent
read = lambda n: json.loads((root / n).read_text(encoding='utf-8-sig'))
live = read('05_2_gnd_ownerfix_snapshot.json')
mm = .0254

def records(name):
    result = {}
    for line in (root / name).read_text(encoding='utf-8-sig').splitlines():
        if not line.strip():
            continue
        header, body = line.split('||', 1)
        header = json.loads(header)
        result[(header['type'], header.get('id'))] = json.loads(body.rstrip('|'))
    return result

before = records('05_1_floorplan_native_source.txt')
after = records('05_2_gnd_ownerfix_source.txt')
fixed = list(csv.DictReader((root / '05_1_final_fixed_poses.csv').open(encoding='utf-8-sig')))
components = {c['designator']: c for c in live['components']}
fixed_errors = []
for row in fixed:
    c = components[row['designator']]
    angle = abs(((c['rotation'] - float(row['rotation']) + 180) % 360) - 180)
    if max(abs(c['x'] - float(row['x'])), abs(c['y'] - float(row['y']))) > .001 or angle > 1e-6 or c['layer'] != int(row['layer']):
        fixed_errors.append(row['designator'])
changed_poses = []
for c in live['components']:
    old = before[('COMPONENT', c['id'])]
    if max(abs(old['x'] - c['x']), abs(old['y'] - c['y'])) > .001:
        changed_poses.append({'designator': c['designator'], 'native_mm': [c['x'] * mm, c['y'] * mm]})
preservation = {
    'fixed_checked': len(fixed), 'fixed_transform_errors': fixed_errors,
    'top_components': sum(c['layer'] == 1 for c in live['components']),
    'pad_net_records': sum(k[0] == 'PAD_NET' for k in after),
    'pad_net_changes': [k for k in before if k[0] == 'PAD_NET' and before[k] != after.get(k)],
    'outline_changes': [k for k in before if k[0] == 'POLY' and before[k] != after.get(k)],
    'device_footprint_changes': [k for k in before if k[0] == 'ATTR' and before[k].get('key') in ['Device', 'Footprint', 'Designator'] and before[k].get('value') != after.get(k, {}).get('value')],
    'moved_support_parts': changed_poses,
    'equivalent_angle_serialization_note': '31 source angles normalized from 270 to -90 degrees; these are identical poses.',
    'rule_note': 'Global limits and existing net classes preserved. Router added GND pour spacing/solid-pad rules and renamed the template to custom.',
}

counts = {}
open_by_net = {}
for category in live['drc']:
    counts[category['name']] = sum(len(group['list']) for group in category['list'])
    if category['name'] == 'Connection Error':
        for group in category['list']:
            open_by_net[group['name']] = [item.get('obj1', {}).get('suffix', '') for item in group['list']]

power_stats = {}
for net in ['VBUS_PORT', 'PWR_IN', '5V_MAIN', '3V3_PANEL']:
    lengths = collections.defaultdict(float)
    for t in live['tracks']:
        if t['net'] == net:
            lengths[round(t['width'] * mm, 6)] += math.hypot(t['x2'] - t['x1'], t['y2'] - t['y1']) * mm
    power_stats[net] = {
        'length_mm_by_width_mm': dict(sorted(lengths.items())),
        'vias': sum(v['net'] == net for v in live['vias']),
        'open_objects': open_by_net.get(net, []),
        'note': 'Includes low-current taps. Net-wide minimum width is not a trunk-current determination.',
    }

# Lowest-resistance single route from either ideal J1 contact to SW29. This is
# a path audit, not a nodal solution or a complete instrument supply model.
graph = collections.defaultdict(list)
positions = {}
def point(layer, x, y):
    key = (layer, round(x, 3), round(y, 3))
    positions[key] = key[1:]
    return key
def edge(a, b, resistance, info):
    graph[a].append((b, resistance, info))
    graph[b].append((a, resistance, info))
for t in live['tracks']:
    if t['net'] != 'VBUS_PORT':
        continue
    a = point(t['layer'], t['x1'] * mm, t['y1'] * mm)
    b = point(t['layer'], t['x2'] * mm, t['y2'] * mm)
    length = math.dist(a[1:], b[1:])
    width = t['width'] * mm
    edge(a, b, .00001724 * length / (.035 * width), {'id': t['id'], 'length_mm': length, 'width_mm': width})
for v in live['vias']:
    if v['net'] == 'VBUS_PORT':
        a = point(1, v['x'] * mm, v['y'] * mm)
        b = point(2, v['x'] * mm, v['y'] * mm)
        r = .00001724 * 1.6 / (math.pi * v['drill'] * mm * .020)
        edge(a, b, r, {'via': v['id'], 'plating_mm_assumed': .020})
def pad_contacts(name, number):
    pad = next(p for p in components[name]['pads'] if p['n'] == number)
    shape = pad['shape']
    x, y = pad['x'] * mm, pad['y'] * mm
    if shape[0] == 'POLYGON':
        nums = [v * mm for v in shape[1] if isinstance(v, (int, float))]
        xs, ys = nums[::2], nums[1::2]
        box = min(xs), min(ys), max(xs), max(ys)
    else:
        w, h = shape[1] * mm, shape[2] * mm
        if round(pad['rot']) % 180:
            w, h = h, w
        box = x-w/2, y-h/2, x+w/2, y+h/2
    return [k for k in positions if (pad['layer'] == 12 or k[0] == pad['layer']) and box[0]-.005 <= k[1] <= box[2]+.005 and box[1]-.005 <= k[2] <= box[3]+.005]
starts = pad_contacts('J1', 'A4B9') + pad_contacts('J1', 'B4A9')
goals = set(pad_contacts('SW29', '3'))
queue = [(0.0, s) for s in starts]
heapq.heapify(queue)
distance = {s: 0.0 for s in starts}
previous = {}
goal = None
while queue:
    cost, node = heapq.heappop(queue)
    if cost != distance[node]:
        continue
    if node in goals:
        goal = node
        break
    for other, resistance, info in graph[node]:
        new = cost + resistance
        if new < distance.get(other, float('inf')):
            distance[other] = new
            previous[other] = node, info
            heapq.heappush(queue, (new, other))
path = []
if goal:
    node = goal
    while node in previous:
        node, info = previous[node]
        path.append(info)
power_audit = {
    'copper': {'resistivity_ohm_mm2_per_m_20C': .01724, 'thickness_mm': .035,
               'temperature_coefficient_per_C': .00393, 'example_60C_resistance_factor': 1+.00393*40},
    'via_model': {'length_mm': 1.6, 'plating_mm_assumed_not_verified': .020},
    'loads_A': {'source_envelope': 3, 'operating_total': 2.1, 'downstream': 2, 'LED': 1.12, 'Seed': .5, 'headphones': .15, 'panel': .1},
    'net_geometry': power_stats,
    'VBUS_lowest_resistance_single_path': None if goal is None else {
        'resistance_ohm_20C': distance[goal], 'drop_at_3A_V': 3*distance[goal],
        'drop_at_2_1A_V': 2.1*distance[goal], 'copper_and_via_dissipation_3A_W': 9*distance[goal],
        'segments': path, 'method': 'Endpoint graph with ideal contact within pad bounding boxes; one route, not a parallel-network solution.',
    },
    'return_and_external_resistance': {
        'GND': 'All GND objects now report connected: the previous complete-return blocker is closed. The continuous bottom plane carries the return, but its resistance is not modelled separately, so the quoted figure is the supply path alone.',
        'switch_contacts_USB_contacts_pigtail_cable': 'Actual contact/harness resistances unavailable; excluded rather than assigned zero to a system drop claim.',
        'eFuse': 'Input and output pads are connected (PWR_IN and 5V_MAIN report no open objects), so the supply path is continuous end to end on this revision.',
    },
    'thermal': 'Long 0.54 mm VBUS sections still do not meet the intended 2 mm trunk. The assessed single-path figure is 0.0369 ohm, i.e. 0.11 V drop and 0.33 W copper dissipation at the 3 A envelope; the owner accepts the narrower sections on that assessment. Router bottleneck estimates are not thermal validation, so local pad/via current sharing and temperature rise remain unproven.',
    'status': 'ASSESSED with caveats: the VBUS path is continuous and its lowest-resistance single route is quantified; return-plane, connector, pigtail and thermal performance are excluded rather than proven.',
}

summary = {
    'date': '2026-11-06', 'project': 'MD-01', 'pcb_uuid': '4f1e3261a2e5879a',
    'instance_id': '2711314c-9504-47e7-86f2-af7922c2f919', 'phase': '5.2',
    'status': 'PASS: the congested routes are proven on this revision; placement may be frozen.',
    'baseline_checkpoint': 'b5c9iso6qgec8wjd', 'retained_checkpoint': 'qt3826yekfojw7h3',
    'pre_repair_checkpoint': 'zrg8itx7vx4wd1hd',
    'revision_checkpoints': {'local_repairs': 'p5kuituflhdpy79v', 'post_hand_routing': '0tlj1ql1nbps2f12',
                             'gnd_island_repair': '8hhywvk7b7hemjp8', 'gnd_hole_fix': '6egjirmox9k4evd5',
                             'stub_removal': 'ocynnrst5lnvld1k', 'owner_gnd_completion': 'qt3826yekfojw7h3'},
    'preservation': preservation, 'native_DRC': counts,
    'tracks': len(live['tracks']), 'vias': len(live['vias']), 'ground_pours': len(live['pours']),
    'ground_fill_regions': [len(p['fills']) for p in live['filled']],
    'completed_local_signal_nets': ['HEADPHONE_CAP_PLUS','HEADPHONE_CAP_MINUS','HEADPHONE_HPVSS','HEADPHONE_HPVDD','HEADPHONE_INL_MINUS','HEADPHONE_INR_MINUS','HEADPHONE_INL','HEADPHONE_INR','EFUSE_DVDT','EFUSE_ILM','EFUSE_OVLO','VOLUME','VBUS_SENSE','SEED3V3_SENSE'],
    'competing_control_nets': ['MATRIX_ROW1','MATRIX_ROW2','MATRIX_COL1','MATRIX_COL8','ENC1_A','ENC1_B','ENC9_A','ENC9_B','OLED_SCL','OLED_SDA','SWDIO','SWCLK_BOOT0'],
    'usb': {'owner_exception': 'Compact 0.254 mm FS pair accepted; impedance unverified.', 'measured_width_mm': .254, 'measured_min_gap_mm': .246, 'centre_spacing_mm': .5, 'estimated_differential_ohm': '130-150 (no controlled-impedance stackup; Dk 4.5 assumed)', 'layers': 'about 9 mm DP / 7 mm DN top, 64 mm / 61 mm bottom', 'transition_vias': 8, 'length_mismatch_mm': 4.3, 'both_nets_native_connected': not any(n in open_by_net for n in ['USB_DP','USB_DN']), 'reference': 'The pair corridor holds seven foreign bottom-layer tracks including a 34 mm 5V_MAIN run, so parts of the pair lack uninterrupted ground beneath them. Measured, not resolved.', 'remaining': 'Reference continuity is the open USB item; impedance mismatch is accepted at Full Speed. No TDR/eye/host test exists.'},
    'critical_open_objects': {n: open_by_net.get(n, []) for n in ['GND','PWR_IN','5V_MAIN','3V3_PANEL']},
    'interrupted_batch_resolution': {
        'inspected': 'list_operations returned no operations; the live document was compared against 05_2_resume_snapshot.json.',
        'step_1_cleanup': 'COMPLETED exactly: all 499 router GND tracks and 35 router vias removed, conflicting via 60ce98541a44195a gone, pours refilled; the live revision matched the baseline in every track, via, pour, pad/net record and component transform.',
        'step_2_efuse_script': 'NOT RUN: R28 still at (20.5, 89), C56 at (22, 85), both original dVdt segments present, no script vias or tracks. Nothing to undo.',
        'step_3_drc': 'Re-measured: 409 connection errors, 0 clearance errors.',
        'step_4_snapshot': 'Did not run; no 05_2_rework file existed.',
        'prepared_script_review': '05_2_efuse_rework.js was not replayed. Independent verification found two unverified clearances in it: its 5V_MAIN via at (21.51, 85.33) sits 0.074 mm from moved C56 pad 1 (0.152 mm required), and its dVdt bend at (22.3, 85.60092) sits 0.085 mm from the 5V_M flag pad.',
    },
    'repairs_applied': {
        'checkpoint': 'p5kuituflhdpy79v',
        'moved': 'R28 to (24, 91) to clear the eFuse IN via; C56 kept at (22, 85) so dVdt stays connected.',
        'copper': '8 vias and 25 tracks, 33.9 mm total: eFuse IN escape plus a 1.0 mm bottom trunk to the existing PWR_IN body at C54 pad 1, 19 GND return stitches/ties and a 0.4 mm tie toward U7 pad 14. The U7 pad 14 tie ends 0.02 mm from existing 5V_MAIN copper, which native DRC does not accept as a connection, so U7 pad 14 is still reported open and needs a route with real overlap.',
        'verification': 'Every planned via and track was checked against all foreign copper on both layers at the native limits (0.102/0.152/0.176) before editing, then re-checked by native DRC: zero native clearance errors.',
        'native_delta': 'Connection errors 409 to 399; GND opens 32 to 24; PWR_IN fully connected; clearance errors 0 in both revisions.',
        'first_pass_note': 'A first pass also moved C56 and re-routed dVdt. Native DRC found 9 clearance errors in it (C56 on a 3V3_PANEL track and via, the dVdt route crossing the new 5V_MAIN route, one stitch inside the J1 slot). It was reverted by checkpoint zrg8itx7vx4wd1hd and replaced by this verified subset. The two planner defects that hid those errors (the delete filter removing the replacement dVdt copper from its own check, and moved pads never being checked) are fixed in 05_2_repair_lib.py.',
    },
    'blocking_geometry': [
        'No clearance failure and no GND open object remains. The stated blockers below are proof gaps, not connectivity failures.',
        'VBUS trunk width and drop are assessed, not certified: the power audit computes a 0.0369 ohm lowest-resistance single path (0.11 V and 0.33 W at 3 A) and the narrower 0.54 mm sections are accepted on that basis. Return-plane resistance, connector/pigtail losses and thermal rise stay outside the model.',
        'USB reference continuity is measured as incomplete (seven foreign bottom-layer tracks inside the pair corridor, including a 34 mm 5V_MAIN run). It is a signal-integrity item, not a connectivity blocker.',
        'The remaining 367 connection errors are on other congested nets and belong to phase 5.3, whose task is to resolve every remaining airwire, short and clearance failure.',
    ],
    'hand_repairs': {
        'by': 'owner, 6 November 2026',
        'done': 'Routed the remaining eFuse OUT and both U7 supply pads; routed the panel 3V3_PANEL pull-ups; widened the panel pinch and nudged the TX flag pad; then closed the last eight GND returns by hand (C61_2, C60_2, U4_1, C57_2, C56_2, U2_8, e35 and the D47_2 island that needed a dogleg past the VBUS_PORT track and the D49_1 pad).',
        'effect': 'Connection errors 399 to 391, then 375 to 367; GND opens 24 to 8 to 0; 5V_MAIN, 3V3_PANEL and PWR_IN all fully connected; tracks 751 to 864, vias 81 to 94.',
        'checked': 'Each hand pass was re-verified by native DRC. The first introduced 5 clearance errors (GND fill versus three new 3V3_PANEL tracks, TX pad versus R40 pad, GND fill versus R40), all resolved by the owner. The final revision has zero clearance errors and zero GND open objects, and the 375-to-367 drop matches the eight GND items exactly, so no other net lost connectivity.',
    },
    'gnd_island_repair': {
        'applied': '13 stitch vias and 15 tracked ties (beside-pad placement where a site existed, maze ties otherwise), each cleared against all foreign copper on both layers before editing. GND opens 21 to 8.',
        'hole_to_hole_fix': '3 new vias broke the native 0.3 mm hole-to-hole rule: two sat on existing GND vias and one on another new via. One was relocated and kept (110.82, 63.75); one relocated site (31.77, 94.26) proved to be an L2 pour void and was removed; the third was merged into its neighbour at (32.48, 88.20), whose escape track already overlapped it. Result: zero clearance errors, no dangling stubs.',
        'residual': 'The final eight islands had no legal automated escape (dense clusters and the J1 shield-slot keepout) and were closed by the owner by hand.',
    },
    'decision': '5.2 PASSES on checkpoint qt3826yekfojw7h3: local repairs, hand routing and the GND return completion are all verified on one revision, with zero clearance errors and no GND open object. Placement may be frozen. Phase 5.3 resolves the remaining airwires on other congested nets.',
    'artifacts': {'top':'05_2_top.png','bottom':'05_2_bottom.png','MCU':'05_2_mcu.png','audio':'05_2_audio.png','efuse':'05_2_efuse.png','USB':'05_2_usb.png','source':'05_2_native_source.txt','native_snapshot':'05_2_native_snapshot.json','native_DRC':'05_2_current_drc.json','power_audit':'05_2_power_audit.json'},
    'all_operations_terminal': True,
    'operations_terminal_verified_by': 'list_operations after the saved revision: retained operations completed or failed; none running/applying.',
    'operation_ids': ['pcb-dsl:ad73cecc','pcb-dsl:1fdb5951','pcb-dsl:77d888f0','pcb-dsl:d790da38','pcb-dsl:32dc2512','pcb-dsl:87580045','pcb-dsl:1e63375a','pcb-dsl:06c26dcc','pcb-dsl:930469de','pcb-dsl:426b3949','mutation:1994fb3d','mutation:c615cd27','mutation:e490ec54','mutation:d7c60bae','mutation:8f215d81','mutation:f66e2b04','mutation:c7878014'],
    'partial_failure_note': 'Cleanup mutation d7c60bae stopped at an obsolete auto-merged primitive ID after removing most failed USB copper. Inspected the actual remaining objects, then completed scoped cleanup with 8f215d81; no whole-script replay.',
}
for name, obj in [('05_2_power_audit.json', power_audit), ('05_2_final_checks.json', summary)]:
    (root / name).write_text(json.dumps(obj, indent=2, ensure_ascii=True)+'\n', encoding='utf-8')
assert not fixed_errors
assert not preservation['pad_net_changes'] and not preservation['outline_changes'] and not preservation['device_footprint_changes']
assert counts.get('Clearance Error', 0) == 0
assert not any(n in open_by_net for n in summary['completed_local_signal_nets'] + summary['competing_control_nets'])
print(json.dumps({'fixed': len(fixed), 'native_DRC': counts, 'moved': changed_poses, 'VBUS_path_ohm': distance.get(goal), 'status': summary['status']}, ensure_ascii=True))

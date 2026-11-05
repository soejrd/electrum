"""Rank two provisional U3 regions from saved topology; this is not routing proof."""
import csv
import json
from pathlib import Path

root = Path(__file__).parent
pcb = json.loads((root / '05_1_after_owner_ground_pcb.json').read_text(encoding='utf-8'))
sch = json.loads((root / '05_1_after_owner_ground_schematic.json').read_text(encoding='utf-8'))
components = {c['designator']: c for c in sch['components']}
fixed = {}
with (root / '05_MD-01_PCB1_1_fixed_objects.csv').open(encoding='utf-8-sig') as stream:
    for row in csv.reader(stream):
        fixed[row[0]] = (float(row[1]), float(row[2]))
nets = {}
for des, c in components.items():
    for pin in c['pins']:
        net = pin['signal_name']
        if net:
            nets.setdefault(net, []).append((des, pin['pin_number']))
power = {'GND', '5V_MAIN', '3V3_PANEL', '3V3_SEED', 'VBUS_PORT', 'PWR_IN'}
endpoints = set()
for pin in components['U3']['pins']:
    net = pin['signal_name']
    if not net or net in power:
        continue
    for des, _ in nets.get(net, []):
        if des in fixed:
            endpoints.add((net, des))
        # Follow series matrix diodes / resistors to fixed controls, ignoring supply taps.
        elif des.startswith(('D', 'R')) and len(components[des]['pins']) == 2:
            for other in components[des]['pins']:
                remote = other['signal_name']
                if remote == net or not remote or remote in power:
                    continue
                for owner, _ in nets.get(remote, []):
                    if owner in fixed:
                        endpoints.add((net, owner))
candidates = []
for name, x, y in [('right_control_band', 162, 27), ('central_transition', 109, 55)]:
    distance = sum(abs(x - fixed[d][0]) + abs(y - fixed[d][1]) for _, d in endpoints)
    candidates.append({
        'name': name, 'native_mm': {'x': x, 'y': y},
        'endpoint_manhattan_sum_mm': round(distance, 3),
        'note': 'Centre-distance screening only; no pad escape, support-envelope, or routability pass.',
    })
result = {
    'coordinate_frame': 'native PCB mm, positive Y upward',
    'source': 'live schematic/PCB snapshots after owner LED-ground repair',
    'u3_pad_count': len(components['U3']['pins']),
    'control_endpoint_count': len(endpoints),
    'endpoints': [{'net': net, 'owner': des, 'native_mm': fixed[des]} for net, des in sorted(endpoints)],
    'candidates': candidates,
    'height_assumption_mm': 30,
    'u5_intent': 'Retain owner pose and socket geometry; no movement justified yet.',
    'limitations': [
        'A distance sum does not establish PCB routing or ground-return capacity.',
        'Candidate regions must be tested against actual pads and complete support clusters.',
        'Do not use unmeasured OLED fastener space as free board area.',
    ],
}
(root / '05_1_u3_candidate_study.json').write_text(json.dumps(result, indent=2) + '\n', encoding='utf-8')
print(json.dumps({'endpoints': len(endpoints), 'candidates': candidates}))

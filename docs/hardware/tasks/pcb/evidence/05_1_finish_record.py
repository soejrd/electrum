"""Summarize checked CAD results and the remaining physical/routing limits."""
import json
from pathlib import Path

root = Path(__file__).parent
read = lambda name: json.loads((root / name).read_text(encoding='utf-8-sig'))
verification = read('05_1_live_verification.json')
preservation = read('05_1_source_preservation.json')
drc = read('05_1_final_native_drc.json')
corridors = read('05_1_corridor_reservations.json')
candidate = read('05_1_local_candidate.json')
study = read('05_1_u3_candidate_study.json')
access = read('05_1_test_access.json')
assert verification['result']['fixedChecked'] == 82
assert verification['result']['padsChecked'] == 885 and not verification['result']['errors']
assert [(c['name'], c['violation_count']) for c in drc] == [('Connection Error', 738)]
assert all(c['status'] == 'MAIN_CORRIDOR_FOUND' for c in corridors['main_corridors'])
assert not candidate['failures'] and candidate['placed'] == 277
result = {
    'date': '2026-11-05', 'project': 'MD-01', 'board': 'Board2 / PCB1_1',
    'pcb_uuid': '4f1e3261a2e5879a', 'instance_id': '2711314c-9504-47e7-86f2-af7922c2f919',
    'phase': '5.1', 'status': 'PASS: CAD floorplan checked; owner confirmed USB-plug and C73 fit',
    'final_checkpoint': '9d7xpz1e9fr0zbhh', 'pre_placement_checkpoint': 'ocsclqdycil17scc',
    'recovery_note': 'Pre-placement checkpoint predates the owner D50 edge move; avoid restoring over intervening owner work.',
    'method': 'Dedicated layout tool validated/solved blocks; full automatic packing was cancelled. Applied locally checked poses through guarded native MCP batches.',
    'mcp_runtime': {'version': '1.3.2', 'backend': '0.4.0', 'fresh_cli_id': 'a6p9', 'fresh_runtime_stopped': True,
                    'fresh_U5_block_operation': 'pcb-layout:4ed2dde4', 'U5_block_passed': True,
                    'full_automatic_operations_cancelled': ['pcb-layout:b7587e2c', 'pcb-layout:86441f16', 'pcb-layout:e36b883a', 'pcb-layout:5ae1013f'],
                    'full_automatic_placement_pass_claimed': False, 'all_task_operations_terminal': True},
    'application_operations': ['mutation:8776c515', 'mutation:08fc1012', 'mutation:76589583', 'mutation:bfc74d5b', 'mutation:bbe961b6', 'mutation:c7a17fed'],
    'changes': {'initial_support_positions_applied': 196, 'power_refinement_positions': 13, 'owner_LED_resistor_refinement': ['R42'],
                'owner_moved_component': 'D50', 'original_fixed_positions_preserved': 81, 'final_fixed_positions_preserved': 82,
                'outline_changed': False, 'pad_nets_changed_by_agent': False, 'footprints_changed': False,
                'routing_applied': False, 'rules_changed': False},
    'owner_changes_and_assumptions': {
        'LED_ground_repair': 'Owner merged LED1..LED26 pin 2 to GND in schematic and PCB; verified before placement.',
        'D50_native_mm': {'x': 121.031, 'y': 101.6, 'rotation': 0},
        'D50_is_now_fixed': True,
        'R42_native_mm': candidate['poses']['R42'],
        'OLED_height_clearance_mm': 30, 'OLED_height_is_measured': False,
        'OLED_standoff_diameter_owner_estimate_mm': 5,
        'OLED_fastener_reserved_diameter_mm': 6,
        'reserved_radial_margin_over_owner_estimate_mm': .5,
        'estimated_5mm_fastener_to_USB_shield_pad_CAD_horizontal_gap_mm': .50808,
        'Seed_current_arrangement_accepted_by_owner': True,
        'Seed_USB_plug_body_dimensions': 'Not measured by agent; owner confirmed fitted plug is suitable on 2026-11-05.',
        'Seed_USB_plug_fit_owner_confirmed': True,
        'C73_fit_owner_confirmed': True,
        'confirmation_date': '2026-11-05'},
    'checks': {'native_readback': verification, 'source_preservation': preservation,
               'native_DRC': {'clearance_errors': 0, 'unrouted_connections': 738},
               'top_components': 277, 'pads_and_nets_checked': 885,
               'additional_reconciled_instance_pad_centres': 74,
               'main_corridors_found': len(corridors['main_corridors']),
               'MCU_escape_ring_mm': .8, 'ground_via_reservation_square_mm': 1,
               'images_reviewed': ['05_1_live_floorplan.png', '05_1_live_mcu.png', '05_1_live_audio.png', '05_1_annotated_floorplan.png']},
    'placement_rationale': {
        'U3': {'selected_native_mm': candidate['poses']['U3'], 'two_region_study': study['candidates'],
               'reason': 'Central transition reduces control fan-in distance and leaves a complete bypass/reference/reset cluster, lead-field escape ring and accessible debug pads. Right control band is tighter for the full cluster and lengthens OLED/pot/Seed links.'},
        'U5': {'selected_native_mm': candidate['poses']['U5'], 'reason': 'Retained owner pose and all socket geometry; no shift justified. Keep the service approach empty and remove OLED for recovery access.'},
        'U2': 'Moved from native (20.5,93) to (20.5,87) with its local support parts, reopening the switched-return corridor.',
        'C73': 'Used actual 8 mm through-hole CAD body and 3.5 mm lead spacing, not the catalogue-default SMD geometry.'},
    'test_access': access,
    'remaining': [
        'Final enclosure/assembly checks; owner fit confirmations do not constitute agent bench measurements.',
        'Final C73 supplier/assembly BOM must identify the owner-confirmed fitted part, not infer the package from catalogue defaults.',
        'Existing fixed body/pad proximity: retain panel geometry; check physical fit and underside solder/rework access.',
        'Phase 5.2: real terminal escapes (4 mm zones excluded from corridor screen), via-array landings, bottom-GND/reference continuity and competing route capacity.',
        'Phase 5.2: actual stack/thickness and USB width/gap; actual power-neck/length/drop/thermal proof.',
        'Pre-order jack continuity and final silkscreen/assembly/release checks.'
    ],
    'artifacts': {'native_board_source': '05_1_floorplan_native_source.txt', 'native_preview': '05_1_live_floorplan.png',
                  'annotated_floorplan': '05_1_annotated_floorplan.png', 'poses': '05_1_local_candidate.json',
                  'fixed_pose_baseline': '05_1_final_fixed_poses.csv', 'cluster_envelopes': '05_1_cluster_envelopes.json',
                  'main_corridors': '05_1_corridor_reservations.json', 'native_DRC': '05_1_final_native_drc.json'},
    'user_constraint': 'Do not use Computer Use; use MCP and local calculations. No Computer Use was performed after that request.'
}
(root / '05_1_final_checks.json').write_text(json.dumps(result, indent=2) + '\n')
print(json.dumps({'checkpoint': result['final_checkpoint'], 'top_components': 277, 'fixed': 82, 'pads': 885, 'clearance_errors': 0, 'corridors': 10, 'routing_applied': False}))

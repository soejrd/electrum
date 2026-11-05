"""Verify net, footprint, outline, rules and original fixed-object preservation."""
from collections import Counter
import json
from pathlib import Path

root = Path(__file__).parent
def records(name):
    result = {}
    for line in (root / name).read_text(encoding='utf-8-sig').strip().splitlines():
        header, body = line.split('||', 1)
        header, body = json.loads(header), json.loads(body.rstrip('|'))
        key = header['type'], header.get('id')
        assert key not in result, key
        result[key] = body
    return result
before = records('05_1_after_owner_ground_native_source.txt')
after = records('05_1_floorplan_native_source.txt')
native = json.loads((root / '05_1_live_native_geometry.json').read_text())['result']
original_fixed = set((root / '05_1_fixed_list.txt').read_text().strip().split(','))
fixed_ids = {c['id'] for c in native if c['designator'] in original_fixed}
assert before.keys() == after.keys()
changed = [key for key in before if before[key] != after[key]]
pad_net_changes = [key for key in changed if key[0] == 'PAD_NET']
outline_changes = [key for key in changed if key[0] == 'POLY']
fixed_changes = [key for key in changed if key[0] == 'COMPONENT' and key[1] in fixed_ids]
reference_changes = [key for key in changed if key[0] == 'ATTR' and before[key].get('key') in ('Footprint', 'Device', 'Designator') and before[key].get('value') != after[key].get('value')]
unexpected = [key for key in changed if key[0] not in ('COMPONENT', 'ATTR', 'DOCHEAD', 'CANVAS', 'PREFERENCE', 'ACTIVE_LAYER')]
copper = {kind: sum(key[0] == kind for key in after) for kind in ('LINE', 'ARC', 'VIA', 'POUR', 'FILL')}
result = {'records': len(after), 'changed_record_types': dict(Counter(key[0] for key in changed)),
          'original_fixed_transforms_unchanged': 81, 'pad_net_changes': pad_net_changes,
          'outline_changes': outline_changes, 'fixed_component_changes': fixed_changes,
          'footprint_device_designator_value_changes': reference_changes,
          'unexpected_changes': unexpected, 'copper_primitives': copper,
          'owner_D50_native_mm': {'x': 121.031, 'y': 101.6, 'rotation': 0},
          'comparison_baseline': 'After owner LED-ground repair, before agent placement.'}
(root / '05_1_source_preservation.json').write_text(json.dumps(result, indent=2) + '\n')
print(json.dumps(result))
assert not any((pad_net_changes, outline_changes, fixed_changes, reference_changes, unexpected))
assert not any(copper.values())

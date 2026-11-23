"""Compare the post-cleanup live revision with the interrupted batch's inputs.

Establishes what the interrupted sequential batch actually applied:
baseline resume snapshot, router ground candidate, and the live revision.
"""
import json
from pathlib import Path

root = Path(__file__).parent
read = lambda n: json.loads((root / n).read_text(encoding='utf-8-sig'))


def index(snapshot):
    return {
        'tracks': {t['id']: t for t in snapshot['tracks']},
        'vias': {v['id']: v for v in snapshot['vias']},
        'components': {c['designator']: c for c in snapshot['components']},
        'pads': {(c['designator'], p['id']): (p['n'], p['net']) for c in snapshot['components'] for p in c['pads']},
        'pours': {p['id']: p for p in snapshot['pours']},
    }


def drc_counts(snapshot):
    counts = {}
    for category in snapshot['drc']:
        counts[category['name']] = sum(len(g['list']) for g in category['list'])
    return counts


def opens(snapshot):
    result = {}
    for category in snapshot['drc']:
        if category['name'] != 'Connection Error':
            continue
        for group in category['list']:
            result.setdefault(group['name'], []).extend(
                item.get('obj1', {}).get('suffix', '') for item in group['list'])
    return result


baseline = index(read('05_2_resume_snapshot.json'))
candidate = index(read('05_2_ground_candidate_snapshot.json'))
live = index(read('05_2_postcleanup_snapshot.json'))
snapshots = {'baseline_05_2_resume': read('05_2_resume_snapshot.json'),
             'candidate_05_2_ground': read('05_2_ground_candidate_snapshot.json'),
             'live_05_2_postcleanup': read('05_2_postcleanup_snapshot.json')}

report = {'checkpoints': {k: v.get('checkpoint') for k, v in snapshots.items()},
          'drc': {k: drc_counts(v) for k, v in snapshots.items()},
          'track_via_pour_counts': {k: {'tracks': len(v['tracks']), 'vias': len(v['vias']),
                                        'gnd_tracks': sum(t['net'] == 'GND' for t in v['tracks']),
                                        'gnd_vias': sum(t['net'] == 'GND' for t in v['vias']),
                                        'pours': len(v['pours'])} for k, v in snapshots.items()}}

report['live_vs_baseline'] = {
    'tracks_added': sorted(set(live['tracks']) - set(baseline['tracks'])),
    'tracks_removed': sorted(set(baseline['tracks']) - set(live['tracks'])),
    'tracks_geometry_changed': sorted(k for k in set(live['tracks']) & set(baseline['tracks'])
                                      if live['tracks'][k] != baseline['tracks'][k]),
    'vias_added': sorted(set(live['vias']) - set(baseline['vias'])),
    'vias_removed': sorted(set(baseline['vias']) - set(live['vias'])),
    'vias_geometry_changed': sorted(k for k in set(live['vias']) & set(baseline['vias'])
                                    if live['vias'][k] != baseline['vias'][k]),
    'pours_added': sorted(set(live['pours']) - set(baseline['pours'])),
    'pours_removed': sorted(set(baseline['pours']) - set(live['pours'])),
    'pad_records_added': sorted(set(live['pads']) - set(baseline['pads'])),
    'pad_records_removed': sorted(set(baseline['pads']) - set(live['pads'])),
    'pad_net_changes': sorted(k for k in set(live['pads']) & set(baseline['pads'])
                              if live['pads'][k] != baseline['pads'][k]),
    'component_pose_changes': sorted((
        {'designator': d, 'baseline_native': [baseline['components'][d]['x'], baseline['components'][d]['y'], baseline['components'][d]['rotation'], baseline['components'][d]['layer']],
         'live_native': [live['components'][d]['x'], live['components'][d]['y'], live['components'][d]['rotation'], live['components'][d]['layer']]}
        for d in live['components'] if d in baseline['components'] and (
            baseline['components'][d]['x'] != live['components'][d]['x']
            or baseline['components'][d]['y'] != live['components'][d]['y']
            or baseline['components'][d]['rotation'] != live['components'][d]['rotation']
            or baseline['components'][d]['layer'] != live['components'][d]['layer'])),
        key=lambda r: r['designator']),
}

report['live_vs_candidate'] = {
    'tracks_retained_from_candidate': len(set(live['tracks']) & set(candidate['tracks'])),
    'candidate_tracks_removed': len(set(candidate['tracks']) - set(live['tracks'])),
    'candidate_vias_removed': len(set(candidate['vias']) - set(live['vias'])),
    'candidate_added_tracks_not_in_baseline': len(set(candidate['tracks']) - set(baseline['tracks'])),
    'candidate_vias_added_not_in_baseline': len(set(candidate['vias']) - set(baseline['vias'])),
    'removed_all_router_additions': not (set(candidate['tracks']) - set(baseline['tracks'])) & set(live['tracks']),
    'conflicting_gnd_via_60ce98541a44195a_present': '60ce98541a44195a' in live['vias'],
}

report['remaining_opens'] = {'baseline': opens(snapshots['baseline_05_2_resume']),
                             'live': opens(snapshots['live_05_2_postcleanup'])}

(root / '05_2_postcleanup_diff.json').write_text(json.dumps(report, indent=2) + '\n', encoding='utf-8')
print(json.dumps({'drc': report['drc'],
                  'counts': report['track_via_pour_counts'],
                  'live_vs_baseline': {k: (len(v) if isinstance(v, list) else v)
                                       for k, v in report['live_vs_baseline'].items()},
                  'live_vs_candidate': report['live_vs_candidate'],
                  'opens_live': {k: len(v) for k, v in report['remaining_opens']['live'].items()},
                  'opens_baseline': {k: len(v) for k, v in report['remaining_opens']['baseline'].items()}},
                 ensure_ascii=True, indent=2))

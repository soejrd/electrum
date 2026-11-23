"""List the exact conflicts and open objects the local repairs must respect.

Local snapshot analysis only; performs no edits.
"""
import json
from pathlib import Path

root = Path(__file__).parent
live = json.loads((root / '05_2_postcleanup_snapshot.json').read_text(encoding='utf-8-sig'))
pre = json.loads((root / '05_2_efuse_precheck.json').read_text(encoding='utf-8-sig'))
mm = .0254


def opens(category_name='Connection Error'):
    result = {}
    for category in live['drc']:
        if category['name'] != category_name:
            continue
        for group in category['list']:
            for item in group['list']:
                result.setdefault(group['name'], []).append({
                    'obj': item['obj1']['suffix'], 'type': item['obj1']['typeName'],
                    'pos_mm': [round(item['pos']['x'] * mm, 3), round(item['pos']['y'] * mm, 3)]})
    return result


all_opens = opens()
print('--- component pads the repairs must respect ---')
for d in ['R29', 'R30', 'R31', 'R32', 'C53', 'C54']:
    print(d, json.dumps(pre[d + '_pads'], ensure_ascii=True))

print('--- bottom-layer tracks in the power window ---')
for t in pre['bottom_tracks_in_window']:
    print(f"  {t['id']} net={t['net']:<12} w={t['w']:<6} {t['a']} -> {t['b']}")

print('--- GND open objects (32) ---')
for item in all_opens.get('GND', []):
    print(f"  {item['type']:<12} {item['obj']:<18} at {item['pos_mm']}")

for net in ['PWR_IN', '5V_MAIN', '3V3_PANEL', 'USB_DP', 'USB_DN', 'USB_SHIELD']:
    print(f'--- {net} opens ---')
    for item in all_opens.get(net, []):
        print(f"  {item['type']:<12} {item['obj']:<18} at {item['pos_mm']}")

print('--- pours / fills ---')
for pour in live['pours']:
    poly = pour['polygon']
    nums = [v * mm for v in poly if isinstance(v, (int, float))]
    xs, ys = nums[::2], nums[1::2]
    print(f"  pour {pour['id']} net={pour['net']} layer={pour['layer']} bbox={[round(min(xs),3),round(min(ys),3),round(max(xs),3),round(max(ys),3)]} pts={len(nums)//2}")
for f in live['filled']:
    print(f"  filled pour={f['pour']} regions={len(f['fills'])}")

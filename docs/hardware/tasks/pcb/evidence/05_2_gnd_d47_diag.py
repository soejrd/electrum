"""Diagnose why a straight GND tie from the D47_2 island to C59_2 is blocked."""
import importlib.util
import json
from pathlib import Path

ev = Path(__file__).parent
spec = importlib.util.spec_from_file_location('lib', ev / '05_2_repair_lib.py')
lib = importlib.util.module_from_spec(spec)
spec.loader.exec_module(lib)

mm = .0254
cur = json.loads((ev / '05_2_gndfix3_snapshot.json').read_text(encoding='utf-8'))
sh = []
for c in cur['components']:
    for p in c['pads']:
        lay = {1, 2} if p['layer'] == 12 else {p['layer']}
        sh.append(lib.Shape('pad', p['net'], lay, c['designator'] + '_' + str(p['n']), box=lib.pad_box(p)))
for t in cur['tracks']:
    sh.append(lib.Shape('track', t['net'], {t['layer']}, t['id'],
                        seg=((t['x1'] * mm, t['y1'] * mm), (t['x2'] * mm, t['y2'] * mm)), r=t['width'] * mm / 2))
for v in cur['vias']:
    sh.append(lib.Shape('via', v['net'], {1, 2}, v['id'],
                        pt=(v['x'] * mm, v['y'] * mm), r=v['diameter'] * mm / 2, hole=v['drill'] * mm))
sh.append(lib.Shape('slot', '', {1, 2}, 'USB_SHIELD_SLOT', box=(32.9, 97.35, 35.6, 99.1)))

for a in ((31.501, 94.351), (28.700, 94.351)):
    for w in (.3, .2, .15):
        print(a, w, lib.clear_track(sh, a, (31.999, 91.201), 1, w, 'GND'))

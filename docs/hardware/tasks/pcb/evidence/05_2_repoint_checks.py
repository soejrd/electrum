"""Point 05_2_finish_checks.py at the hand-verified revision and refresh blockers."""
from pathlib import Path

p = Path(__file__).parent / '05_2_finish_checks.py'
lines = p.read_text(encoding='utf-8').splitlines(keepends=True)

reps = [
    ("live = read('05_2_rework_snapshot.json')", "live = read('05_2_handcheck2_snapshot.json')"),
    ("after = records('05_2_rework_source.txt')", "after = records('05_2_handcheck2_source.txt')"),
    ("'baseline_checkpoint': 'b5c9iso6qgec8wjd', 'retained_checkpoint': 'p5kuituflhdpy79v',",
     "'baseline_checkpoint': 'b5c9iso6qgec8wjd', 'retained_checkpoint': '0tlj1ql1nbps2f12',"),
]
text = ''.join(lines)
for a, b in reps:
    assert a in text, a
    text = text.replace(a, b)
lines = text.splitlines(keepends=True)

start = next(i for i, l in enumerate(lines) if l.startswith("    'blocking_geometry': ["))
end = next(i for i, l in enumerate(lines) if l.startswith("    'artifacts': {"))
new = """    'blocking_geometry': [
        'GND is the only large obstruction class left: 24 objects, down from 32. The bottom pour spans the board, but island removal plus dense local copper leaves these pads with neither a top-layer path nor a clear via site. Ten had no clear via site within 2 mm at 0.16 mm clearance and the three orphan GND vias (e452/e454/e456) have no maze path to connected GND copper in their window.',
        'The J1 shield slot near (33.5, 97.9) rejects local GND stitching; the e35 stitch was removed after native DRC flagged it.',
        'VBUS trunk width and drop stay unproved for the 3 A envelope: the power audit computes a 0.0349 ohm lowest-resistance single path but cannot certify return, connector or thermal performance.',
        'USB reference continuity is measured as incomplete (seven foreign bottom-layer tracks inside the pair corridor). It is a signal-integrity item, not a connectivity blocker.',
    ],
    'hand_repairs': {
        'by': 'owner, 6 November 2026',
        'done': 'Routed the remaining eFuse OUT and both U7 supply pads; routed the panel 3V3_PANEL pull-ups; widened the panel pinch and nudged the TX flag pad.',
        'effect': 'Connection errors 399 to 391; 5V_MAIN, 3V3_PANEL and PWR_IN all fully connected; GND unchanged at 24; tracks 751 to 777, vias 81 to 82.',
        'checked': 'The first hand pass introduced 5 clearance errors (GND fill versus three new 3V3_PANEL tracks, TX pad versus R40 pad, GND fill versus R40). The owner resolved all five; re-verified here as zero at checkpoint 0tlj1ql1nbps2f12, with connection errors unchanged at 391.',
    },
    'decision': 'Keep the verified local and hand repairs. Completing GND returns is the remaining 5.2 work; the VBUS and USB checks stay open but do not by themselves fail the fit gate. No phase-5.3 routing and no placement freeze yet.',
"""
lines[start:end] = [new]
p.write_text(''.join(lines), encoding='utf-8')
print('patched', start, end)

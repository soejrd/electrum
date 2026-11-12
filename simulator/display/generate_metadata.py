#!/usr/bin/env python3
"""Generate just the two SOURCE machines from the existing authoritative inventory."""
import json
import pathlib
root = pathlib.Path(__file__).resolve().parents[2]
voices = json.loads((root/'firmware/voices.json').read_text())['buildable']
rows = []
for suffix in ('EFM_BD', 'TRX_SD', 'EFM_SD'):
    voice = next(v for v in voices if v['sc_suffix'] == suffix)
    family, role = voice['display'].split('-')
    assert len(voice['controls']) == 8 and all(len(c) <= 4 for c in voice['controls'])
    controls = ','.join(json.dumps(c) for c in voice['controls'])
    rows.append(f' {{{voice["machine_id"]},"{family}","{role}",{{{controls}}}}}')
content = '/* Generated from firmware/voices.json; run generate_metadata.py. SPDX-License-Identifier: MIT */\n'
content += 'static const struct { unsigned char id; const char *family, *role; const char *labels[8]; } machines[4] = {\n'
rows.append(' {128,"FM+","STAT",{"1FRQ","1FIN","1ENV","1FB","2FRQ","2VOL","TONE","TUNE"}}')
content += ',\n'.join(rows) + '\n};\n'
path = pathlib.Path(__file__).with_name('metadata.h')
if not path.exists() or path.read_text() != content:
    path.write_text(content)

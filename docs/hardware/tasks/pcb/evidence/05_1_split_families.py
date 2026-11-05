"""Derive smaller physical families from the corrected phase-5.1 intent."""
from pathlib import Path
import re
import shutil

root = Path(__file__).parent
source = root / '05_MD-01_PCB1_1_5.1_floorplan.js'
text = source.read_text(encoding='utf-8-sig')
independent = {
    'enc_pullups_a', 'enc_pullups_b', 'enc_pullups_c', 'col_pullups',
    'mcu_probes', 'panel_ldo', 'status_led',
    'mcu_pot_adc', 'mcu_vbus_div', 'mcu_seed_div',
    'audio_in', 'audio_out_l', 'audio_out_r',
    'midi_out_sink', 'midi_out_source',
}
for name in independent:
    pattern = r'(block\("' + name + r'",[^\n]*?\{ )placement: "satellite", attachTo: "[^"]+", anchor: pin\([^)]*\)(, allowDisconnected: true)?( \}\);)'
    def replace(match):
        # No new block coordinates: soft pad relations still guide placement.
        return match[1] + 'allowDisconnected: true' + match[3]
    text, count = re.subn(pattern, replace, text)
    assert count == 1, (name, count)
text = text.replace('"R45","R46","D56","D57"], "analog");',
                    '"R45","R46"], "analog");\nblock("audio_headphone_esd", ["D56","D57"], "analog", null, { allowDisconnected: true });')
assert text.count('block("audio_headphone_esd"') == 1
extra = '''
// Keep independently movable support groups near their receiving pins, without
// forcing all 56 MCU-region parts into one rigid placement family.
near(comp("C50"), pin("U3", 17), "high");
near(comp("C60"), pin("U3", 18), "high");
near(comp("C61"), pin("U3", 21), "high");
near(block("audio_headphone_esd"), comp("CN3"), "high");
'''
text = text.replace('// 12. Output and solver', extra + '\n// 12. Output and solver')
target = root / '05_1_refined_floorplan.js'
target.write_text(text, encoding='utf-8')
shutil.copyfile(str(source) + '.footprints.json', str(target) + '.footprints.json')
print(target)

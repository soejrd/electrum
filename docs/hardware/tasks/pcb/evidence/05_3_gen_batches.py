import os

base = r'A:\dev\md\md-controller\docs\hardware\tasks\pcb\evidence'

header = '''// Phase 5.3 batch {name}: {desc}
// runRouting() keeps the board DRC configuration untouched; DSL rules are at or
// above every source clearance so the router cannot weaken them.
stack({{
  boardThicknessMm: 1.6,
  fallbackCopperThicknessOz: 1,
  layers: [
    {{ kind: "copper", name: "TOP", thicknessOz: 1 }},
    {{ kind: "copper", name: "BOTTOM", thicknessOz: 1 }},
  ],
}});
drc({{
  trackWidthMm: 0.254,
  minTrackWidthMm: 0.127,
  clearanceMm: 0.3,
  edgeClearanceMm: 0.3,
  holeToHoleClearanceMm: 0.3,
  via: {{ diameterMm: 0.61, drillMm: 0.305, minDiameterMm: 0.61, minDrillMm: 0.305 }},
}});
onlyNets(
{nets}
);
runRouting();
'''

batches = {
    'B_led_chain': ('LED data-chain links', ['$1N239', '$1N156', '$1N157', '$1N158', '$1N201', '$1N163', '$1N162', '$1N161', '$1N200', '$1N168', '$1N167', '$1N166', '$1N199', '$1N173', '$1N172', '$1N171', '$1N198', '$1N178', '$1N177', '$1N176', '$1N197', '$1N183', '$1N182', '$1N181', '$1N196', '$1N188', '$1N241']),
    'C_matrix': ('matrix rows and columns', ['MATRIX_COL2', 'MATRIX_COL3', 'MATRIX_COL4', 'MATRIX_COL5', 'MATRIX_COL6', 'MATRIX_COL7', 'MATRIX_COL9', 'MATRIX_ROW3', 'MATRIX_ROW4', 'MATRIX_ROW5']),
    'D_encoders': ('encoder A/B and switch lines', ['ENC2_B', 'ENC2_A', 'ENC3_B', 'ENC3_A', 'ENC4_B', 'ENC4_A', 'ENC5_B', 'ENC5_A', 'ENC6_B', 'ENC6_A', 'ENC7_B', 'ENC7_A', 'ENC8_B', 'ENC8_A', 'ENC1_SW_E', 'ENC2_SW_E', 'ENC3_SW_E', 'ENC4_SW_E', 'ENC5_SW_E', 'ENC6_SW_E', 'ENC7_SW_E', 'ENC8_SW_E', 'ENC9_SW_D']),
    'E_audio': ('audio and headphone', ['AUDIO_IN', 'AUDIO_OUT_L', 'AUDIO_OUT_R', 'AUDIO_IN_TIP', 'HEADPHONE_L', 'HEADPHONE_R', 'HEADPHONE_EN', 'HEADPHONE_SEED_EN', 'POT_WIPER']),
    'F_midi': ('MIDI in/out', ['MIDI_IN_CATHODE', 'MIDI_IN_ANODE', 'MIDI_TX_GATE', 'MIDI_OUT_DRAIN', 'MIDI_IN_RING', 'MIDI_RX', 'MIDI_OUT_RING', 'MIDI_OUT_TIP', 'MIDI_TX_SEED']),
    'G_usb_cc': ('USB CC and shield', ['CC_INT_N', 'CC_SCL', 'CC_SDA', 'USB_CC1', 'USB_CC2', 'USB_SHIELD', 'CC_VBUS_DET']),
    'H_power_control': ('power and control', ['MCU_LED', 'EFUSE_FLT', 'NRST', 'PANEL_MAIN_TX', 'PANEL_MAIN_RX', 'G0_PB12_EFUSE_EN', 'POWER_RED', 'POWER_RED_A', 'EFUSE_EN', '3V3_SEED']),
}

for name, (desc, nets) in batches.items():
    lines = []
    for i in range(0, len(nets), 6):
        chunk = nets[i:i + 6]
        lines.append('  ' + ', '.join('"%s"' % n for n in chunk))
    body = header.format(name=name, desc=desc, nets=',\n'.join(lines))
    p = os.path.join(base, '05_3_batch%s.js' % name)
    with open(p, 'w', encoding='utf-8') as f:
        f.write(body)
    print('wrote', p, len(nets))

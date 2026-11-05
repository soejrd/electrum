// Task 5.1 - provisional floorplan and routing-space reserve for MD-01 PCB1_1
// Historical automatic attempt with reconciled metadata; global packing was cancelled.
// Current applied poses/checks: 05_1_final_checks.json and 05_1_local_candidate.json.
// NOT READY TO APPLY: reconcile OLED/encoder/pot origins and C73 geometry first.
// See 05_1_geometry_checks.json; the companion currently repairs only U5.
// Existing linked board. Outline preserved; the 81 fixed panel/interface parts keep their baseline pose.
// Every movable support part is placed on TOP; bottom copper stays available as the GND reference.

// 1. Preservation
preserve({
  board: true,
  components: [
    "CN1", "CN2", "CN3", "CN4", "CN5", "ENC01", "ENC02", "ENC03", "ENC04", "ENC05", "ENC06", "ENC07", "ENC08", "ENC09", "J1", "LED_END", "LED1", "LED10", "LED11", "LED12", "LED13", "LED14", "LED15", "LED16", "LED17", "LED18", "LED19", "LED2", "LED20", "LED21", "LED22", "LED23", "LED24", "LED25", "LED26", "LED3", "LED4", "LED5", "LED6", "LED7", "LED8", "LED9", "OLED1", "R25", "SW1", "SW10", "SW11", "SW12", "SW13", "SW14", "SW15", "SW16", "SW17", "SW18", "SW19", "SW2", "SW20", "SW21", "SW22", "SW23", "SW24", "SW25", "SW26", "SW27", "SW29", "SW3", "SW32", "SW33", "SW34", "SW35", "SW36", "SW4", "SW42", "SW43", "SW44", "SW5", "SW6", "SW7", "SW8", "SW9", "U5"
  ],
});

// Owner provisional height: 30 mm. Keep actual connector pads and four fastener envelopes.
component("OLED1").occupancy({"top":[{"left":30.999899999999997,"right":36.9999,"top":16.4998,"bottom":22.4998},{"left":-36.9999,"right":-30.999899999999997,"top":16.4998,"bottom":22.4998},{"left":30.999899999999997,"right":36.9999,"top":-22.5001,"bottom":-16.5001},{"left":-36.9999,"right":-30.999899999999997,"top":-22.5001,"bottom":-16.5001}],"bottom":[{"left":30.999899999999997,"right":36.9999,"top":16.4998,"bottom":22.4998},{"left":-36.9999,"right":-30.999899999999997,"top":16.4998,"bottom":22.4998},{"left":30.999899999999997,"right":36.9999,"top":-22.5001,"bottom":-16.5001},{"left":-36.9999,"right":-30.999899999999997,"top":-22.5001,"bottom":-16.5001}]});

// 2. Panel MCU U3 and its complete bypass/reference/reset cluster
block("mcu_core", ["U3"], "mcu");
block("mcu_bypass", ["C27","C28"], "mcu", null, { placement: "satellite", attachTo: "mcu_core", anchor: pin("U3", 8) });
block("mcu_vref", ["C29","C30"], "mcu", null, { placement: "satellite", attachTo: "mcu_core", anchor: pin("U3", 7) });
block("mcu_vbat", ["C31"], "mcu", null, { placement: "satellite", attachTo: "mcu_core", anchor: pin("U3", 6) });
block("mcu_reset", ["C32","R19"], "mcu", null, { placement: "satellite", attachTo: "mcu_core", anchor: pin("U3", 12) });
block("mcu_pot_adc", ["C50","R21"], "mcu", null, { allowDisconnected: true });
block("mcu_vbus_div", ["C60","R38","R39"], "mcu", null, { allowDisconnected: true });
block("mcu_seed_div", ["C61","R40","R41"], "mcu", null, { allowDisconnected: true });
block("mcu_enc9_pu", ["R24"], "mcu", null, { placement: "satellite", attachTo: "mcu_core", anchor: pin("U3", 48) });
block("mcu_flt", ["R33"], "mcu", null, { placement: "satellite", attachTo: "mcu_core", anchor: pin("U3", 10) });
block("enc_pullups_a", ["R3","R4","R5","R6","R7","R8","R9","R10"], "mcu", null, { allowDisconnected: true });
block("enc_pullups_b", ["R11","R12","R13","R14","R15","R16","R17","R18"], "mcu", null, { allowDisconnected: true });
block("enc_pullups_c", ["R22","R23"], "mcu", null, { allowDisconnected: true });
block("col_pullups", ["R53","R54","R55","R56","R57","R58","R59","R60","R61"], "mcu", null, { allowDisconnected: true });
block("mcu_probes", ["SWDIO","SWCLK","NRST","3V3_P","RX","TX"], "generic", null, { allowDisconnected: true });

// 3. USB/power entry
block("usb_entry", ["U6","C59","R34","R35","R36","R37","D47","D48"], "connector");
block("usb_data_esd", ["D49"], "connector", null, { placement: "satellite", attachTo: "usb_entry", anchor: pin("J1","A6") });
block("usb_shield", ["C53","R26","R27"], "connector", null, { placement: "satellite", attachTo: "usb_entry", anchor: pin("J1", 1) });
block("usb_tvs", ["D46"], "connector", null, { placement: "satellite", attachTo: "usb_entry", anchor: pin("J1","A4B9") });
block("efuse", ["U2","C54","C55","C56","R28","R29","R30","R31","R32"], "power");
block("panel_ldo", ["U4","C57","C58"], "power", null, { allowDisconnected: true });
block("led_buffer", ["U1","R1","R2","C33"], "generic");
block("led_bulk", ["C73"], "generic", null, { placement: "satellite", attachTo: "led_buffer", anchor: pin("LED1", 4) });
block("status_led", ["D50","R42"], "generic", null, { allowDisconnected: true });
block("seed_link", ["R20"], "mcu", null, { allowDisconnected: true });
block("pigtail", ["J2"], "connector", null, { allowDisconnected: true });

// 4. Audio (U7 main + pump/bypass satellites + input divider)
block("audio_amp", ["U7","C63","C64","C65","C66","C70","C71","R45","R46"], "analog");
block("audio_headphone_esd", ["D56","D57"], "analog", null, { allowDisconnected: true });
block("audio_pump_neg", ["C67"], "analog", null, { placement: "satellite", attachTo: "audio_amp", anchor: pin("U7", 8) });
block("audio_pump_pos", ["C69"], "analog", null, { placement: "satellite", attachTo: "audio_amp", anchor: pin("U7", 12) });
block("audio_fly", ["C68"], "analog", null, { placement: "satellite", attachTo: "audio_amp", anchor: pin("U7", 9) });
block("audio_in", ["C62","D51","R43","R44"], "analog", null, { allowDisconnected: true });
block("audio_out_l", ["D54"], "analog", null, { allowDisconnected: true });
block("audio_out_r", ["D55"], "analog", null, { allowDisconnected: true });

// 5. MIDI (isolated cable side at CN4, driver toward CN5)
block("midi_in", ["U8","C72","D52","R47","R48"], "analog");
block("midi_out_sink", ["Q1","R50","R51","R52"], "analog", null, { allowDisconnected: true });
block("midi_out_source", ["R49"], "analog", null, { allowDisconnected: true });

// 6. Local LED bypass: one capacitor per LED, at the LED VDD pin 4
block("led_bp_1", ["C1"], "generic", null, { allowDisconnected: true });
block("led_bp_2", ["C2"], "generic", null, { allowDisconnected: true });
block("led_bp_3", ["C3"], "generic", null, { allowDisconnected: true });
block("led_bp_4", ["C4"], "generic", null, { allowDisconnected: true });
block("led_bp_5", ["C5"], "generic", null, { allowDisconnected: true });
block("led_bp_6", ["C6"], "generic", null, { allowDisconnected: true });
block("led_bp_7", ["C7"], "generic", null, { allowDisconnected: true });
block("led_bp_8", ["C8"], "generic", null, { allowDisconnected: true });
block("led_bp_9", ["C9"], "generic", null, { allowDisconnected: true });
block("led_bp_10", ["C10"], "generic", null, { allowDisconnected: true });
block("led_bp_11", ["C11"], "generic", null, { allowDisconnected: true });
block("led_bp_12", ["C12"], "generic", null, { allowDisconnected: true });
block("led_bp_13", ["C13"], "generic", null, { allowDisconnected: true });
block("led_bp_14", ["C14"], "generic", null, { allowDisconnected: true });
block("led_bp_15", ["C15"], "generic", null, { allowDisconnected: true });
block("led_bp_16", ["C16"], "generic", null, { allowDisconnected: true });
block("led_bp_17", ["C17"], "generic", null, { allowDisconnected: true });
block("led_bp_18", ["C18"], "generic", null, { allowDisconnected: true });
block("led_bp_19", ["C19"], "generic", null, { allowDisconnected: true });
block("led_bp_20", ["C20"], "generic", null, { allowDisconnected: true });
block("led_bp_21", ["C21"], "generic", null, { allowDisconnected: true });
block("led_bp_22", ["C22"], "generic", null, { allowDisconnected: true });
block("led_bp_23", ["C23"], "generic", null, { allowDisconnected: true });
block("led_bp_24", ["C24"], "generic", null, { allowDisconnected: true });
block("led_bp_25", ["C25"], "generic", null, { allowDisconnected: true });
block("led_bp_26", ["C26"], "generic", null, { allowDisconnected: true });

// 7. Matrix diodes at their switch, and encoder/centre-switch diodes at their owners
block("mx_diode_1", ["D1"], "generic", null, { allowDisconnected: true });
block("mx_diode_2", ["D2"], "generic", null, { allowDisconnected: true });
block("mx_diode_3", ["D3"], "generic", null, { allowDisconnected: true });
block("mx_diode_4", ["D4"], "generic", null, { allowDisconnected: true });
block("mx_diode_5", ["D5"], "generic", null, { allowDisconnected: true });
block("mx_diode_6", ["D6"], "generic", null, { allowDisconnected: true });
block("mx_diode_7", ["D7"], "generic", null, { allowDisconnected: true });
block("mx_diode_8", ["D8"], "generic", null, { allowDisconnected: true });
block("mx_diode_9", ["D9"], "generic", null, { allowDisconnected: true });
block("mx_diode_10", ["D10"], "generic", null, { allowDisconnected: true });
block("mx_diode_11", ["D11"], "generic", null, { allowDisconnected: true });
block("mx_diode_12", ["D12"], "generic", null, { allowDisconnected: true });
block("mx_diode_13", ["D13"], "generic", null, { allowDisconnected: true });
block("mx_diode_14", ["D14"], "generic", null, { allowDisconnected: true });
block("mx_diode_15", ["D15"], "generic", null, { allowDisconnected: true });
block("mx_diode_16", ["D16"], "generic", null, { allowDisconnected: true });
block("mx_diode_17", ["D17"], "generic", null, { allowDisconnected: true });
block("mx_diode_18", ["D18"], "generic", null, { allowDisconnected: true });
block("mx_diode_19", ["D19"], "generic", null, { allowDisconnected: true });
block("mx_diode_20", ["D20"], "generic", null, { allowDisconnected: true });
block("mx_diode_21", ["D21"], "generic", null, { allowDisconnected: true });
block("mx_diode_22", ["D22"], "generic", null, { allowDisconnected: true });
block("mx_diode_23", ["D23"], "generic", null, { allowDisconnected: true });
block("mx_diode_24", ["D24"], "generic", null, { allowDisconnected: true });
block("mx_diode_25", ["D25"], "generic", null, { allowDisconnected: true });
block("mx_diode_26", ["D26"], "generic", null, { allowDisconnected: true });
block("mx_diode_27", ["D27"], "generic", null, { allowDisconnected: true });
block("key_diode_37", ["D37"], "generic", null, { allowDisconnected: true });
block("key_diode_38", ["D38"], "generic", null, { allowDisconnected: true });
block("key_diode_39", ["D39"], "generic", null, { allowDisconnected: true });
block("key_diode_40", ["D40"], "generic", null, { allowDisconnected: true });
block("key_diode_28", ["D28"], "generic", null, { allowDisconnected: true });
block("key_diode_29", ["D29"], "generic", null, { allowDisconnected: true });
block("key_diode_30", ["D30"], "generic", null, { allowDisconnected: true });
block("key_diode_31", ["D31"], "generic", null, { allowDisconnected: true });
block("key_diode_32", ["D32"], "generic", null, { allowDisconnected: true });
block("key_diode_33", ["D33"], "generic", null, { allowDisconnected: true });
block("key_diode_34", ["D34"], "generic", null, { allowDisconnected: true });
block("key_diode_35", ["D35"], "generic", null, { allowDisconnected: true });
block("key_diode_36", ["D36"], "generic", null, { allowDisconnected: true });
block("key_diode_42", ["D42"], "generic", null, { allowDisconnected: true });
block("key_diode_43", ["D43"], "generic", null, { allowDisconnected: true });
block("key_diode_44", ["D44"], "generic", null, { allowDisconnected: true });

// 8. Distributed ground / rail probes
block("probe_GND", ["GND"], "generic", null, { allowDisconnected: true });
block("probe_GND1", ["GND1"], "generic", null, { allowDisconnected: true });
block("probe_GND2", ["GND2"], "generic", null, { allowDisconnected: true });
block("probe_GND3", ["GND3"], "generic", null, { allowDisconnected: true });
block("probe_GND4", ["GND4"], "generic", null, { allowDisconnected: true });
block("probe_GND5", ["GND5"], "generic", null, { allowDisconnected: true });
block("probe_GND6", ["GND6"], "generic", null, { allowDisconnected: true });
block("probe_GND7", ["GND7"], "generic", null, { allowDisconnected: true });
block("probe_VBUS", ["VBUS"], "generic", null, { allowDisconnected: true });
block("probe_5V_M", ["5V_M"], "generic", null, { allowDisconnected: true });
block("probe_EFUSE_EN", ["EFUSE_EN"], "generic", null, { allowDisconnected: true });
block("probe_3V3_S", ["3V3_S"], "generic", null, { allowDisconnected: true });

// 9. Electrical placement intent
// 9a. U3 bypass / reference / reset / divider cluster
capCluster(["C27","C28"], { powerNet: "3V3_PANEL", returnNet: "GND", target: pin("U3", 8), maxRows: 1, gap: 0.3, priority: "critical" });
veryNear(pin("C29","1"), pin("U3", 7), "high");
veryNear(pin("C30","1"), pin("U3", 7), "high");
veryNear(pin("C31","1"), pin("U3", 6), "high");
veryNear(pin("C32","1"), pin("U3", 12), "high");
veryNear(pin("C50","1"), pin("U3", 17), "high");
veryNear(pin("R21","2"), pin("U3", 17), "high");
veryNear(pin("C60","1"), pin("U3", 18), "high");
veryNear(pin("R38","2"), pin("U3", 18), "high");
veryNear(pin("C61","1"), pin("U3", 21), "high");
veryNear(pin("R40","2"), pin("U3", 21), "high");
veryNear(pin("R33","1"), pin("U3", 10), "high");
veryNear(pin("R24","1"), pin("U3", 48), "high");
near(block("enc_pullups_a"), block("mcu_core"), "normal");
near(block("enc_pullups_b"), block("mcu_core"), "normal");
near(block("enc_pullups_c"), block("mcu_core"), "normal");
near(block("col_pullups"), block("mcu_core"), "normal");
near(block("mcu_probes"), block("mcu_core"), "high");
// 9b. LED buffer at the head of the chain; bulk cap at the LED supply entry
veryNear(pin("C33","1"), pin("U1", 5), "critical");
veryNear(pin("R2","2"), pin("U1", 2), "high");
veryNear(pin("R1","1"), pin("U1", 4), "critical");
veryNear(pin("R1","2"), pin("LED1", 3), "high");
near(comp("C73"), comp("U1"), "high");
// 9c. USB entry: protection at the connector, CC and data ESD short, shield network
veryNear(pin("D49","5"), pin("J1","A4B9"), "critical");
veryNear(pin("D49","1"), pin("J1","A6"), "critical");
veryNear(pin("D49","3"), pin("J1","A7"), "critical");
veryNear(pin("D46","1"), pin("J1","A4B9"), "critical");
veryNear(pin("D47","1"), pin("J1","A5"), "high");
veryNear(pin("D48","1"), pin("J1","B5"), "high");
veryNear(pin("U6","1"), pin("J1","A5"), "high");
veryNear(pin("U6","2"), pin("J1","B5"), "high");
veryNear(pin("R34","2"), pin("U6", 4), "high");
veryNear(pin("R36","1"), pin("U6", 7), "high");
veryNear(pin("R37","1"), pin("U6", 8), "high");
veryNear(pin("R35","1"), pin("U6", 6), "high");
veryNear(pin("C59","1"), pin("U6", 12), "critical");
veryNear(pin("C53","1"), pin("J1", 1), "high");
veryNear(pin("R26","1"), pin("J1", 1), "high");
veryNear(pin("R27","1"), pin("J1", 1), "low");
// 9d. USB data pair J1 through D49 to the pigtail J2 (Seed onboard USB)
signalPath("usb_dn", [
  [pin("J1","A7"), pin("D49","3"), { maxDistance: 6, preferFacingPads: true }],
  [pin("D49","4"), pin("J2","2"), { maxDistance: 60 }],
], { priority: "critical", shape: "flexible" });
signalPath("usb_dp", [
  [pin("J1","A6"), pin("D49","1"), { maxDistance: 6, preferFacingPads: true }],
  [pin("D49","6"), pin("J2","3"), { maxDistance: 60 }],
], { priority: "critical", shape: "flexible" });
near(comp("J2"), comp("U5"), "high");
// 9e. eFuse in the PWR_IN -> 5V_MAIN path near the rear-switch return; panel LDO from PWR_IN
veryNear(pin("C54","1"), pin("U2", 5), "critical");
veryNear(pin("C55","1"), pin("U2", 6), "critical");
veryNear(pin("C56","1"), pin("U2", 7), "high");
veryNear(pin("R28","2"), pin("U2", 1), "high");
veryNear(pin("R29","1"), pin("U2", 1), "high");
veryNear(pin("R30","2"), pin("U2", 2), "high");
veryNear(pin("R31","1"), pin("U2", 2), "high");
veryNear(pin("R32","1"), pin("U2", 9), "high");
veryNear(pin("C57","1"), pin("U4", 2), "critical");
veryNear(pin("C58","1"), pin("U4", 3), "critical");
near(block("efuse"), comp("SW29"), "high");
near(block("panel_ldo"), block("mcu_core"), "high");
// 9f. Audio: pump / bypass cluster and input coupling at U7
veryNear(pin("C67","1"), pin("U7", 8), "high");
veryNear(pin("C69","1"), pin("U7", 12), "high");
veryNear(pin("C68","1"), pin("U7", 9), "high");
veryNear(pin("C68","2"), pin("U7", 11), "high");
veryNear(pin("C70","1"), pin("U7", 14), "critical");
veryNear(pin("C71","1"), pin("U7", 14), "critical");
veryNear(pin("C63","1"), pin("U7", 1), "high");
veryNear(pin("C64","2"), pin("U7", 2), "high");
veryNear(pin("C65","2"), pin("U7", 3), "high");
veryNear(pin("C66","1"), pin("U7", 4), "high");
veryNear(pin("R45","2"), pin("U7", 13), "high");
veryNear(pin("R46","1"), pin("U7", 13), "high");
veryNear(pin("D56","1"), pin("CN3", 4), "high");
veryNear(pin("D57","1"), pin("CN3", 2), "high");
veryNear(pin("R43","2"), pin("U5", 16), "high");
veryNear(pin("C62","1"), pin("U5", 16), "high");
veryNear(pin("D51","1"), pin("CN1", 4), "high");
veryNear(pin("D54","1"), pin("CN2", 4), "high");
veryNear(pin("D55","1"), pin("CN2", 2), "high");
// 9g. MIDI: isolated cable side at CN4; driver toward CN5
veryNear(pin("R47","1"), pin("CN4", 2), "high");
veryNear(pin("U8","2"), pin("CN4", 4), "high");
veryNear(pin("C72","1"), pin("U8", 6), "critical");
veryNear(pin("D52","1"), pin("U8", 1), "high");
veryNear(pin("D52","2"), pin("U8", 2), "high");
veryNear(pin("R48","1"), pin("U8", 4), "high");
veryNear(pin("R48","1"), pin("U5", 31), "high");
veryNear(pin("R49","2"), pin("CN5", 2), "high");
veryNear(pin("R50","2"), pin("CN5", 4), "high");
veryNear(pin("R50","1"), pin("Q1", 3), "high");
veryNear(pin("R51","2"), pin("Q1", 1), "high");
veryNear(pin("R52","1"), pin("Q1", 1), "high");
veryNear(pin("R51","1"), pin("U5", 32), "high");
// 9h. Status LED, Seed link and probe points beside their nodes
veryNear(pin("R42","1"), pin("U3", 33), "high");
veryNear(pin("D50","1"), pin("R42", 2), "high");
veryNear(pin("R20","2"), pin("U5", 15), "high");
veryNear(pin("VBUS","1"), pin("J1","A4B9"), "high");
veryNear(pin("5V_M","1"), pin("U2", 6), "high");
veryNear(pin("EFUSE_EN","1"), pin("U2", 1), "high");
veryNear(pin("3V3_S","1"), pin("U5", 38), "high");
near(comp("GND"), block("mcu_probes"), "high");
near(comp("GND1"), block("mcu_probes"), "high");
near(comp("GND2"), comp("U7"), "high");
near(comp("GND3"), comp("J1"), "high");
near(comp("GND4"), comp("U8"), "high");
near(comp("GND5"), comp("CN5"), "high");
near(comp("GND6"), comp("ENC08"), "high");
near(comp("GND7"), comp("SW29"), "high");
// 9i. Cluster anchors
near(block("usb_entry"), comp("J1"), "high");
near(block("led_buffer"), comp("LED1"), "high");
near(block("led_bulk"), comp("LED1"), "high");
near(block("audio_amp"), comp("CN3"), "high");
near(block("midi_in"), comp("CN4"), "high");
near(block("midi_out_sink"), comp("CN5"), "high");
near(block("midi_out_source"), comp("CN5"), "high");
near(block("pigtail"), comp("U5"), "high");
near(block("mcu_core"), comp("U5"), "high");

// 10. Local LED bypass capacitors at their LED VDD pin 4
veryNear(pin("C1","1"), pin("LED1", 4), "normal");
veryNear(pin("C2","1"), pin("LED2", 4), "normal");
veryNear(pin("C3","1"), pin("LED3", 4), "normal");
veryNear(pin("C4","1"), pin("LED4", 4), "normal");
veryNear(pin("C5","1"), pin("LED5", 4), "normal");
veryNear(pin("C6","1"), pin("LED6", 4), "normal");
veryNear(pin("C7","1"), pin("LED7", 4), "normal");
veryNear(pin("C8","1"), pin("LED8", 4), "normal");
veryNear(pin("C9","1"), pin("LED9", 4), "normal");
veryNear(pin("C10","1"), pin("LED10", 4), "normal");
veryNear(pin("C11","1"), pin("LED11", 4), "normal");
veryNear(pin("C12","1"), pin("LED12", 4), "normal");
veryNear(pin("C13","1"), pin("LED13", 4), "normal");
veryNear(pin("C14","1"), pin("LED14", 4), "normal");
veryNear(pin("C15","1"), pin("LED15", 4), "normal");
veryNear(pin("C16","1"), pin("LED16", 4), "normal");
veryNear(pin("C17","1"), pin("LED17", 4), "normal");
veryNear(pin("C18","1"), pin("LED18", 4), "normal");
veryNear(pin("C19","1"), pin("LED19", 4), "normal");
veryNear(pin("C20","1"), pin("LED20", 4), "normal");
veryNear(pin("C21","1"), pin("LED21", 4), "normal");
veryNear(pin("C22","1"), pin("LED22", 4), "normal");
veryNear(pin("C23","1"), pin("LED23", 4), "normal");
veryNear(pin("C24","1"), pin("LED24", 4), "normal");
veryNear(pin("C25","1"), pin("LED25", 4), "normal");
veryNear(pin("C26","1"), pin("LED26", 4), "normal");
// 11. Matrix diodes beside their switch and encoder/centre diodes at their owners
veryNear(pin("D1","2"), pin("SW1", 2), "normal");
veryNear(pin("D2","2"), pin("SW2", 2), "normal");
veryNear(pin("D3","2"), pin("SW3", 2), "normal");
veryNear(pin("D4","2"), pin("SW4", 2), "normal");
veryNear(pin("D5","2"), pin("SW5", 2), "normal");
veryNear(pin("D6","2"), pin("SW6", 2), "normal");
veryNear(pin("D7","2"), pin("SW7", 2), "normal");
veryNear(pin("D8","2"), pin("SW8", 2), "normal");
veryNear(pin("D9","2"), pin("SW9", 2), "normal");
veryNear(pin("D10","2"), pin("SW10", 2), "normal");
veryNear(pin("D11","2"), pin("SW11", 2), "normal");
veryNear(pin("D12","2"), pin("SW12", 2), "normal");
veryNear(pin("D13","2"), pin("SW13", 2), "normal");
veryNear(pin("D14","2"), pin("SW14", 2), "normal");
veryNear(pin("D15","2"), pin("SW15", 2), "normal");
veryNear(pin("D16","2"), pin("SW16", 2), "normal");
veryNear(pin("D17","2"), pin("SW17", 2), "normal");
veryNear(pin("D18","2"), pin("SW18", 2), "normal");
veryNear(pin("D19","2"), pin("SW19", 2), "normal");
veryNear(pin("D20","2"), pin("SW20", 2), "normal");
veryNear(pin("D21","2"), pin("SW21", 2), "normal");
veryNear(pin("D22","2"), pin("SW22", 2), "normal");
veryNear(pin("D23","2"), pin("SW23", 2), "normal");
veryNear(pin("D24","2"), pin("SW24", 2), "normal");
veryNear(pin("D25","2"), pin("SW25", 2), "normal");
veryNear(pin("D26","2"), pin("SW26", 2), "normal");
veryNear(pin("D27","2"), pin("SW27", 2), "normal");
veryNear(pin("D37","2"), pin("ENC01","E"), "normal");
veryNear(pin("D38","2"), pin("ENC02","E"), "normal");
veryNear(pin("D39","2"), pin("ENC03","E"), "normal");
veryNear(pin("D40","2"), pin("ENC04","E"), "normal");
veryNear(pin("D28","2"), pin("ENC05","E"), "normal");
veryNear(pin("D29","2"), pin("ENC06","E"), "normal");
veryNear(pin("D30","2"), pin("ENC07","E"), "normal");
veryNear(pin("D31","2"), pin("ENC08","E"), "normal");
veryNear(pin("D32","2"), pin("SW32", 2), "normal");
veryNear(pin("D33","2"), pin("SW33", 2), "normal");
veryNear(pin("D34","2"), pin("SW34", 2), "normal");
veryNear(pin("D35","2"), pin("SW35", 2), "normal");
veryNear(pin("D36","2"), pin("SW36", 2), "normal");
veryNear(pin("D42","2"), pin("SW43", 3), "normal");
veryNear(pin("D43","2"), pin("SW42", 3), "normal");
veryNear(pin("D44","2"), pin("SW44", 3), "normal");


// Keep independently movable support groups near their receiving pins, without
// forcing all 56 MCU-region parts into one rigid placement family.
near(comp("C50"), pin("U3", 17), "high");
near(comp("C60"), pin("U3", 18), "high");
near(comp("C61"), pin("U3", 21), "high");
near(block("audio_headphone_esd"), comp("CN3"), "high");

// 12. Output and solver (GND is the ignored return net; placement is provisional)
silkscreen.designators({ enabled: true, height: 1, rotations: [0, 90], margin: 0.25 });
solver({ grid: 1, ignoredSignals: ["GND"], compactness: "normal" });

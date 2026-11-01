# 1 — Finish power and USB

Start after: completed A1/A2 inspection · [Plan/rules](../../schematic-plan.md)
Circuit sources: [power](../../power.md), [pin connections](../../power-connections.md), [USB](../../io.md)

## Starting findings

[A1](../completed/A1.md): power/USB absent; placeholder rails have no source. [A2](../completed/A2.md): power/USB library pins verified; `+5V`/`+5V_LED` become `5V_MAIN`, `VCC` becomes `3V3_PANEL`. Recheck current state before editing.

## Do

Inspect existing parts, then complete USB-C, protection, switch terminals, CC, LDO, eFuse, ADC dividers, status LED, shield and protected micro-USB pigtail. Connect power-management GPIOs and shared rails using the existing MCU symbols. Reuse correct parts/wires; check every changed pin, value/rating, polarity and default state. Label still-unfinished downstream endpoints.

## Done when

Power/USB electrical paths and all local support parts are connected and checked; no bypass around switch/eFuse; Seed VIN/header USB stay NC. Save and run scoped schematic ERC/netlist checks. Record unfinished-area warnings separately.

## Result

Status: PASS (schematic block) — 31 October 2026. Checkpoint: pre-edit `t6an2c6qbbf0ep53`; final `15iu5qtb64wtezwd` (saved).
Changed: USB-C, TVS/CC/data ESD, rear 3-pad external-switch harness, TPS259470 eFuse, TLV704 LDO, TUSB320 CC, 1 kV shield capacitor, DNP bond, ADC dividers, status LED, 5-pin micro-USB pigtail connector; rails renamed to `5V_MAIN`/`3V3_PANEL`; G0 PB10/PB11/PB12/PB13/PF0/PF1/PA1/PA4 wired.
Checked: [netlist](evidence/01_MD-01_power_usb_netlist_protel2.txt), 33/33 scoped assertions and [native check](evidence/01_MD-01_schematic_check.txt); native detail remains unavailable (aggregate 14 warnings).
Open: owner-supplied switch: J3.1→VBUS_PORT, J3.2→PWR_IN, J3.3 optional. BOM codes/footprints and pigtail shield/strain relief in tasks 4–5. Some 0603 capacitor ratings are not CAD-encoded; reconcile in task 4. NC: USB SBU, TUSB320 ID, eFuse AUXOFF/ITIMER, LDO NC, pigtail ID, J3.3. Other blocks unfinished.

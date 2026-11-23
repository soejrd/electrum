# 1 — Finish power and USB

Start after: completed A1/A2 inspection · [Plan/rules](../../schematic-plan.md)
Circuit sources: [power](../../power.md), [pin connections](../../power-connections.md), [USB](../../io.md)

## Starting findings

[A1](../completed/A1.md): power/USB absent; placeholder rails have no source. [A2](../completed/A2.md): power/USB library pins verified; `+5V`/`+5V_LED` become `5V_MAIN`, `VCC` becomes `3V3_PANEL`. Recheck current state before editing.

## Do

Inspect existing parts, then complete USB-C, protection, direct VBUS_PORT/PWR_IN connection, CC, LDO, eFuse, ADC dividers, status LED, shield and protected micro-USB pigtail. Connect power-management GPIOs and shared rails using the existing MCU symbols. Reuse correct parts/wires; check every changed pin, value/rating, polarity and default state. Label still-unfinished downstream endpoints.

## Done when

Power/USB electrical paths and all local support parts are connected and checked; no bypass around the eFuse; Seed VIN/header USB stay NC. Save and run scoped schematic ERC/netlist checks. Record unfinished-area warnings separately.

## Result

Status: PASS (schematic block; final-file consistency owner-confirmed 19 November 2026). Original block PASS: 31 October, checkpoints `t6an2c6qbbf0ep53` → `15iu5qtb64wtezwd`; [netlist](evidence/01_MD-01_power_usb_netlist_protel2.txt), 33/33 assertions and [native check](evidence/01_MD-01_schematic_check.txt) describe that dated revision.

Owner reports SW29 removed and VBUS_PORT directly connected to PWR_IN in schematic/PCB; J3 remains retired. Documentation specifies standby/wake through the existing PB12-controlled eFuse, with no extra schematic parts. Owner confirms final-file consistency complete. This documentation update performed no editor commands, independent CAD checks or exports.

PJ-3200 jack replacement and affected release checks/exports remain before ordering; see the [release result](../pcb/06-check-release.md#result). Later validation: shutdown/wake firmware and bench measurements of standby current, back-power, rail decay, audio transients and wake behavior. Circuit requirements remain in [power](../../power.md) and [connections](../../power-connections.md).

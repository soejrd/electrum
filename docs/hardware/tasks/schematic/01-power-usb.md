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

Status: PASS (scoped 5 V connectivity check, 26 November 2026; not full schematic approval). Open Schematic1_3/P1 `7a7b93f5d8f0067b`; checkpoint `ba6w7sxm8coxpk62`, native netlist operation `mutation:27c2c1a8`. No schematic edits.

MCP connectivity and fresh native Protel2 export agree: 5V_MAIN has 66 pins, including U2.6, J2.1, all 26 LED VDDs, U1.5, U7.6/14, U8.6, bypass/bulk capacitors and R64.1. VBUS_PORT has 12 pins, including both J1 VBUS groups, protection, U2.5, U4.2 and input support. PWR_IN is merged into VBUS_PORT; no eFuse bypass found. Historical comparison accounts for changed LED pin numbering, added indicator/probes and retired J3. No missing 5 V connection found.

Additional native DRC disconnected (`mutation:ccae49df`); completion/checkpoint unconfirmed, wait returned the same error, no replay. Firmware/bench validation and [release checks](../pcb/06-check-release.md#result) remain. [Original netlist/checks](evidence/01_MD-01_power_usb_netlist_protel2.txt) describe the historical revision.

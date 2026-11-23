# 05 - MD-01 PCB1_1 (Board2) phase-5.0 baseline - 5 November 2026

> Superseded 9 November 2026: the owner's target is **Board1 / Schematic1 / PCB1**, not Board2/PCB1_1. Board1 has since gained the 19 test points, the rear slide switch SW29 (harness connector J3 retired) and SW37/D41, so the "Board1 still carries J3 and lacks the test points" line below is out of date. This file remains the 5 November PCB1_1 baseline record.

Host/editor: EasyEDA Pro desktop v41.2.1-jlc-sa-win-x64.6, editVersion 3.2.209.
Copilot extension 1.3.2, MCP runtime easyeda-copilot-mcp 1.3.2 (CLI daemon id `sfrp`).
Instance 2711314c-9504-47e7-86f2-af7922c2f919, project MD-01.
Worked document: the OPEN PCB `4f1e3261a2e5879a` (PCB1_1, parent Board2), linked page `38b937ff1294ed6e` (Schematic1_1 P1).
Baseline checkpoint: `73c9tdp6iwcx2zc1` (name: task5.0 baseline PCB1_1 before edits). Read-only execute_js checkpoints after it: rgp54cyrffm9noe8, m7xpxr8fsgmfbz85, kl1ilc2612q1fecd, z9sg4c1e0w1yvcuh, 93h5mk1a5ef50ckz, rcx2srp16qkcyocv, 45wi18ik5vcolqct, 9hd61tvbfgvnton9, i6xfop7a9wqqe55h, khz1z260fkmlfidm.

## Board geometry (CAD-proven)
- Outline: single BOARD_OUTLINE polyline (id f16914db949e2ed1), rectangle 8188.9764 x 4055.1181 mil = 208.000 x 103.000 mm, corner (0,0).
- Copper layers: 2 (TOP id1, BOTTOM id2). All 277 components on Top (layer 1). No vias, no copper lines, no pours/polygons, no fills. Board is fully unrouted.
- Pads: 885 total (597 Top-only, 288 MULTI). 296 primitive pads carry holes: 128 x 1.300 mm round, 45 x 1.600 mm round, 12 x 1.200 mm round, 14 x 1.000 mm round, 3 x 1.100 mm round, 40 x 1.100 mm round, plus slots (2.4x2.5 mm etc. per footprint). Board thickness is not stored (LAYER_PHYS material FR4, thickness not set: shows 59.449 for the core in the saved source).

## Placement state
- 81 components sit inside the outline (fixed panel/interface set); 196 are parked outside (unplaced support parts). See 05_MD-01_PCB1_1_component_poses.csv (all 277, native mil + rotation + lock) and 05_MD-01_PCB1_1_fixed_objects.csv (the 81 inside, in mm).
- Only OLED1 is primitive-locked. The rest are unlocked. Fixed through-hole parts have no explicit lock, so their coordinates above are the preservation baseline.

## Connectivity
- PCB netlist export: 165 nets, 277 components (05_MD-01_PCB1_1_netlist.json).
- The open PCB1_1 matches its linked Schematic1_1 exactly: 165 nets, zero net-name and zero pin-membership differences.
- Board1 (cf41a4c7d7486dde) is a separate board duplicated in the same project; it still carries J3 and lacks the test points. The live board is Board2/PCB1_1 and it has the deviations below.

## Connectivity deviations vs the task-4 netlist (board cf41 / 04 export)
Documented change: the rear-switch connector J3 was replaced by an on-board slide switch SW29 (SK12D07VG5-1, same device the owner supplies), and 19 Test-Point-0.5mm probe pads were added. The PCB1_1-to-Schematic1_1 reconciliation is exact, so these are intended schematic changes, not PCB desync.
Deviations (all explained by SW29 + test points):
- VBUS_PORT: PCB only adds SW29-3 and test point VBUS (schematic J3-1 is now SW29-3).
- PWR_IN: PCB drops J3-2, adds SW29-2 (schematic).
- GND: PCB adds probe points GND, GND1..GND7.
- 5V_MAIN: PCB adds 5V_M probe and LED_END probe.
- 3V3_PANEL: PCB adds 3V3_P probe. 3V3_SEED: adds 3V3_S probe.
- NRST/SWDIO/SWCLK_BOOT0/EFUSE_EN: each gains one probe pad.
- PANEL_MAIN_TX: adds TX probe (routes PANEL_MAIN_TX to RX probe label); PANEL_MAIN_RX adds RX probe.

## Baseline DRC (native EasyEDA, 05_MD-01_PCB1_1_baseline_drc.json)
- Connection Error: 738 (expected: every net unrouted).
- Clearance Error: 16 SMD-pad-to-SMD-pad, rule copperThickness1oz (>= 0.152 mm). Pairs cluster on U2/U7/U8/D57/C67 and R38/R39/D43/D44/C29 - physical crowding from provisional support-part placement next to the fixed parts, to be fixed in placement/routing phases.

## DRC / net-class state read from the board
- Rule template: JLCPCB Capability (Two Layers Board).
- Global limits (1 oz): track min 0.127 / def 0.254 / max 2.54 mm; clearance track-track 0.102, track-pad/via 0.152, track-copper 0.254, track-board 0.3, track-hole 0.176 mm; via 0.5/0.61 mm, drill 0.3/0.305 mm.
- Net classes present: GND, 5V_MAIN, 3V3_PANEL, VBUSPORT (one net each, no per-class width yet). No differential pairs, no matched-length groups.

# 5 â€” Build the PCB

Start after: task 4 passed and this PCB task/phase requested Â· [Plan/rules](../../schematic-plan.md)
Circuit sources: [BOM](../../bom.md), [hardware](../../../../hardware.md), saved schematic/netlist from task 4
Placement and routing reference: [designator placement guide](../../pcb-placement.md)

## Restart scope â€” 5 November 2026

Owner reports that fixed hardware remains on the board, other components are parked outside it, and all nets are unrouted. Inspect this state before editing; it has not been verified by this plan. Reuse the existing linked PCB and completed schematic.

- Preserve board outline and every already-positioned panel/interface part: switches, encoders, pot, five jacks, LEDs, USB connector, display and power-switch interface. Record exact coordinates, rotation and side before editing; lock these objects where supported. Only the Daisy Seed/module sockets may move as an assembly, preserving socket geometry. Resolve ambiguous fixed objects in phase 5.0.
- Two copper layers, 1 oz copper; all components on top. Bottom copper remains available for routing and ground. Fixed through-hole pads/holes consume space on both copper layers.
- Under the OLED is available placement volume, subject to actual underside height, four standoffs, left-side four-pin connector, fasteners and service access. Include the Seed and its micro-USB plug/cable in the height check.
- Pigtail termination uses five pins, not the plastic housing depicted by `CONN-TH-5P-P2.50_HX-2.54mm-5p-wz-ms`. See [I/O mechanical exception](../../io.md#pigtail-layout-exception) for the allowed drawing overlap. Keep its existing position if already fixed on the board.
- Keep selected circuits, pin assignments and parts. A routing problem is not authorization to swap MCU pins, shrink footprints, move fixed hardware or change layer count.

Execute the requested phase and stop at its gate. A request for all of task 5 authorizes sequential phases; passing a gate then requires evidence, not repeated permission. Failed feasibility returns to movable placement. If the fixed constraints still prevent a solution, report the specific obstructed corridor and required space; ask before changing constraints.

## 5.0 â€” Capture geometry and establish rules

Read [EasyEDA operating rules](../../../easyeda.md#agent-operating-rules) before tool use. Identify the actual host, editor instance, project and PCB; verify available tool capabilities. Serialize commands and observe unknown-outcome handling. Save a named checkpoint before edits.

1. Export the current PCB placement/net data and top/bottom views. Record outline dimensions, holes, slots and fixed-object transforms in `evidence/05-â€¦` files. Compare current nets/footprints with task 4 and subsequent BOM substitutions; inspect differences before any schematic-to-PCB update.
2. Verify actual footprint pad mappings and panel alignment, including Seed sockets, OLED connector, pot, encoders, USB and jacks. Distinguish CAD/document checks from physical jack continuity, which remains required before ordering.
3. Establish mechanical envelopes: bodies, through-hole pads, OLED underside/standoffs, Seed underside/plug/cable, C73 can, soldering/rework access and enclosure clearance. Extract what CAD proves; ask for missing physical measurements after at most two targeted attempts. Unverified height cannot count as usable space.
4. Obtain fabrication stack-up, board thickness, minimum track/space, hole/via limits and copper-to-edge/slot rules for the intended process. Configure DRC and net classes using the placement guide's width targets. Record actual USB pair width/gap from the selected stack-up and any documented limitation. Do not claim impedance from a generic width.
5. Record current allocation, route length and voltage-drop/temperature assumptions for each power trunk/branch. Reserve room for the guide's starting widths; finalize sizing against actual routes. Narrow signal escapes require explicit process-compatible width/clearance rules; power bottlenecks require separate current/drop checks.

**Gate:** identifiable saved baseline, fixed-object list, reconciled connectivity, usable mechanical area and routing rules. Missing measurements/rules block dependent placement or routing; finish independent checks and ask one concise question listing what was tried and what is needed.

## 5.1 â€” Floorplan and reserve routing space

Place functional clusters provisionally, including their support parts and routing spaceâ€”not IC bodies alone. Use the placement guide for exact capacitor/resistor ownership.

| Region | Placement objective |
| --- | --- |
| USB/power entry | J1 protection and U6 at entry; U2 near switched return J3, with broad input/output paths. U4 and capacitors need supply access and thermal copper. |
| Panel MCU U3 | Compare up to two plausible positions/orientations against actual matrix/encoder fan-in, pad escapes, OLED, pot ADC, SWD access and power corridors. Reserve the entire bypass/reference/reset cluster. |
| Seed U5 | Start from owner position; shift only if it improves USB/pigtail, audio, UART or clearance. Include sockets, insertion/removal, BOOT/RESET and cable bend. |
| Audio | U7 near CN3 with complete charge-pump/bypass cluster; input divider/filter toward Seed input. Keep noisy supply routes out of the sensitive input area. |
| MIDI | U8 near CN4 with cable-side isolation; Q1/output resistors toward CN5. |
| Distributed controls/LEDs | Local LED capacitors and matrix diodes at their owners; U1/R1 at LED chain start and C73 at LED supply entry. |

Reserve continuous corridors for shared power, LED feeds, Seed feed, USB pair, audio and dense MCU fan-out. Include clearance on both sides, via lands, through-hole obstructions and return copper. A corridor's width is not just its trace width. Keep bottom GND as continuous as practical and account for every proposed bottom crossing.

Reserve top-accessible G0 SWDIO/SWCLK/NRST/GND/target-reference pads, Seed recovery access, and probe points for VBUS_PORT, PWR_IN, 5V_MAIN, 3V3_PANEL and 3V3_SEED with nearby ground. Existing accessible pads may serve; place rail probes without extending sensitive nodes. Record probe/rework access with modules installed or the explicit service removal sequence. Target reference pads are not power inputs.

**Gate:** annotated floorplan with actual cluster envelopes, corridor widths, test access and rationale for U3/U5 positions. Every component has a proposed location inside the outline, all on top, without mechanical conflicts. Area occupancy or short ratsnest lines alone do not prove routability.

## 5.2 â€” Prove the congested routes before freezing placement

Use real DRC-compliant trial routes on the linked board, saved at a checkpoint. Retain good routes. Route critical local bypass/pump loops, USB, power trunks/branches and the most congested MCU/control passages before committing the remaining signals.

- Use intended widths/pours; inspect USB connector escapes, eFuse pads, LED feeds, via transitions and thermal spokes for neck-downs.
- Prove the paths through the tightest fixed-control gaps and MCU fan-out using the actual pad geometry. Include representative competing routes on both layers, not a single isolated trace.
- Refill provisional ground pours and inspect reference continuity, return detours, islands and the MIDI/shield exceptions. Demonstrate that power and signal corridors can coexist.
- Calculate power-path voltage drop from actual lengths, necks and via paths, including return and known connector/harness resistance. Separate unknown cable/contact values from calculated copper values. Review current/thermal capability against phase 5.0 assumptions.

**Gate:** critical routes fit at their intended rules, local loops and ground returns are credible, and remaining unrouted nets have identified escape/corridor capacity. Record screenshots and bottleneck checks. Rework movable clusters if this fails; do not rescue placement by globally reducing trace widths. This is a feasibility gate, not final routing sign-off.

## 5.3 â€” Complete placement and routing

Freeze validated cluster positions. Finish remaining control, matrix, encoder, display and interface routes using the placement guide's routing priorities. Keep local loops and reserved power/USB paths intact. Refill copper and run DRC/unrouted checks after each functional batch; compare fixed-object transforms against the baseline.

Resolve every remaining airwire, unintended short, clearance failure and disconnected pour. Inspect actual high-current paths, ground continuity, isolated MIDI input and USB shield coupling manually. Any late placement change must recheck affected phase-5.2 routes and mechanical clearance.

**Gate:** all intended connections routed, fixed hardware unchanged, top-only component placement confirmed, no unexplained DRC errors, and no unresolved current-path/clearance conflicts. Save a checkpoint and board/net/rule exports for task 6.

### Remaining-work strategy for PCB1_1 â€” reviewed 9 November 2026 (superseded)

Superseded the same day: the owner selected Board1/PCB1 and completed its routing, so this strategy is retained only as the PCB1_1 record.

Read-only MCP review of the live MD-01 / Board2 / PCB1_1 (`4f1e3261a2e5879a`) found 277 components, 2,027 track segments and 349 vias. Native DRC reproduced the pause record's 140 disconnected-object errors across 45 nets (17 objects on GND) and 21 slot-region-to-track clearance failures. These counts are not airwire counts or a percentage complete. No operations were active in this MCP process; no CAD edits or pour rebuild were made during this review. Matching headline counts do not establish an exact revision match.

Keep useful routing and the fixed panel. Replace broad completion attempts with the following sequence:

1. **Establish one resumption baseline.** Re-read current source, rules, fixed transforms and connectivity; compare against the paused export before reusing any prepared geometry. Save a named checkpoint before edits. Maintain one remaining-net table in the batch evidence, identifying disconnected pad groups, local escape, shared corridor and blocker. Reuse the existing capture/geometry tools; avoid another family of near-identical trial scripts or whole-board exports for individual lookups.
2. **Repair the known slot violations.** Resolve native primitive IDs and plan affected matrix/control tracks together around the actual switch slots on both layers, retaining the 0.3 mm slot rule. Recheck affected nets and the full native DRC. Repair the existing 21 violations before treating adjacent passages as available routing capacity.
3. **Validate the prepared 11-net candidate in small portions.** `05_rework_safe_batch_plan.json` is an unapplied option, not an approved solution. It proposes 445 segments and 101 vias; inspect detours, added obstacles and ground fragmentation as well as collision checks. Start with one small corridor-compatible subset, then native-check it before expanding. Reject a subset that breaks completed connections or consumes space needed by harder remaining nets; do not apply all eleven merely because its offline geometry check passed.
4. **Solve the difficult escapes and corridors deliberately.** Plan U3 exits, encoder branches/pull-ups and matrix passages jointly on both layers. R8/ENC3_A specifically needs a local escape study; failure of a straight via relocation is not proof of infeasibility. Use scoped router passes for open corridors and focused native/SDK geometry for diagnosed local repairs. If routing exposes a placement defect, return only the affected movable support cluster to 5.1/5.2 and revalidate its routes/mechanics. Preserve fixed hardware, circuits, pin assignments and layer count. After at most two targeted attempts at an unresolved blocker, state the exact obstruction and ask the owner; continue independent work only.
5. **Verify every retained batch.** Choose a few nets sharing a corridor, rather than an entire functional family regardless of congestion. Declare the exact copper replacement scope and preserve completed connections outside it. After applying, rebuild affected pours, run whole-board native DRC and compare per-net connectivity, clearance findings and protected geometry/rules with the baseline. Accept only the intended improvement without unrelated regressions; repair a local defect or restore the matching pre-batch checkpoint after operations terminate. Record elapsed planning/routing/apply/check time, completed nets, residual pad groups, new errors, via additions and checkpoint/operation IDs. A lower total error count alone cannot hide a newly broken net. Do not repeat broad rejected runs or increase search budgets without a diagnosed reason.
6. **Finish ground and critical-path review.** Preserve critical returns throughout routing; repair required local ground islands as they arise. Once signals stabilize, rebuild both pours and inspect actual fill, stitches, necks and all required GND connections. Resolve USB reference continuity explicitly: the earlier 5.2 record reports foreign copper interrupting the reference corridor; accepted unverified Full Speed impedance does not close that separate finding. Recheck power and return paths using final route lengths/necks/vias and separate unknown harness/contact losses. Finish interface/audio routes and check isolated MIDI/shield intent before the existing 5.3 gate.

Earlier 5.2 evidence proves only its saved revision and stated checks. Current GND disconnections, slot violations and the USB reference finding must be closed on the final revision; the historical PASS is not a waiver. The next execution batch is baseline reconciliation plus slot repair, not a new whole-board autoroute. This plan review does not resume CAD routing or claim task 6 readiness.

PCB1 baseline read 9 November 2026 (read-only; nothing written): 277 components, 35 tactile switches, harness connector J3 at (96.1, 101.3) mm, no SW29/SW37/D41; 561 vias, 164 nets carrying copper, 2 pours; outline 208 Ã— 103 mm. Prepared targets: SW29 â†’ (10.54, 101.09) mm rotation 180 at the rear-left edge; SW37 â†’ (109.9, 44.9) mm, the empty slot between SW34 and SW36; D41 â†’ a free spot beside SW37, chosen after the import (existing diode pairs sit around x â‰ˆ 74.5 and 119.8 mm). Importing deletes J3, so copper attached to its old `PWR_IN`/`VBUS_PORT` pads may be left dangling and must be reviewed.

**Schematic changes imported into PCB1 â€” 9 November 2026.** Owner decision: work on **Board1 â€” Schematic1 (`cf41a4c7d7486dde`) / PCB1 (`5d6a947680556033`)**; the 5.1â€“5.3 checkpoints on `PCB1_1` (`4f1e3261a2e5879a`) are not this target. Schematic1 gained the missing sixth panel button **SW37** (B3F-4055) with matrix diode **D41** (1N4148W) on row 5 / column 9 = `BUTTON_36` (checkpoint `8o3tviuq5zgicqs3`, operation `mutation:448637e4`), and the rear slide switch **SW29** (SK12D07VG5) replacing the retired harness connector **J3** (checkpoint `a76zo9y6hx7xoo1k`, operation `mutation:c91b42c2`). The owner confirmed the EasyEDA import dialog; PCB1 now carries all three.

**PCB1 import and placement â€” 9 November 2026.** The owner confirmed the EasyEDA import dialog: J3 was deleted and **SW29, SW37, D41** added (PCB1 now 279 components). Native poses set (mil): SW29 (415, 3980) rotation 180 at the rear-left edge; SW37 (4326.5514, 1767.7165) rotation 270 in the empty panel slot; D41 (4715, 1767.7165) rotation 0 beside SW37; the `GND7` probe was moved (456.0225, 3993.3071) â†’ (456, 3780) because it sat inside SW29's footprint. Checked: no component-to-component overlap (nearest neighbours SW29â€“GND7 204, SW37 none within 330, D41â€“D36 306 mil), no component off-board. Native DRC after placement: **10 connection errors** â€” the six new/changed pads (SW29-3/2, SW37-4/2, D41-1/2) plus four objects already disconnected after the import (D49_5, C57_1, MATRIX_ROW5 "e111", SW18_4) â€” and **96 clearance errors**: 48 involve the existing GND fills and must be re-judged after a pour refill (the fill predates the new holes/pads), while 48 are real pad/hole-to-track/via conflicts where the inserted parts sit on existing copper (TH Pad to Track 19, Hole to Track 11, Hole to TH Pad 8, TH Pad to Via 4, Hole to Hole 3, TH Pad to TH Pad 2, Hole to Via 1). No routing was changed by this task. The owner then completed the routing on PCB1 itself and edited the probe pads (all enlarged to 1 mm, `5V_M` replaced by a through-hole test point, six standalone `GND` pads added). Re-read 9 November 2026: native DRC returns **no violations**; schematicâ†”PCB net agreement is exact (743 netted pads, 166 nets, no mismatches); 279 components, all on Top, none off-board.

## Done when

Phases 5.0â€“5.3 pass with evidence tied to the same board revision. Update the Result below (maximum 150 words) and the execution-plan status. Task 6 separately performs release review, fabrication/assembly export inspection and the remaining pre-order physical checks; task 5 does not order manufacturing.

## Agent prompt

> Execute **phase 5.0 only** of `docs/hardware/tasks/pcb/05-build-pcb.md` using EasyEDA Pro MCP. Read its references and operating rules, inspect the existing linked board, preserve the fixed parts, establish the baseline and rules, update its Result with actual checks and evidence, then stop. Ask after two targeted attempts if essential information is missing. Do not claim later phases passed.

For later runs, replace 5.0 with 5.1, 5.2 or 5.3; retain passed evidence unless affected facts changed.

## Result

PASS (Board1/PCB1 connectivity, 9 November); PROVISIONAL (PCB1_2 ground screening, 16 November 2026). Original work remains above; release review belongs to task 6.

PCB1_2: combined pours checkpoint `8gh9ita6c59yebg6` and pads `tw4li9g1l8g5hynr` (`mutation:28ad1c9a`) model 485 GND vias, 155 pads and 28 plated-pad bridges as one physical network. All four remaining island candidates resolve; two ~1e-28 mm² residues are numerical artifacts. At 0.5 mm opening, restoring modeled thermal/pad paths reduces flagged lobes ≥5 mm² from 51 to 36. Bottom x92–117/y91–99 mm also flags at 0.3 mm; inspect return-path significance before changes. [Map](evidence/05_opt_ground_with_pads.png), [data/limitations](evidence/05_opt_ground_with_pads.json). Pads/pours are separate captures; three contours repaired. Last successful native DRC clean. Subsequent read crashed/disconnected (`mutation:49da9dac`); stopped editor calls. Offline pad/hole/bridge checks passed. No routing/pour edits; no electrical/EMC pass claimed.

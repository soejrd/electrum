# 5 — Build the PCB

Start after: task 4 passed and this PCB task/phase requested · [Plan/rules](../../schematic-plan.md)
Circuit sources: [BOM](../../bom.md), [hardware](../../../../hardware.md), saved schematic/netlist from task 4
Placement and routing reference: [designator placement guide](../../pcb-placement.md)

## Restart scope — 5 November 2026

Owner reports that fixed hardware remains on the board, other components are parked outside it, and all nets are unrouted. Inspect this state before editing; it has not been verified by this plan. Reuse the existing linked PCB and completed schematic.

- Preserve board outline and every already-positioned panel/interface part: switches, encoders, pot, five jacks, LEDs, USB connector, display and power-switch interface. Record exact coordinates, rotation and side before editing; lock these objects where supported. Only the Daisy Seed/module sockets may move as an assembly, preserving socket geometry. Resolve ambiguous fixed objects in phase 5.0.
- Two copper layers, 1 oz copper; all components on top. Bottom copper remains available for routing and ground. Fixed through-hole pads/holes consume space on both copper layers.
- Under the OLED is available placement volume, subject to actual underside height, four standoffs, left-side four-pin connector, fasteners and service access. Include the Seed and its micro-USB plug/cable in the height check.
- Pigtail termination uses five pins, not the plastic housing depicted by `CONN-TH-5P-P2.50_HX-2.54mm-5p-wz-ms`. See [I/O mechanical exception](../../io.md#pigtail-layout-exception) for the allowed drawing overlap. Keep its existing position if already fixed on the board.
- Keep selected circuits, pin assignments and parts. A routing problem is not authorization to swap MCU pins, shrink footprints, move fixed hardware or change layer count.

Execute the requested phase and stop at its gate. A request for all of task 5 authorizes sequential phases; passing a gate then requires evidence, not repeated permission. Failed feasibility returns to movable placement. If the fixed constraints still prevent a solution, report the specific obstructed corridor and required space; ask before changing constraints.

## 5.0 — Capture geometry and establish rules

Read [EasyEDA operating rules](../../../easyeda.md#agent-operating-rules) before tool use. Identify the actual host, editor instance, project and PCB; verify available tool capabilities. Serialize commands and observe unknown-outcome handling. Save a named checkpoint before edits.

1. Export the current PCB placement/net data and top/bottom views. Record outline dimensions, holes, slots and fixed-object transforms in `evidence/05-…` files. Compare current nets/footprints with task 4 and subsequent BOM substitutions; inspect differences before any schematic-to-PCB update.
2. Verify actual footprint pad mappings and panel alignment, including Seed sockets, OLED connector, pot, encoders, USB and jacks. Distinguish CAD/document checks from physical jack continuity, which remains required before ordering.
3. Establish mechanical envelopes: bodies, through-hole pads, OLED underside/standoffs, Seed underside/plug/cable, C73 can, soldering/rework access and enclosure clearance. Extract what CAD proves; ask for missing physical measurements after at most two targeted attempts. Unverified height cannot count as usable space.
4. Obtain fabrication stack-up, board thickness, minimum track/space, hole/via limits and copper-to-edge/slot rules for the intended process. Configure DRC and net classes using the placement guide's width targets. Record actual USB pair width/gap from the selected stack-up and any documented limitation. Do not claim impedance from a generic width.
5. Record current allocation, route length and voltage-drop/temperature assumptions for each power trunk/branch. Reserve room for the guide's starting widths; finalize sizing against actual routes. Narrow signal escapes require explicit process-compatible width/clearance rules; power bottlenecks require separate current/drop checks.

**Gate:** identifiable saved baseline, fixed-object list, reconciled connectivity, usable mechanical area and routing rules. Missing measurements/rules block dependent placement or routing; finish independent checks and ask one concise question listing what was tried and what is needed.

## 5.1 — Floorplan and reserve routing space

Place functional clusters provisionally, including their support parts and routing space—not IC bodies alone. Use the placement guide for exact capacitor/resistor ownership.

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

## 5.2 — Prove the congested routes before freezing placement

Use real DRC-compliant trial routes on the linked board, saved at a checkpoint. Retain good routes. Route critical local bypass/pump loops, USB, power trunks/branches and the most congested MCU/control passages before committing the remaining signals.

- Use intended widths/pours; inspect USB connector escapes, eFuse pads, LED feeds, via transitions and thermal spokes for neck-downs.
- Prove the paths through the tightest fixed-control gaps and MCU fan-out using the actual pad geometry. Include representative competing routes on both layers, not a single isolated trace.
- Refill provisional ground pours and inspect reference continuity, return detours, islands and the MIDI/shield exceptions. Demonstrate that power and signal corridors can coexist.
- Calculate power-path voltage drop from actual lengths, necks and via paths, including return and known connector/harness resistance. Separate unknown cable/contact values from calculated copper values. Review current/thermal capability against phase 5.0 assumptions.

**Gate:** critical routes fit at their intended rules, local loops and ground returns are credible, and remaining unrouted nets have identified escape/corridor capacity. Record screenshots and bottleneck checks. Rework movable clusters if this fails; do not rescue placement by globally reducing trace widths. This is a feasibility gate, not final routing sign-off.

## 5.3 — Complete placement and routing

Freeze validated cluster positions. Finish remaining control, matrix, encoder, display and interface routes using the placement guide's routing priorities. Keep local loops and reserved power/USB paths intact. Refill copper and run DRC/unrouted checks after each functional batch; compare fixed-object transforms against the baseline.

Resolve every remaining airwire, unintended short, clearance failure and disconnected pour. Inspect actual high-current paths, ground continuity, isolated MIDI input and USB shield coupling manually. Any late placement change must recheck affected phase-5.2 routes and mechanical clearance.

**Gate:** all intended connections routed, fixed hardware unchanged, top-only component placement confirmed, no unexplained DRC errors, and no unresolved current-path/clearance conflicts. Save a checkpoint and board/net/rule exports for task 6.

## Done when

Phases 5.0–5.3 pass with evidence tied to the same board revision. Update the Result below (maximum 150 words) and the execution-plan status. Task 6 separately performs release review, fabrication/assembly export inspection and the remaining pre-order physical checks; task 5 does not order manufacturing.

## Agent prompt

> Execute **phase 5.0 only** of `docs/hardware/tasks/pcb/05-build-pcb.md` using EasyEDA Pro MCP. Read its references and operating rules, inspect the existing linked board, preserve the fixed parts, establish the baseline and rules, update its Result with actual checks and evidence, then stop. Ask after two targeted attempts if essential information is missing. Do not claim later phases passed.

For later runs, replace 5.0 with 5.1, 5.2 or 5.3; retain passed evidence unless affected facts changed.

## Result

Status: 5.0–5.1 PASS (CAD floorplan and owner-confirmed fit); 5.2–5.3 NOT STARTED — 5 November 2026.
Checkpoint: `9d7xpz1e9fr0zbhh`; PCB `4f1e3261a2e5879a`; pre-placement `ocsclqdycil17scc`.
Changed: placed 196 support parts through guarded native MCP batches after automatic packing stalled. Preserved original 81 fixed transforms and the owner's new top-edge D50 position; R42 is adjacent. Kept U5's owner pose; compared two U3 regions. Reconciled local footprint metadata, including C73 through-hole geometry.
Checked: [final record](evidence/05_1_final_checks.json), [annotated floorplan](evidence/05_1_annotated_floorplan.png), 277 Top components; 885 pads/nets and footprint references unchanged; outline/rules preserved. Native DRC: zero clearance errors, 738 unrouted connections. Ten main-corridor envelopes, MCU escape space and ground-via sites screened; no copper applied.
Owner confirmed USB-plug and C73 fit, closing 5.1; 30 mm height and approximately 5 mm standoffs are owner inputs, not agent measurements. 5.2 must prove terminal escapes, bottom-GND continuity, power neck/drop and stack-dependent USB geometry. Assembly-BOM, enclosure and jack-continuity checks remain release work.

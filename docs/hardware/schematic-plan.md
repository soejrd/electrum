# Hardware execution plan

Finish the existing **single-sheet EasyEDA Pro schematic**, then build and check its linked PCB. Each task includes inspecting existing work, making the changes and checking them; there are no separate preparation phases to repeat.

## Tasks

| ID | Task | Start after | Status |
| --- | --- | --- | --- |
| 1 | [Finish power and USB](tasks/schematic/01-power-usb.md) | Completed A1/A2 inspection | PASS (original schematic block); 19 Nov direct-input edit and final-file consistency owner-confirmed; standby firmware/bench validation remain |
| 2 | [Finish audio and MIDI](tasks/schematic/02-audio-midi.md) | 1 | PROVISIONAL — original block PASS; 20 Nov PJ-3200 replacement documented, owner CAD edit/checks pending |
| 3 | [Finish MCU support, controls, display and LEDs — batches 3.0, 3A–3F](tasks/schematic/03-controls-display.md) | 1; can precede 2 | PASS (3.0, 3A–3F complete) |
| 4 | [Check complete schematic and export](tasks/schematic/04-check-schematic.md) | 1–3 | PASS (dated agent review); final-file consistency owner-confirmed 19 Nov, including SW29 removal |
| 5 | [Build the PCB](tasks/pcb/05-build-pcb.md) | 4 passed | 19 Nov: SW29 removal/direct input, power-trace and via review, ground pours/returns and final-file consistency owner-confirmed. See task 6 for the remaining jack gate; earlier CAD evidence is historical |
| 6 | [Check PCB and prepare manufacturing files](tasks/pcb/06-check-release.md) | 5 passed | PROVISIONAL — 19 Nov owner confirmations retained for unchanged work. 20 Nov: all five jacks selected as PJ-3200 C2689690; owner CAD replacement and affected fit/orientation/connectivity, sourcing and regenerated exports pending |

**Already inspected:** [A1 inventory](tasks/completed/A1.md) and [A2 symbol checks](tasks/completed/A2.md), with [saved netlist evidence](tasks/completed/evidence/MD-01_A1_netlist_protel2.txt). Preserve these results; refresh changed facts instead of restarting the inspections. A2's electrical review is complete with deferred items; its original PROVISIONAL status is retained. Neither report claims circuit implementation is complete.

## Execution rules

Before editor calls, read [EasyEDA agent operating rules](../easyeda.md#agent-operating-rules), including checkpoint/timeout handling.

- Execute only the requested task, then stop. Check prerequisite results; ask about an unmet electrical prerequisite rather than silently expanding scope.
- Follow the **two-attempt clarification rule in [AGENTS.md](../../AGENTS.md)** for anything unresolved. Do not guess or loop on the same uncertainty.
- Tasks 1–4 stay on the existing schematic sheet. Keep PCB/panel documents closed; physical footprint/mechanical questions go to task 5. CN1–CN5 are selected as XKB PJ-3200 / C2689690 (20 November); owner schematic/PCB replacement is pending. Contact nets are specified in audio.md/io.md; footprint/fit/routing checks belong to task 5 and release checks to task 6.
- Tasks 5–6 cover PCB/panel/footprint work. Preserve the fixed panel, existing linked board and valid work.
- Reuse correct parts, wires and designators. Read only the task's references and relevant completed findings. Circuit sources live in [hardware.md](../../hardware.md); quantities/ratings in [bom.md](bom.md).
- One agent edits the project at a time. Save an identifiable checkpoint before edits; use exported connectivity and actual checks as evidence.
- Keep the status column synchronized with each task's Result section; the task file remains the detailed record.

## Results: one short section per task

Update the task's existing **Result** section in place, maximum **150 words**: status/date, checkpoint, changes, checks/evidence and unresolved issues. Use NOT STARTED / PASS / BLOCKED / PROVISIONAL. Replace stale notes; keep history in Git, not repeated prose. Never mark unavailable checks or bench tests as passed.

Keep large exports in that task folder's `evidence/`, prefixed with task ID. Link evidence; do not paste raw netlists or tool dumps. A1/A2 are preserved in `tasks/completed/`; no new global findings file or per-run reports.

Task 3 can be run in full using its internal gates, or one batch at a time: **“Execute batch 3A of task 3.”** Start with **3.0** to prepare the exact edit list; retain completed gates when resuming.

## Agent prompt

> Finish **task 1 — power and USB** from docs/hardware/schematic-plan.md. Read its task file and relevant A1/A2 findings, inspect/reuse existing work, fix the block, perform its checks under docs/easyeda.md operating rules, save and update its Result section. Ask me if an uncertainty remains after two targeted attempts. Stop after this task.

Replace the task number/name as needed. Start with task 1. PCB work is included in the plan and begins at task 5; ordering/manufacturing and physical bring-up remain separate actions.

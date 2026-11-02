# EasyEDA Pro workflow

Use the [hardware execution plan](hardware/schematic-plan.md): finish power/USB, audio/MIDI and controls/support; check the complete schematic; then build and check the PCB.

Tasks 1–4 edit the existing single schematic sheet. Tasks 5–6 inspect/build the existing linked PCB against the fixed panel and actual footprints. Execute only the requested task; preserve valid existing work.

Each task owns its short Result section and evidence links. Completed A1/A2 findings are in [tasks/completed/](hardware/tasks/completed/); do not repeat the inventory unless relevant facts changed. Follow the two-attempt clarification rule in [AGENTS.md](../AGENTS.md).

Circuit specifications: [hardware index](../hardware.md). Parts: [schematic BOM](hardware/bom.md). Manufacturing orders and physical bring-up follow separately.

## Agent operating rules

Read these before using EasyEDA Copilot/MCP or its CLI:

- One in-flight editor command at a time, across all agents. Await completion before the next command. Keep the target instance/document fixed; recheck identity before writes.
- **Checkpoints, `execute_js` and every other MCP/CLI operation work normally on this host.** Verified 2 November 2026 on Windows: explicit `save_checkpoint_for_current_page`, checkpoint history and read-only plus editing JavaScript all complete with no crash. The 31 October–1 November 2026 white-editor/disconnect reports came from a **macOS** system and do not describe this one. Do not carry the old checkpoint avoidance forward as a standing restriction, and do not plan work around a crash that this platform does not exhibit.
- Prefer dedicated inspection tools and saved netlists for ordinary lookups. Use `execute_js` for focused operations, including the native primitive edits (for example `sch_PrimitiveWire.setState_Net`) that the dedicated tools cannot express; return only the fields needed. Do not repeatedly scan/serialize the whole sheet or library objects for individual questions. Await all edits and leave no background work running.
- Deleting a **net label** means redrawing its parent wire. `SCH_PrimitiveAttribute` exposes no `delete` method in this build (labels are created and destroyed with the primitive that owns them), so plan the whole delete-and-recreate as one script rather than deleting a wire and recreating it in a later call — an interrupted pair leaves the net broken and the pins unnamed. To recreate, pass `sch_PrimitiveWire.create` a **list of connected segments** (`[[x1,y1,x2,y2], …]`), not the flat array that `getState_Line()` returns; that flat array is the concatenation of the wire's segments and is not a usable polyline.
- A timeout/disconnect is an **unknown outcome**, not proof that nothing happened or that JavaScript stopped. Record its operation ID. Never automatically replay, start another script, restore a checkpoint or sync/reopen the document while the prior operation might still run.
- If the window stays responsive, use the existing operation's status/wait mechanism to establish completion, then inspect the affected state before deciding what remains. Stop after two unsuccessful diagnostic attempts and ask the user.
- On a partial failure (for example `modify failed!` partway through a script), never replay the whole batch. Inspect every intended target first, then resume in smaller self-diagnosing steps that catch and report per-item errors.
- If the editor becomes unresponsive, stop issuing commands and report it. Do not force-quit, relaunch, clear caches/databases or queue recovery scripts automatically; reconnect and inspect the saved sheet before resuming.
- Use save/close/reopen synchronization only for identified stale state, not as a routine read/checkpoint operation. CLI and SDK can share the same extension: switching interfaces is not proof of avoiding an extension bug.
- Record the checkpoint name or operation ID with each batch's evidence so a later reader can identify the saved revision.


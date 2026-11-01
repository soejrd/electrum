# EasyEDA Pro workflow

Use the [hardware execution plan](hardware/schematic-plan.md): finish power/USB, audio/MIDI and controls/support; check the complete schematic; then build and check the PCB.

Tasks 1–4 edit the existing single schematic sheet. Tasks 5–6 inspect/build the existing linked PCB against the fixed panel and actual footprints. Execute only the requested task; preserve valid existing work.

Each task owns its short Result section and evidence links. Completed A1/A2 findings are in [tasks/completed/](hardware/tasks/completed/); do not repeat the inventory unless relevant facts changed. Follow the two-attempt clarification rule in [AGENTS.md](../AGENTS.md).

Circuit specifications: [hardware index](../hardware.md). Parts: [schematic BOM](hardware/bom.md). Manufacturing orders and physical bring-up follow separately.

## Agent operating rules

Read these before using EasyEDA Copilot/MCP or its CLI:

- One in-flight editor command at a time, across all agents. Await completion before the next command. Keep the target instance/document fixed; recheck identity before writes.
- Prefer dedicated inspection tools and saved netlists for ordinary lookups. Use `execute_js` only when needed for a focused operation; do not repeatedly scan/serialize the whole sheet or library objects for individual questions. Return only needed plain fields; await all edits and leave no background work running.
- Checkpoint creation is the observed local failure boundary. Until a corrected extension build is verified, avoid explicit `save_checkpoint_for_current_page`, checkpoint-history listing and exploratory `execute_js` calls. Even read-only `execute_js` creates a checkpoint before its body. Prefer dedicated reads/netlists and normal `save_doc`; they are not substitutes for rollback protection. If safe editing requires the failing checkpoint path, pause and resolve the integration rather than disabling protection or deleting history.
- A timeout/disconnect is an **unknown outcome**, not proof that nothing happened or that JavaScript stopped. Record its operation ID. Never automatically replay, start another script, restore a checkpoint or sync/reopen the document while the prior operation might still run.
- If the window stays responsive, use the existing operation's status/wait mechanism to establish completion, then inspect the affected state before deciding what remains. Stop after two unsuccessful diagnostic attempts and ask the user.
- If the editor turns white/freezes, stop all editor commands immediately and tell the user. Do not force-quit, relaunch, clear caches/databases or queue recovery scripts automatically. Once the user recovers the editor, reconnect and inspect the saved sheet before resuming; never replay the last mutation blindly.
- Use save/close/reopen synchronization only for identified stale state, not as a routine read/checkpoint operation. CLI and SDK can share the same extension: switching interfaces is not proof of avoiding an extension bug.

## Known freeze report — 31 October 2026

User-supplied session timeline, white editor followed by disconnect:

| Command | Observed result |
| --- | --- |
| Checkpoint “Task 3 pre-edit baseline” | Disconnect after ~5 s |
| Read-only `execute_js` for D1–D9/D52 properties | Disconnect; automatic checkpoint runs before body; operation `mutation:fdc1336c`, checkpoint unconfirmed |
| Checkpoint “before matrix diode replacement” | Disconnect after ~5 s |
| Checkpoint “after D1-D27” | Disconnect after ~6 s, after the edit batch was saved |

`get_current_project_info`, `open_document`, large `get_schematic`, `save_doc` and a 48-second `extract_circuit` replacing 27 diodes completed. This strongly implicates the **checkpoint path**, rather than mutation or document size alone. It does not isolate serialization, storage or memory exhaustion. “Provide either file_path or inline circuit fields” was input validation rejection, not a crash. A failed post-edit checkpoint does not undo a successful save; inspect state instead of replaying the edits.

Local `chrome_crashpad_handler` report: 17:43:33, SIGTRAP, responsible process EasyEDA-Pro, failing frames in `CrashpadHandlerMain`. This is a crash-reporting-process failure, not itself a renderer OOM diagnosis. The 12:01/12:02 EasyEDA SIGABRT report is a separate startup failure in macOS application registration.

[Copilot issue #75](https://github.com/biosshot/easyeda-copilot/issues/75) reports checkpoint save/list loading full history and causing renderer OOM, sometimes before the requested script runs. That is a matching candidate mechanism, **not locally confirmed**. The maintainer reports a storage fix; verify that the installed build includes it. Live Copilot/CLI is unavailable in this investigation session, so no local reproduction or fixed-build validation has been performed.

Source: [Copilot JavaScript/checkpoint contract and unknown-outcome recovery](https://github.com/biosshot/easyeda-copilot/blob/main/mcp/docs/execution/instructions.md). Checkpoint calls are not harmless diagnostic probes here. These operating rules avoid known triggers and unsafe retries; they do not constitute an extension bug fix.

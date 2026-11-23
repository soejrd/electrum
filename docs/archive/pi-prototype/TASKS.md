> **Archived 26 October 2026.** Previous prototype/design snapshot; selections and task instructions below are superseded. Use the [current hardware overview](../../../hardware.md) and [current task board](../../../TASKS.md).

# MD Controller task board

> **26 October 2026 hardware dependency:** the [MCU architecture review](../discrete-stm32/docs/hardware/mcu-direction.md) selects H743IIT6 + G0B1RCT6 and USB3300 in place of Pi/Pico. Use the selected hardware baseline for power/audio schematic work and complete the Daisy workload/USB experiment before PCB manufacture. Pi deployment, Pico GPIO and DA7212-board tasks below belong to the previous prototype. Existing software tasks and results remain reference work.

Updated 21 October 2026. This file is the task-status source of truth. Existing
requirements and design docs remain authoritative for instrument behavior.
Assign **one card per agent**, then have it return for review. Do not execute a
whole dependency chain in one handoff.

## Next milestone: first playable hardware

A proposed milestone: 16 assignable synthesis tracks, SOURCE editing and reliable
per-hit locks, one pattern that can be saved/reloaded, and the physical panel
running the shared display renderer against the Pi audio application. Validate
sustained audio on the available output, then the final codec. Banks, all 30
voices, additional pages and advanced sequencing follow as separate increments.

## How to use this board

- **Ready** means prerequisites are met and an agent may claim it. **Blocked**
  names the exact prerequisite. **Review** means implementation is submitted,
  not yet accepted. **Done** requires evidence plus owner acceptance where the
  deliverable is a musical/visual decision.
- Before claiming, inspect current code and this board. Set the row to **Doing**,
  record owner/thread and branch/worktree, and work only on that card. A completed
  prerequisite does not automatically assign the next task.
- Each card identifies its write area. Use a separate Git worktree for concurrent
  coding after B00. Do not run two agents changing the same application model,
  panel adapter or generator at once, even in separate worktrees without explicit
  integration ownership. The physical Pi also has only one test owner at a time.
- Return a diff/commit, exact validation results, launch/reproduction commands,
  remaining limitations and affected follow-up cards. Move to **Review** and STOP.
  After review/integration, move to **Done** and unblock dependents.
- If a new blocker appears, record it. Do not silently substitute behavior or
  expand the card. Only the assigned agent updates its row; keep board-only edits
  small when merging. Do not delete/reformat other agents' rows.
- Do not declare old reports equivalent to testing a changed build. Record source
  revision and dirty state, runtime, device and settings with measurements.

## Ready

| ID | Card | Depends on | Write area / exclusive resource | Owner / branch |
| --- | --- | --- | --- | --- |
| B00 | Integrate and checkpoint current work | — | Current shared checkout; coordination only | Unassigned |
| D01 | Decide save/reload behavior | — | New `docs/decisions/pattern-storage.md`; owner interview | Unassigned |
| D02 | Reconcile final physical control map | — | New `docs/panel-map.md`; owner/PCB information | Unassigned |

B00 comes first for further code work: several simulator, renderer and startup
fixes are still uncommitted together. D01 and D02 can proceed as read-only
investigation/interview in parallel; consolidate their documents with B00's owner.

## Blocked / next up

| ID | Card | Unblocks when | Write area / exclusive resource | Owner / branch |
| --- | --- | --- | --- | --- |
| V01 | 16-voice Pi thermal soak | B00 | Results/tests only; exclusive Pi | Unassigned |
| V02 | 20-voice Pi thermal soak | V01 | Results/tests only; exclusive Pi | Unassigned |
| P01 | Versioned panel transport contract | B00, D02 | New `panel/protocol/` | Unassigned |
| P02 | Pico diagnostic firmware scaffold | P01 | New `panel/firmware/`; no musical app changes | Unassigned |
| P03 | Button/encoder hardware bring-up | P02 + assembled panel | `panel/firmware/`; exclusive panel | Unassigned |
| P04 | OLED/LED hardware bring-up | P02 + assembled panel + D02 pin map | `panel/firmware/`; shared renderer adapter | Unassigned |
| P05 | Connect real panel to application | P03, P04, P01 | Pi transport adapter + `simulator/panel.scd` boundary | Unassigned |
| A01 | Expand existing pattern to 16 tracks | B00 | `firmware/sc/`, simulator track selection | Unassigned |
| A02 | Pattern codec and validation | A01, D01 | New storage module/tests | Unassigned |
| A03 | Safe save/reload commands | A02 | Application/storage + narrow panel commands | Unassigned |
| A04 | Assign wrapped machines per track | A01 | Application model/audio node ownership + metadata | Unassigned |
| A05 | Define ringing-tail and lock-only semantics | B00 | New decision note; owner interview and focused evidence | Unassigned |
| H01 | Final audio-device bring-up and latency | B00 + final codec connected | Deployment/audio configuration; exclusive Pi | Unassigned |
| V03 | Integrated playable-hardware acceptance | V01, P05, A03, A04, H01 | Tests/report; exclusive Pi and panel | Unassigned |

No tasks are currently claimed as **Doing**. Move rows here when claimed rather
than assuming an agent mentioned in chat is still running.

## Review

| Item | Evidence / review needed |
| --- | --- |
| SOURCE renderer and current interaction refinements | S3 reported complete; review the actual display/gestures against the supplied artwork. See `simulator/display/README.md`. Preserve the uncommitted implementation. |
| Startup/master-output fixes | Automated startup, lock-audio and live transport checks pass; owner should restart the simulator and confirm first-step playback and unprocessed output. |

These reviews are part of B00; they are not instructions to redo S1–S3.

## Completed foundations

| Foundation | Evidence / boundary |
| --- | --- |
| Standalone SC audio runtime and C UGen adapter | Eleven wrapped machines; 44.1 kHz. No Norns/Zynthian dependency. |
| Two-track sequencer + per-hit latch | EFM-BD/TRX-SD, trig/base/lock commands and snapshots; advanced timing/pattern features remain absent. |
| S1 panel shell and S2 application connection | Existing `simulator/`; use it, do not rebuild it. |
| Shared SOURCE renderer implementation | C/native/WASM/Cortex-M33 build reported; actual Pico display execution still untested. Visual review above. |
| Initial Pi 4 bring-up | [Report](../../../docs/archive/pi-prototype/results/pi-bringup/README.md): 99 offline comparisons, 12 lock-audio cases, 7 startup checks, short 16/20-voice live runs. Not a thermal soak. |

## Card briefs

### B00 — Integrate and checkpoint current work

Inspect the current Git diff, identify concurrent edits, preserve all intended
work, and review S3/startup changes against existing tests. Ask the owner only
for unresolved visual/musical choices, not routine implementation approval.
Run relevant existing checks; do not perform an unsolicited wholesale rewrite.
Produce a coherent reviewed checkpoint and commit it when assigned this card;
push only to the existing authorized project remote. Exclude credentials,
build caches and downloaded dependencies; preserve source tables and test evidence.

Done: reproducible launch/build instructions, owner feedback recorded for the
review rows, passing relevant checks, no unexplained changes, and a commit future
worktrees can branch from. Do not start another card.

### D01 — Decide save/reload behavior

Interview the owner about explicit save, reload/discard, unsaved changes on
pattern switching, startup recovery and file naming. Use current requirements:
patterns own machine assignments, base settings and steps; no shared kits.
Keep questions focused; propose concrete jam scenarios. Record confirmed answers
and a minimal versioned JSON shape without implementing persistence or banks.

Done: owner-approved behavior examples and a bounded single-pattern v1 contract;
remaining project/bank questions explicitly deferred. This is a decision task,
not permission to invent the owner's workflow.

### D02 — Reconcile final physical control map

Compare the SVG, current simulator IDs, hardware notes and available final PCB
exports. Obtain missing pin/net information from the owner; artwork cannot prove
wiring. Map buttons, nine encoders and their push switches, 28 LEDs, display and
UART pins; identify unlabeled controls. Keep analog MASTER distinct from digital
encoders. Record startup orientations, active levels and any unknowns.

Done: stable logical IDs, known physical mapping, explicit unknowns and confirmed
transport pins. P01 can use logical IDs while P03/P04 require their actual pin maps.
Do not redesign the ordered PCB or silently adopt an old proposed GPIO table.

### V01 / V02 — Sustained Pi workload (one card per voice count)

Run the existing Linux stress launcher for at least 30 wall-clock minutes with
16 instances (V01), then separately 20 (V02). Use the documented initial output
or the final codec if available; record which. Capture SC block size, JACK
period/count, workload source revision, CPU samples, xruns and periodic thermal/
voltage/throttle readings. No compilation or competing audio tests during the run.

Done: saved logs, a readable pass/fail report, clean shutdown, and measured
limitations. Report failures before starting optimization. No automatic DSP
rewrite. Existing 30-second smoke tests are not substitutes for this card.

### P01 — Versioned panel protocol

Define and implement a small tested encoder/decoder for physical input events,
semantic display state and LED feedback. Reuse S3's semantic display projection;
its in-memory ABI is not already a serial protocol. Specify framing, versioning,
length limits, error detection, ordering, reconnect and release of held controls.
Select a baud/update budget with the existing display ownership constraint:
Pico renders locally; Pi owns musical state and scheduling.

Done: documented packet examples and host-side round-trip/malformed/truncated
stream tests; a transport-independent codec usable by the MCU and Pi adapter.
No driver, whole-panel implementation or new musical features. Confirm any
hardware-dependent assumptions against D02.

### P02 — Pico diagnostic firmware scaffold

Create a Pico 2 SDK build that links the protocol codec and shared SOURCE renderer,
with hardware I/O behind narrow adapters. Boot into diagnostic mode; provide an
input/output self-test path over the chosen development connection. Keep the
application state and audio on the Pi.

Done: reproducible firmware build and tests of portable components. When no board
is present, state plainly that compilation is verified but flashing/boot are not.
No fictitious GPIO success. Do not implement all scanning/display drivers here.

### P03 — Real button/encoder inputs

Using the confirmed map, implement scanning, debounce and encoder detents/push.
Verify combinations used for held-step lock editing, repeated turns, fast input,
and disconnect/release recovery. Send logical events through P01.

Done: a diagnostic log demonstrates each actual control and the key simultaneous
holds on hardware, without stuck keys. No sequencer/UI behavior changes.

### P04 — Real OLED and LED outputs

Wire the shared renderer to the actual SSD1309 and drive the actual LED chain.
Verify a border, orientation/column offsets, fonts and SOURCE fixture against the
simulator. Check LED order and conservative brightness. Bound display refresh
work so it cannot block input scanning; coordinate with P03 before shared edits.

Done: physical display matches framebuffer fixtures; LED mapping verified and
input responsiveness measured with display updates. No new parameter pages.

### P05 — Replace simulated panel transport

Implement the Pi-side hardware adapter using P01. Feed the same input handling
and application commands used by the simulator, and return semantic display/LED
state. Do not duplicate lock resolution or musical timing in the Pico.

Done: real panel can start/stop, select a track, edit trigs/base values/locks and
receive SOURCE feedback; unplug/reconnect releases holds and restores state.
The browser remains usable for debugging. No additional musical features.

### A01 — Sixteen-track pattern slice

Extend the existing two-track application to 16 independently owned track voices
using already-wrapped machines. Keep the existing 16-step/common-rate limitation
for this card. Expose/select all tracks through the current command/snapshot and
panel paths. Keep explicit gain/headroom; do not reintroduce hidden master drive.

Done: track isolation, locks on first hits, selection of all 16 tracks, and clean
start/stop verified. Include a repeatable 16-track listening fixture. No new voice
ports, pattern banks, machine locks or variable-length sequencing.

### A02 — Pattern codec and validation

Implement D01's versioned single-pattern data representation, independent of
live Synth nodes/clocks. Round-trip track machine IDs, bases, trigs, locks, tempo
and relevant pattern settings. Validate ranges, unknown versions and machine IDs.
Keep transient holds, server node IDs and connections out of saved data.

Done: round-trip fixtures for a 16-track pattern, malformed-input rejection and
stable identifiers. No filesystem writes or save/reload UI yet.

### A03 — Safe single-pattern save/reload

Add explicit commands using A02 and the accepted behavior from D01. Preserve the
last good file on interrupted/failed saves; surface errors without crashing audio.
Define which thread/process performs file I/O; never put it in DSP callbacks.
Expose a minimal usable command or agreed panel gesture, not a whole file browser.

Done: save, change, reload restores the exact pattern; failed writes and corrupt
files leave live state and the previous good file intact. Verify restart recovery
according to D01. No banks, projects or automatic persistence beyond that decision.

### A04 — Track machine assignment

Select any currently wrapped machine for an individual track. Use stable IDs and
metadata, initialize the correct base controls, and replace the voice with
explicit ownership. Confirm what happens to incompatible locks when assigning a
new machine rather than guessing. Preserve the single-active-voice constraint.

Done: independent assignment including duplicated machines, no leaked nodes and
no stale parameter labels/locks. Machine-selection *per-step locks* are a later
feature; this card is base assignment only.

### A05 — Ringing tails and lock-only steps

Use a minimal audible example to decide when a locked control restores, how
ordinary knob changes affect a ringing locked sound, what lock-only steps do,
and what bypass means mid-ring. Review referenced manual sections where useful,
but distinguish source behavior from the owner's preference.

Done: owner-approved behavior table and acceptance examples. Do not change DSP
or implement all cases in this decision card; split implementation afterward.

### H01 — Final codec and measured latency

Bring up the actual DA7212/audio output path with its current hardware and OS.
Verify device format/rate, channels, startup/shutdown and a short clean workload.
Measure loopback latency only with a real physical loopback; reported buffer
latency alone does not qualify. Do not conflate driver issues with DSP capacity.

Done: reproducible audio configuration, measurements and explicit missing
hardware limits. This may require multiple follow-up cards if hardware faults
are found; do not hide them behind resampling or driver defaults.

### V03 — First playable-hardware acceptance

Run an agreed jam checklist: boot, 16 tracks, assign machines, edit locks on step 1,
change base values, save/reload, reconnect the panel and stop cleanly. Repeat under
sustained audio/display/control load with the final output path. Review with the
owner for musical feel; logs alone do not establish usability.

Done: evidence linked for the milestone, owner acceptance, and separate bug cards
for anything unresolved. No expansion into new features during acceptance.

## Later backlog — split into cards before assigning

- Independent 1–64 step lengths and rate multipliers, including a PAGE setup UI.
- Master cycle and queued pattern/bank switching; tails/phase rules need decisions.
- Trigger note versus machine tuning; probability/conditions and retriggers.
- Machinedrum swing, slide and accent, after focused manual review.
- Trigless locks and per-step machine selection after A05.
- Per-track filters/drive/amp, mixer and send buses in the instrument application.
  The stress graph is a workload reference, not the final routing implementation.
- Shared FX/master-effect sequencing with explicit parameter ownership.
- Remaining voices: one small family/batch per task, not a port-all-at-once task.
- Fill algorithm, performance controls, live recording and MIDI sync.
- Reliable boot service/shutdown and recovery, then deployment packaging.
- Samples and USB audio/MIDI after the synthesized instrument works reliably.

## Copyable agent prompt

```text
Read TASKS.md and claim card <ID> only, if its prerequisites are Done.
Inspect its referenced requirements and the current code before changing it.
Record your owner/thread and branch/worktree in the row. Respect the card's
write area and coordinate any shared-file changes; preserve other agents' work.
Complete its bounded deliverable and acceptance checks. Do not infer undecided
musical behavior or implement a dependent card automatically.
Return what changed, exact checks/results, reproduction instructions and any
blockers. Move the card to Review, link your evidence, then STOP for my review.
```

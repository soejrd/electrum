# Software reuse map

> **12 November 2026:** Current FM-1 selective-reuse audit below; the older Pi runtime audit is retained in its historical section. Production engine targets Seed Rev5 with G0B1 panel MCU; use [software.md](../software.md) and [TASKS.md](../TASKS.md) for the implementation plan.

Source audit, 20 October 2026. Read alongside the [software direction](../software.md), [instrument requirements](instrument.md) and [signal path](signal-path.md).

## FM-1 firmware reuse audit — 12 November 2026

**Owner scope confirmed:** reuse MONO2K synth engines alongside existing MD drums; investigate Hortator-like resonators with DaisySP first; implement our own performance effects. Do not port duplicate drum engines or either whole sequencer. Personal private use, with no distribution intended.

The owner proposed selective reuse of Hortator and MONO2K. Recommendation: retain our shared engine/panel architecture and extract one desired sound engine or effect at a time. A full firmware fork would import a different instrument model and unnecessary FM-1 platform code. No upstream build, Daisy port or capacity measurement was performed for this audit.

Inspected source revisions: [Hortator `44c9ad4`](https://github.com/DeadActive/hortator/tree/44c9ad4aa57bebf63f412bd552e57143c30b4065) and [MONO2K `95d5763`](https://github.com/InigoHernandez/mono2k/tree/95d5763495d961f3ed225f5e4201328934ca4247). Both have host/browser paths, which support the proposed desktop-first boundary; neither supplies a ready Daisy target.

| Candidate | Useful extraction | Adaptation boundary |
| --- | --- | --- |
| Hortator | Selected drum models, resonator, distortion, compressor/delay/reverb, or Grids rhythm generation | [`core.h`](https://github.com/DeadActive/hortator/blob/44c9ad4aa57bebf63f412bd552e57143c30b4065/firmware/src/core.h) defines model callbacks around `track_t`/`dvoice_t`; [`drum_core.c`](https://github.com/DeadActive/hortator/blob/44c9ad4aa57bebf63f412bd552e57143c30b4065/firmware/src/drum_core.c) and [`fx.c`](https://github.com/DeadActive/hortator/blob/44c9ad4aa57bebf63f412bd552e57143c30b4065/firmware/src/fx.c) are static unity-build modules, not an exported plug-in ABI. Isolate model state/helpers/tables and convert integer audio at our boundary. |
| MONO2K | Selected FM/SID/wavetable/voice engines, LFOs and lo-fi effects; sequencing code as a behavioral/reference candidate | [`m2k.h`](https://github.com/InigoHernandez/mono2k/blob/95d5763495d961f3ed225f5e4201328934ca4247/firmware/src/m2k.h) exposes platform-independent instrument operations, 44.1 kHz and interleaved int16 stereo in multiples of 16 frames. [`m2k_core.c`](https://github.com/InigoHernandez/mono2k/blob/95d5763495d961f3ed225f5e4201328934ca4247/firmware/src/m2k_core.c) includes static DSP/FX/sequence/UI modules into one global instance. Extract per-machine state and its helpers rather than embedding the whole global instrument for each MD track. |

The matching 44.1 kHz rate avoids an initial resampling port of these engines. It does not solve Seed clock qualification. Compile extracted MONO2K implementation as C11 behind our C/C++ wrapper; do not assume the existing C99 voice build setting covers it. Preserve fixed-point arithmetic initially so extraction can be compared with upstream output; converting to floating point is optional later work, not a prerequisite. Retain any internal control cadence across arbitrary host callback sizes and document trigger timing; our event API cannot silently promise finer voice timing than the extracted engine supports.

Track expansion is structural: Hortator has eight tracks and a bounded voice budget; current MONO2K permits six/eight tracks with byte-sized masks. Sixteen tracks needs mask, indexing, pattern/storage and CPU/memory review, not a single macro change. Their sequencers include their own lock, tail, recording and transition semantics; using their code does not settle our outstanding behavior decisions. Reuse their host/WASM renders as comparison fixtures; replace FM-1 bootloader, flash addresses, GPIO/audio drivers and display/control mapping with our adapters.

### License boundary

[Hortator licensing](https://github.com/DeadActive/hortator/blob/44c9ad4aa57bebf63f412bd552e57143c30b4065/LICENSING.md) and [MONO2K's license](https://github.com/InigoHernandez/mono2k/blob/95d5763495d961f3ed225f5e4201328934ca4247/LICENSE) identify GPLv3 application code. The owner intends private personal use, which does not require publication of private modifications. Retain file notices and provenance. If distribution is later requested, plan distribution of a combined derivative under the applicable GPL terms, including corresponding source and notices; copying only a small module does not automatically remove its license obligations. Existing MIT code can retain its notices within such a combined work. Confirm exact files/dependencies before import.

Hortator identifies MIT-origin Plaits, Streams and DaisySP material, but exact adaptations such as [`comp.c`](https://github.com/DeadActive/hortator/blob/44c9ad4aa57bebf63f412bd552e57143c30b4065/firmware/src/comp.c) also carry GPL-3.0-only headers. An upstream MIT algorithm does not establish that every fork modification is MIT. For permissive reuse, select the original upstream implementation or audit an explicitly MIT file and all required helpers. Grids is GPL-3.0-or-later. Hortator's licensing document separately reserves rights to the Hügelton sample pack/panel image; do not import those assets under the code license.

### First bounded experiment

After M01/E01, start with a MONO2K FM synth engine alongside an MD drum voice, pin its revision and license set, expose caller-owned state plus init/control/trigger/render operations, and compare deterministic offline audio against the original host path at 44.1 kHz. Then use it from our existing panel and profile it on Seed. This proves useful selective reuse before deciding whether a broader sequencer or FX port is worthwhile. The architecture decision remains in [software.md](../software.md).

## Historical Pi runtime audit

The following 20 October investigation is retained as historical evidence; its runtime recommendation is superseded by the shared-core plan above and in software.md.

## Conclusion

Build our own instrument application, with an existing audio runtime underneath it. **SuperCollider directly is the leading prototype candidate; a custom Norns script and engine is the alternative.** This is an engineering recommendation from source inspection, not a selected architecture or demonstrated performance result.

Mosaic offers relevant sequencing implementation and some small reusable Lua modules. ZynSeq offers a real native library boundary, but its MIDI event model requires an additional layer for our sound parameters and lock semantics. Neither supplies our complete instrument model without adaptation. Reuse can still cover substantial audio infrastructure and selected sequencing utilities; a credible percentage cannot be assigned before a prototype.

## Evidence and limits

Inspected cloned source at these revisions; links below are pinned to them:

| Project | Inspected revision |
| --- | --- |
| Norns | `a2d27d592b662b55f3c9903bf6f19c270071fb43` |
| Mosaic | `5384d0babb01fd5004bdcd6a95eaa8609aa72915` |
| Zynthian UI, including ZynSeq | `f46b0189b6163472db39aa607369f397ed23b65a` |

This was a targeted source inspection, not a complete code review. No upstream builds or tests were run. Standalone compilation, Pi CPU load, audio-board compatibility and timing remain unverified. Effort below describes relative integration difficulty, not a time estimate.

## Component map

| Component | Concrete boundary and dependencies | Proposed use | Relative effort |
| --- | --- | --- | --- |
| SuperCollider audio server | Separate server controlled through OSC; nodes, groups and audio/control buses | Reuse runtime; implement our machines and routing above it | Medium: custom graph, lifecycle and scheduling adapter |
| Norns script/engine interface | Lua `engine` commands call a selected SuperCollider `CroneEngine`; runtime supplies screen and clock APIs | Alternative host for a custom application | Medium–high: panel/display adaptation and runtime packaging |
| Mosaic `history_ring.lua` | Small Lua module with `new`, `push`, `get`, `truncate`, serialize/deserialize | Reuse if we choose Lua; supplies bounded history storage, not complete undo semantics | Low |
| Mosaic `clock/redraw_guard.lua` | Constructor receives time-to-next-step and monotonic-time callbacks | Adapt display scheduling policy if useful | Low; does not itself guarantee audio timing |
| Mosaic `scheduler.lua` | Cooperative coroutine queue advanced by `update()` | Optional utility for background application work | Low; **not an audio clock** |
| Mosaic `step.lua`, `clock/m_clock.lua` | Uses program state, device maps, parameters, clock helpers and application globals | Adapt selected lock/timing logic; avoid treating these as a standalone library | High |
| Mosaic `song_transition.lua` | Injects program/clock/step but also reads globals and song state | Reference for queued boundary transitions; simplify to our pattern/bank model | Medium–high |
| Mosaic project lifecycle | Norns serializers and parameter sets, program model, transport and UI callbacks | Learn from error handling; implement our persistence contract separately | High to adopt intact |
| ZynSeq native library | C ABI, C++ implementation, JACK; optional mimalloc | Conditional candidate for MIDI sequencing | Medium for custom caller; high for arbitrary native parameter events |
| ZynSeq Python wrapper | Imports Zynthian engine/controller, signals and audio player | Leave out if embedding native library | High coupling relative to writing a small binding |
| Zynthian complete host/state manager | Chain management, control I/O, configuration, services and autoconnection | Reference for Pi deployment/hosting; no whole-platform adoption proposed | High |

Evidence: [SC architecture](https://doc.sccode.org/Reference/Server-Architecture.html), [Norns engine API](https://github.com/monome/norns/blob/a2d27d592b662b55f3c9903bf6f19c270071fb43/lua/core/engine.lua), [CroneEngine](https://github.com/monome/norns/blob/a2d27d592b662b55f3c9903bf6f19c270071fb43/sc/core/CroneEngine.sc), [history ring](https://github.com/subvertnormality/mosaic/blob/5384d0babb01fd5004bdcd6a95eaa8609aa72915/lib/history_ring.lua), [redraw guard](https://github.com/subvertnormality/mosaic/blob/5384d0babb01fd5004bdcd6a95eaa8609aa72915/lib/clock/redraw_guard.lua), [scheduler](https://github.com/subvertnormality/mosaic/blob/5384d0babb01fd5004bdcd6a95eaa8609aa72915/lib/scheduler.lua), [step execution](https://github.com/subvertnormality/mosaic/blob/5384d0babb01fd5004bdcd6a95eaa8609aa72915/lib/step.lua), [clock](https://github.com/subvertnormality/mosaic/blob/5384d0babb01fd5004bdcd6a95eaa8609aa72915/lib/clock/m_clock.lua), [transitions](https://github.com/subvertnormality/mosaic/blob/5384d0babb01fd5004bdcd6a95eaa8609aa72915/lib/song_transition.lua), [project lifecycle](https://github.com/subvertnormality/mosaic/blob/5384d0babb01fd5004bdcd6a95eaa8609aa72915/lib/project_lifecycle.lua), [ZynSeq build](https://github.com/zynthian/zynthian-ui/blob/f46b0189b6163472db39aa607369f397ed23b65a/zynlibs/zynseq/CMakeLists.txt), [native API](https://github.com/zynthian/zynthian-ui/blob/f46b0189b6163472db39aa607369f397ed23b65a/zynlibs/zynseq/zynseq.h), [Python wrapper](https://github.com/zynthian/zynthian-ui/blob/f46b0189b6163472db39aa607369f397ed23b65a/zynlibs/zynseq/zynseq.py), [headless host](https://github.com/zynthian/zynthian-ui/blob/f46b0189b6163472db39aa607369f397ed23b65a/zynthian_headless.py).

## What can we strip away?

### Norns: replace the instrument, retain or bypass the runtime

A custom Norns script can supply its own screen and input behavior. The runtime's `matronrc.lua` explicitly separates GPIO input configuration from an SDL desktop screen configuration. This is useful evidence of adaptable I/O, but does not provide our Pico protocol or eight-encoder integration. Its build checks include Lua, JACK, liblo, Cairo and libsndfile, with SDL support conditionally configured. Retaining Norns means retaining and packaging that runtime surface. [I/O configuration](https://github.com/monome/norns/blob/a2d27d592b662b55f3c9903bf6f19c270071fb43/matronrc.lua), [build dependencies](https://github.com/monome/norns/blob/a2d27d592b662b55f3c9903bf6f19c270071fb43/wscript).

The Lua engine API maintains a single current engine and command table. `CroneEngine` provides command registration and resource allocation/free hooks. **Our 16 tracks and roughly 30 selectable machine types should live within one custom engine**, rather than switching the loaded Norns engine for every machine p-lock. That is a proposed integration design based on these interfaces. [Lua engine](https://github.com/monome/norns/blob/a2d27d592b662b55f3c9903bf6f19c270071fb43/lua/core/engine.lua), [CroneEngine](https://github.com/monome/norns/blob/a2d27d592b662b55f3c9903bf6f19c270071fb43/sc/core/CroneEngine.sc).

Alternatively, communicate with SuperCollider directly and omit Norns' application runtime. SuperCollider separates its language/client from its audio server; synth definitions, buses and ordered nodes provide the audio building blocks. We would own server startup, resource allocation, commands and failure recovery. This removes Norns-specific dependencies but also gives up its script conveniences. [Client/server guide](https://doc.sccode.org/Guides/ClientVsServer.html), [server interface](https://doc.sccode.org/Classes/Server.html).

### Mosaic: removing pages is easier than removing their data model

The entry point imports pages, program state, UI, Grid, MIDI, memory and recorder modules, then connects a Grid. Playback modules reach into shared application state. We can replace the UI, but deleting Grid/song/scale files without tracing these references would break the application. The smaller modules listed above are better extraction candidates. [Entry point](https://github.com/subvertnormality/mosaic/blob/5384d0babb01fd5004bdcd6a95eaa8609aa72915/mosaic.lua), [step execution](https://github.com/subvertnormality/mosaic/blob/5384d0babb01fd5004bdcd6a95eaa8609aa72915/lib/step.lua), [clock](https://github.com/subvertnormality/mosaic/blob/5384d0babb01fd5004bdcd6a95eaa8609aa72915/lib/clock/m_clock.lua).

Song arrangement is entangled with pattern selection: `song_transition.new(...)` receives dependencies but also reads `params:get("song_mode")` and song-pattern state. Keeping song mode disabled is not the same as removing its model. Extract the queued-switch behavior and translate it to our pattern model, rather than inheriting song terminology throughout our software. [Transition implementation](https://github.com/subvertnormality/mosaic/blob/5384d0babb01fd5004bdcd6a95eaa8609aa72915/lib/song_transition.lua).

### Zynthian: the piano roll is optional at the native library boundary

ZynSeq's CMake target builds a shared library from sequencer sources and links JACK, optionally mimalloc. It does not list the Python GUI as a build dependency. Its exported API includes initialization, pattern/sequence operations, note/control events and file save/load. **A custom application can target this interface without adopting the piano-roll editor**; a standalone build remains to be demonstrated. [Build target](https://github.com/zynthian/zynthian-ui/blob/f46b0189b6163472db39aa607369f397ed23b65a/zynlibs/zynseq/CMakeLists.txt), [C ABI](https://github.com/zynthian/zynthian-ui/blob/f46b0189b6163472db39aa607369f397ed23b65a/zynlibs/zynseq/zynseq.h).

Use that native boundary deliberately. The supplied Python wrapper imports Zynthian-specific engine, controller, signal and audio-player modules. Even the headless application imports GUI configuration, initializes control I/O and starts state/services/autoconnection. “Headless” therefore does not mean a dependency-free sequencer. [Wrapper](https://github.com/zynthian/zynthian-ui/blob/f46b0189b6163472db39aa607369f397ed23b65a/zynlibs/zynseq/zynseq.py), [headless entry point](https://github.com/zynthian/zynthian-ui/blob/f46b0189b6163472db39aa607369f397ed23b65a/zynthian_headless.py).

## Musical and state mismatches we must own

**Lock lifetime:** Mosaic's Norns-parameter branch stores an original value and restores it when an unlocked step has a trigger and the parameter is not sliding. An empty step does not necessarily restore it. This is evidence for that particular path, not a statement that all Mosaic outputs behave identically. Our lock-only FX tracks require an explicit expiry policy; copying this branch would not automatically implement “this step only.” [Lock application/restoration](https://github.com/subvertnormality/mosaic/blob/5384d0babb01fd5004bdcd6a95eaa8609aa72915/lib/step.lua#L540-L579), [original-value store](https://github.com/subvertnormality/mosaic/blob/5384d0babb01fd5004bdcd6a95eaa8609aa72915/lib/devices/norns_param_state_handler.lua).

**Parameter domain:** ZynSeq exposes `addNote(...)` and `addControl(step, control, valueStart, valueEnd, duration, offset)`; controller identifiers and values use byte-sized MIDI fields. This supplies control automation, not our typed machine parameters, base-value restoration or machine replacement policy. We could translate to MIDI, extend the native event model, or own the event scheduler. The first constrains representation; the second creates a deeper fork. [Event API](https://github.com/zynthian/zynthian-ui/blob/f46b0189b6163472db39aa607369f397ed23b65a/zynlibs/zynseq/zynseq.h).

**Persistence:** Mosaic's project save stops and resets transport and writes a `.ptn` plus `.pset`; load rebuilds application/device state and refreshes UI. ZynSeq saves its sequence model, not our entire sound graph. Neither should silently define our pattern-owned machine settings, temporary edits or reload semantics. Design those contracts first, then reuse serialization utilities as appropriate. Whether explicit save must continue playback remains a product decision. [Mosaic lifecycle](https://github.com/subvertnormality/mosaic/blob/5384d0babb01fd5004bdcd6a95eaa8609aa72915/lib/project_lifecycle.lua), [ZynSeq persistence API](https://github.com/zynthian/zynthian-ui/blob/f46b0189b6163472db39aa607369f397ed23b65a/zynlibs/zynseq/zynseq.h).

**Timing:** SuperCollider accepts timestamped OSC bundles; scheduling ahead can reduce arrival jitter but introduces a latency budget. Its `OffsetOut` preserves synth-start offsets within a control block and is explicitly unsuitable for general effects/gating. This does not establish the timing of arbitrary parameter changes, live panel response or our full signal chain. Measure those in the prototype. [Timing guide](https://doc.sccode.org/Guides/ServerTiming.html), [OffsetOut](https://doc.sccode.org/Classes/OffsetOut.html).

## Source provenance and maintenance

Norns and Mosaic include GPLv3 license texts. ZynSeq's inspected headers and Python wrapper carry GPLv2-or-later notices; do not infer every file's license solely from the containing repository badge. Preserve source notices and record exact upstream revisions for any copied module. Review the actual files and dependencies selected before distribution. This audit records license evidence, not a complete licensing analysis. [Norns license](https://github.com/monome/norns/blob/a2d27d592b662b55f3c9903bf6f19c270071fb43/LICENSE.txt), [Mosaic license](https://github.com/subvertnormality/mosaic/blob/5384d0babb01fd5004bdcd6a95eaa8609aa72915/LICENSE), [ZynSeq notice](https://github.com/zynthian/zynthian-ui/blob/f46b0189b6163472db39aa607369f397ed23b65a/zynlibs/zynseq/zynseq.h).

Small extracted modules can be versioned with their source attribution and focused local adaptations. A full Mosaic or Zynthian fork would require reconciling upstream application changes with our removed features. Calling a public runtime interface generally leaves fewer upstream internals for us to maintain; that is the main reason to try the audio-server boundary first.

## Original experiment proposal (superseded)

The owner subsequently chose development of the actual Pi application with simulated controls rather than a separate desktop prototype. The updated [next step](../software.md#next-step) prioritizes an EFM-based audio capacity test on the real Pi. The steps below retain the original functional checks, not a requirement for a separate desktop build.

Build a desktop proof of the boundary, not the full instrument:

1. One custom drum machine in SuperCollider, driven by our own minimal sequencer and enlarged 128×64 display preview.
2. Sixteen steps with base decay and a locked decay; include an empty following step and define the expected expiry explicitly.
3. Add a shared delay and a lock-only FX sequence to prove that parameter ownership is separate from voice triggers.
4. Save/reload the prototype's complete pattern and confirm that base values survive temporary locks.
5. Run without Norns/Mosaic/Zynthian UI processes. If direct server integration proves unnecessarily costly, compare the same slice inside a custom Norns engine before committing to a host.
6. Run on the Pi and measure audio timing/load under editing and persistence work before expanding to 16 voices and the complete effect graph.

Keep machine definitions and the audio adapter separate from the instrument's pattern model. Implementation language, storage format and exact lock expiry remain open decisions. No prototype or architecture commitment is made by this document.

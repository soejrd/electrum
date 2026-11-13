> **Archived 26 October 2026.** Previous prototype/design snapshot; selections and task instructions below are superseded. Use the [current hardware overview](../../../hardware.md) and [current task board](../../../TASKS.md).

# Software

> **26 October 2026 target review:** [MCU architecture review](../discrete-stm32/docs/hardware/mcu-direction.md) selects an H743IIT6 firmware runtime with a G0B1RCT6 panel MCU. The SuperCollider/Pi implementation below remains the desktop/prototype reference; its sequencer/application must be ported, while the C voices and shared C display renderer are reuse candidates. No MCU capacity result exists yet.

Working direction, 20 October 2026: build our own instrument software, reusing useful components and ideas from existing projects. A source-level audit is recorded in the [reuse map](../../software-reuse.md).

Standalone SuperCollider is now implemented to the extent of a working UGen plugin for the supplied EFM voices: see [firmware/](../../../firmware) and its [build/validation notes](../../../firmware/docs/integration.md). The plugin builds and renders on this Mac; **initial Pi 4 bring-up measurements now pass** (see [results](../../../docs/archive/pi-prototype/results/pi-bringup/README.md)); sustained capacity testing remains open and no sequencer, UI or panel firmware exists. Treat the runtime as prototyped, not approved.

The [instrument requirements](../../instrument.md) and [signal path](../../signal-path.md) guide what we reuse.

## Goal

A personal Elektron/Machinedrum-inspired instrument: step sequencing, parameter locks, predictable state, save/reload, and an entirely custom interface. Target hardware is the Pi 4B, Pico 2 panel controller, and 128×64 OLED described in [hardware.md](../../../hardware.md). Reusing software must leave the musical behavior and display editable.

We own the interface, musical behavior and pattern model. Reuse should reduce work on audio, sequencing or persistence without forcing an existing instrument’s workflow onto ours. Substantial stripping and adaptation are acceptable; retaining unwanted features because they are difficult to remove is not.

Source availability is necessary but does not establish modularity. Before adopting a component, establish what it depends on and whether it can run with our own controls and display. No piano roll, song arranger, Grid controller or existing screen flow is required by our design.

## Projects to learn from and reuse

| Project | What we could reuse | Fit and remaining work |
| --- | --- | --- |
| **[Norns](https://github.com/monome/norns) + [Mosaic](https://github.com/subvertnormality/mosaic)** | Scriptable instrument runtime; Mosaic supplies step locks, slides, trigless locks, song mode, undo/redo and save/load. Both repositories list GPL-3.0. | Useful sequencing reference; the audit finds application coupling and lock-reset behavior that need adaptation. Mosaic expects Norns plus a 128-button Grid, so our panel needs a control/UI adaptation. It supports MIDI devices and internal Norns players; it is not a ready-made Machinedrum sound engine. Its manual also flags performance limits under heavy modulation. |
| **[Zynthian](https://github.com/zynthian/zynthian-ui) / [ZynSeq](https://github.com/zynthian/zynthian-ui/tree/vangelis/zynlibs/zynseq)** | Pi/Linux instrument hosting, routing, state management, and a C++ sequencer behind a Python UI. UI repository lists GPL-3.0. | ZynSeq has a separate native library boundary worth evaluating; the complete Zynthian application brings broader dependencies. [ZynSeq documents](https://wiki.zynthian.org/index.php/ZynSeq_User_Guide) patterns, arrangements, swing, probability, per-note timing/velocity/stutter, and snapshot persistence. The source exposes MIDI control events, but these do not supply our arbitrary parameter ownership and lock-reset semantics. Custom OLED UI and Pico integration remain work. |

Two secondary options: [Zynthbox](https://zynthbox.io/) demonstrates a different front end over Zynthian engines, but targets a 1024×600 touchscreen and describes itself as beta and unsuitable for daily use. [ORAC](https://github.com/TheTechnobear/Orac) is an editable Pure Data modular sound platform with Pi support and presets; consider it for sound generation, with our sequencer and lock behavior still to build.

## Desktop and display simulation

Norns [documents a desktop build](https://github.com/monome/norns/blob/main/readme-setup.md) using SDL, JACK and SuperCollider, and its [shield supports Pi 4B](https://monome.org/docs/norns/shield/). These establish a development route, not compatibility with our DA7212 codec or Pico-owned SSD1309.

For our application, prefer running the core natively with simulated controls and an enlarged 128×64 preview. Keep the real panel behind an adapter. Current hardware notes assign rendering to the Pico: decide whether the Pi sends display state or a framebuffer before coupling the UI to a library. Desktop simulation cannot validate audio latency, clock jitter or UART behavior.

## Reuse direction after source inspection

The [component reuse map](../../software-reuse.md) documents inspected source, dependencies, removal effort and unresolved runtime questions.

The leading proposal is our own instrument application over an existing audio runtime. Evaluate SuperCollider directly. Norns, Mosaic and Zynthian/ZynSeq remain references, not proposed runtime dependencies. The owner prefers one primary audio foundation with our own application, avoiding a stack of adapted instrument projects. This is a recommendation to prototype, not an approved architecture.

We should own:

- The pattern model, base values, step overrides, lock bypass and save/reload behavior.
- The sequencer rules for our drum and effect tracks.
- The display pages, panel gestures and desktop simulator.
- The mapping from machine parameters to the chosen audio runtime.

Reuse audio synthesis and processing primitives, device integration and suitable scheduling utilities where their boundaries fit. Avoid importing an entire application's state model just to obtain one useful feature. The audit distinguishes removing an editor from extracting its underlying engine.

## Next step

Develop the instrument application natively on Mac while Pi capacity validation proceeds separately. On 21 October 2026 the owner listened to the Mac demo and reported that audio sounds fine. Use the same application with simulated panel inputs now and physical panel inputs later; no full Pi emulator is needed. Audio deadlines, driver behavior and thermal headroom must still be measured on the physical Pi.

Two focused work plans are ready:

- [Mac sequencer handoffs](../../mac-sequencer-task.md): integrate TRX-SD first, then a two-track EFM-BD/TRX-SD sequencer with parameter locks. Each task ends with a report to the owner.
- [Controller simulator plan](../../controller-simulator-plan.md): an interactive shell using the supplied panel artwork, followed by connection to the shared application. The shell can be built independently of the sequencer.

Start with an audio capacity experiment before implementing the complete sequencer/UI: reuse the supplied EFM C voices, exercise 16 voices and a 20-voice stress case, two filters per voice, drive, shared delay/reverb and master processing. Add dense parameter changes and repeated machine replacements. Test candidate sample rates/buffer sizes and record deadline misses, peak processing load and sustained thermal behavior. These are proposed measurements, not established performance claims.

The supplied families share `reference/machines/common/md_voice.h`. It specifies mono float output at **44.1 kHz**, arbitrary render lengths and caller-owned state. Internal arithmetic varies: the inspected EFM-BD uses floating point, while TRX-BD uses fixed-point DSP primitives. Do not assume 48 kHz is interchangeable: pitch, envelopes and control timing need explicit adaptation or resampling. The plugin therefore **refuses to run at any rate other than 44.1 kHz** rather than silently re-pitching.

Proceed with **standalone SuperCollider as the first implementation target**, conditional on the Pi capacity test. The existing C DSP is wrapped in a custom UGen plugin rather than translated. The voice interface is kept independent of SuperCollider so it also runs in a native harness. Norns, Mosaic and Zynthian/ZynSeq remain references, not runtime dependencies.

### Implemented so far (plugin prototype)

The wrapper lives in [firmware/](../../../firmware) and is described in [firmware/docs/integration.md](../../../firmware/docs/integration.md). Status:

- **Dependency audit complete.** All 30 reference voices were compiled and linked; no quoted include is missing. Nine translation units include headers that only exist under the untracked `reference/out/`, and eight more depend on those transitively through private tables — 20 voices remain outside the plugin inventory, and no tables were fabricated. Their dependencies are now present locally; the historical blocked label needs updating as voices are integrated. Report: [firmware/docs/dependency-audit.md](../../../firmware/docs/dependency-audit.md).
- **Eleven voices are wrapped**: EFM-BD, EFM-CB, EFM-CP, EFM-CY, EFM-HH, EFM-RS, EFM-SD, EFM-XT, PI-MA, TRX-OH and TRX-SD. EFM-BD was the integration reference; TRX-SD was added on 21 October 2026 (the first wrapped voice that needs the generated `reference/out` boot tables).
- **Build**: CMake targets a `.scx` plugin plus two SuperCollider-free binaries (`md_render`, `md_bench`). The `.scx` and both binaries build and run locally.
- **State**: one `md_voice` instance per UGen, allocated from `RTAlloc` and aligned internally to 64 bytes.
- **Block length**: arbitrary. Rendered output is verified byte-identical between 512- and 37-frame chunking, and the voice's own 32-sample control cadence is preserved.
- **Parameter locks**: knobs are sampled only on the voice's 32-sample control boundaries, so the measured smooth/latch clock (12-block, 384-sample tick) still applies. A control change and a trigger in the same block are documented explicitly in the integration notes.
- **Real-time safety**: no allocation, file I/O or locks in the render path.
- **Validation**: native rendering and end-to-end offline SuperCollider rendering have been compared; see [validation coverage](../../../firmware/tests/README.md). Pi measurements remain pending.
- **Live demo**: [firmware/examples/04_stress.scd](../../../firmware/examples/04_stress.scd) runs the complete graph on the Mac's own audio output at 44.1 kHz — 16 tracks and the optional 20-track stress case, two filters and drive per voice, shared delay/reverb, master drive/compression. Launched with [firmware/scripts/md_stress.sh](../../../firmware/scripts/md_stress.sh), stopped with [md_stop.sh](../../../firmware/scripts/md_stop.sh). It ran without server errors or xruns here; audible quality is for a listener to judge.
- **Two-track sequencer (first slice)**: [firmware/sc/MDSequencer.sc](../../../firmware/sc/MDSequencer.sc) holds the pattern/base/lock model, transport and sinks; [firmware/sc/MDTwoTrack.sc](../../../firmware/sc/MDTwoTrack.sc) runs EFM-BD and TRX-SD for one 16-step pattern with live tempo, trig and lock edits. Launch: [firmware/scripts/md_sequence.sh](../../../firmware/scripts/md_sequence.sh); stop: [md_sequence_stop.sh](../../../firmware/scripts/md_sequence_stop.sh). Design and evidence: [firmware/docs/sequencer.md](../../../firmware/docs/sequencer.md).
- **Parameter locks are per-hit.** Locks use a separate latch path from ordinary knob smoothing: the UGen's optional `lock*` inputs are written straight into the voice's control clock at the trigger sample, and controls the previous hit latched are restored to base on the next hit. Ordinary smoothed knob behavior is unchanged. Measured on this Mac: model checks 44/44, exact per-hit engine checks 97/97 (pitch and decay, both voices, alternating and consecutive locks, first hit, loop wrap, 120/90/160 BPM), live transport checks 23/23, and native-vs-scsynth latch rendering sample-identical (max error 0).

### What still requires hardware or unfinished work

- **Initial Pi bring-up passes.** Native/offline correctness, first-hit locks, two 30-second live workloads and a short block-size sweep are recorded in [the Pi report](../../../docs/archive/pi-prototype/results/pi-bringup/README.md). A sustained soak, final audio interface and measured latency remain pending; see [the test plan](../../../firmware/docs/pi-measurement.md).
- **The plugin loads and renders inside scsynth.** Offline comparisons cover all 11 wrapped voices (99/99 comparisons, max sample error 0, including TRX-SD control changes and retriggers). The full stress graph also runs live on the Mac's audio device (see the live demo note above); the owner subsequently listened and reported that audio sounds fine (21 October 2026).
- **Nineteen voices remain outside the plugin inventory.** Their `reference/out` dependencies are present locally; the audit reports 30/30 compile with the tables present. Being untracked is not the same as being absent. Integration and source packaging remain to do. TRX-SD is wrapped but, unlike the EFM set/PI-MA/TRX-CH, only builds when `reference/out/trx-b2-sine.h` and `reference/out/trx-sd-data.h` are supplied; that packaging requirement is recorded in [firmware/docs/dependency-audit.md](../../../firmware/docs/dependency-audit.md).
- **Sequencer limits are explicit.** Per-hit locks are exact, but a ring after a locked hit continues from the locked value until the next hit; tails, lock-only steps and overlapping decay are still provisional ([sequencer notes](../../../firmware/docs/sequencer.md)). No display or panel firmware, banks, persistence, swing or microtiming.

## Deployment proposal

Raspberry Pi OS Lite 64-bit is proposed for the instrument, subject to testing the selected DA7212 audio board. Standalone SuperCollider is the first implementation target, conditional on the Pi capacity test, at **44.1 kHz** as specified above. See [hardware integration proposals](docs/hardware/proposals.md#9-os-and-storage-proposal) for OS, audio-service, storage, and shutdown considerations.

Latest hardware evidence: [Pi 4 bring-up, 21 October 2026](../../../docs/archive/pi-prototype/results/pi-bringup/README.md).

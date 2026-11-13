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

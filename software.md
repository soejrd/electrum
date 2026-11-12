# Software

Updated 12 November 2026. The production target is **Daisy Seed Rev5 / STM32H750** for the instrument runtime with **STM32G0B1RCT6** selected for panel firmware. Direct cutoff and explicit saves to onboard flash are selected; power circuitry is being reviewed in [hardware](hardware.md). See [hardware](hardware.md), [instrument requirements](docs/instrument.md) and [signal path](docs/signal-path.md).

## Responsibilities

| Component | Responsibility |
| --- | --- |
| Portable C/C++ instrument core on Seed | Pattern state, gestures, sequencing, sample-timed events, voice ownership, p-locks, synthesis, effects and mix |
| Seed hardware adapters | Revision-aware libDaisy/WM8731 audio DMA, USB audio/MIDI, TRS MIDI, memory and persistence |
| G0B1 panel firmware | Scan/debounce controls, decode encoders, read volume ADC, render OLED and drive LEDs |
| UART protocol | Logical input events toward Seed; semantic display/LED state toward G0B1 |
| Desktop emulator | Run the shared instrument core through native audio I/O and the existing browser panel; retain SuperCollider separately as the comparison reference |

Musical state and timing have one owner on Seed. The panel does not duplicate lock resolution, patterns or the sequencer. Use bounded queues and explicit state/ownership; keep blocking storage/USB/UI operations and allocation outside audio callbacks.

## Reuse and current implementation

- `firmware/src/md_voice_instance.*` and the underlying C voices are host-independent reuse candidates. Eleven machines are currently wrapped; see [inventory](firmware/voices.json) and [table dependency audit](firmware/docs/dependency-audit.md).
- The shared integer C [SOURCE renderer](simulator/display/README.md) already serves native/WASM builds. Its existing Cortex-M33 object is build evidence for the earlier target, not a G0B1 firmware result.
- Two-track sequencing, locks and panel gestures exist in SuperCollider/browser code. Port their accepted behavior and fixtures; SuperCollider, JACK/ALSA and Python are not production MCU dependencies.
- Initial Pi correctness and short load results remain [reference measurements](firmware/results/pi-bringup/README.md). They do not establish Seed capacity.

No production MCU runtime, complete G0B1 firmware, final effects graph, storage implementation or stereo USB audio/MIDI has been validated yet.

## Desktop emulator → Seed plan

The owner requested an emulator-first workflow on 12 November 2026. The proposed implementation is **one portable C/C++ instrument core, built for a native desktop host and for Daisy Seed**. This is a functional simulator of the instrument, not an STM32 instruction/peripheral emulator. Firmware deployment means cross-compiling that shared source with a Seed adapter and flashing the resulting firmware; the desktop executable itself does not run on Seed.

### Existing foundations and upstream reuse

| Foundation | Planned use |
| --- | --- |
| Existing `md_voice_instance.*`, registry and C voices | Reuse synthesis and per-hit latch behavior; begin with EFM-BD, which needs no private tables |
| `MDSequencer.sc`, sequencer tests and `simulator/panel.scd` | Port the accepted state/command/gesture behavior to C++; retain SC scenarios as reference fixtures, not a runtime dependency |
| Existing browser artwork, input handling and C/WASM SOURCE renderer | Reuse the panel and visual feedback; replace the application behind its transport |
| [miniaudio](https://miniaud.io/docs/manual/index.html) | Recommended desktop audio-device callback layer; public-domain/MIT No Attribution licensing ([license](https://github.com/mackron/miniaudio/blob/master/LICENSE)) |
| [DaisySP](https://github.com/daisyaudio/DaisySP) | Selected shared C++ DSP library for new processing, beginning with resonators; evaluate filters/drive/delay/reverb by sound and measured cost; retain MD and extracted MONO2K engines |
| [libDaisy](https://github.com/daisyaudio/libDaisy) and [DaisyExamples](https://github.com/daisyaudio/DaisyExamples) | Seed startup, audio and peripheral infrastructure; begin from a minimal Seed audio example and verify Rev5 support at the pinned revision |

DaisySP's [CMake target](https://github.com/daisyaudio/DaisySP/blob/master/CMakeLists.txt) builds a host-independent static library; libDaisy belongs only in the hardware target. The [official Daisy/JUCE example](https://github.com/daisyaudio/Daisy-Juce-Example) demonstrates desktop DaisySP integration, but describes an unfinished mono oscillator proof of concept, not a ready drum-instrument emulator. JUCE becomes useful if a native GUI or DAW plug-in is wanted later; the existing browser panel makes it unnecessary for the first slice. Check the [current JUCE license](https://github.com/juce-framework/JUCE/blob/master/LICENSE.md) before selecting it. These are source/documentation checks, not locally built or measured upstream integrations. Pin selected dependencies and preserve their notices when implementation starts.

### Machine and effects scope confirmed by owner

The emulator will offer **MONO2K synth machines alongside the existing Machinedrum voices**, assignable through the same machine registry on the sixteen instrument tracks. The existing drum engines stay in use; Hortator's duplicate drum machines are outside this port. Extract MONO2K sound generation and its required envelopes/helpers/tables, preserving fixed-point behavior initially. Keep the shared MD sequencer, panel and downstream signal path; do not inherit MONO2K's complete six/eight-track application or automatically stack its full track chain before ours.

Initial MONO2K sound inventory: GND-SIN/NOIS/PERC, SID-6581, FM+STAT/PAR/DYN, SWAV-SAW/PUL/ENS, DIGI-WAV and VOX-6. Implement one representative FM engine first, then port the remaining families in bounded batches with source-render comparisons. MONO2K's FX machines and additional drum machines are outside this synth-machine batch. The [pinned reuse audit](docs/software-reuse.md#fm-1-firmware-reuse-audit--12-november-2026) owns source/dependency evidence; FM+STAT oscillator/tables from the pinned MONO2K revision are now extracted for S01; other families remain pending.

Use the existing trigger stage as the common event model: note pitch, velocity, gate length and probability (owner confirmed 13 November 2026). Implement note-on/note-off and independent per-instance state behind the machine adapter while preserving the existing drum trigger/latch behavior. Machine metadata provides stable namespaced IDs, parameter names/ranges/defaults, reset behavior and parameter-lock mapping for the eight SOURCE encoders. Instrument gate/length, retrigger and glide behavior must be specified before implementing affected synths; do not substitute MONO2K's sequencer semantics. Rendering must retain each engine's internal cadence across arbitrary host callback sizes. Include mixed drum/synth patterns, duplicate synth instances and machine changes in regression and Seed load checks.

**Use DaisySP for new DSP building blocks on desktop and Seed.** It is a library inside our core, while libDaisy provides the Seed hardware layer. Preserve the existing MD and MONO2K engines rather than rewriting them in DaisySP. Start the resonator investigation with DaisySP's audio-excited [Resonator](https://github.com/daisyaudio/DaisySP/blob/master/Source/PhysicalModeling/resonator.h); its [ModalVoice](https://github.com/daisyaudio/DaisySP/blob/master/Source/PhysicalModeling/modalvoice.h) and [StringVoice](https://github.com/daisyaudio/DaisySP/blob/master/Source/PhysicalModeling/stringvoice.h) are self-excited sound generators, not drop-in audio effects. Compare against the owner-liked Hortator resonators and port missing behavior only where needed. A matching algorithm family does not establish identical sound or controls. Resonator routing, instance count and tail behavior remain open in [signal path](docs/signal-path.md).

Implement our own performance-effect behavior using suitable DSP primitives; Hortator is an experience/reference source, not a requested performance-code port. Choose a small first set and define gestures, routing, release/reset behavior and buffer limits before implementation; no speed advantage is assumed without a prototype. Keep this after the mixed-machine emulator slice.

The owner confirmed private personal use with no intended distribution. GPL code reuse is compatible with that scope and does not require publishing private modifications. Preserve upstream notices and provenance during extraction; revisit distribution requirements only if that scope changes. No public release or push is part of this plan.

### Shared core and host boundaries

- **Core:** bounded pattern/track data, commands, gestures, transport, sample-clock scheduling, base/lock resolution, machine ownership, DSP and stereo mix. Prefer C++17 orchestration around the existing C99 voices. No browser, SC, OS or libDaisy types in its public interface.
- **Processing contract:** accept ordered bounded commands and render a requested frame count; schedule events on an integer sample timeline and split processing at event offsets. Use fractional timing accumulation so tempo does not drift from rounding each step. Preallocate voices, buffers and queues; no allocation, locks, file/network operations or flash writes inside the audio callback.
- **Desktop adapter:** miniaudio invokes the core; a loopback service serves existing panel assets and exchanges physical input events/authoritative snapshots. Keep the current HTTP endpoint shapes where practical. Network threads enqueue commands and read published snapshots; they never mutate audio-owned state directly. A Python/static-file bridge may remain temporarily, provided it owns no musical state or clock.
- **Seed adapter:** libDaisy calls the same core; UART receives logical panel events and publishes semantic display/LED state. Hardware timestamps, audio layout, MIDI and persistence sit behind adapters. Desktop browser transport is not the final UART wire format.
- **G0 panel:** scan controls and render semantic state through the existing C renderer. Musical state remains in the core. Preserve release/cancel, session expiry and reconnect recovery across desktop and hardware adapters.

### Bounded implementation sequence

| Order / card | Deliverable | Exit check |
| --- | --- | --- |
| 0 / B00 | Reproducible current baseline and dependency inventory | Record source revision, existing checks and required untracked tables; no unrelated changes bundled |
| 1 / M01 | Portable core plus offline one-voice render target | EFM-BD deterministic scenarios; exact same-target output across varying callback sizes; no SC header/tool requirement when SC targets are disabled |
| 2 / E01 | Playable native emulator using existing browser panel | Two-track SOURCE/transport/locks slice matches accepted gestures; no SC process; background tab does not stop audio; disconnect releases holds without replaying stale edits |
| 2a / S01 | First MONO2K synth alongside MD drums in emulator | Independent instance state, note/gate interface, SOURCE/p-lock mappings and deterministic upstream comparison at 44.1 kHz |
| 3 / M02 + R01 | Early Seed one-voice harness and rate qualification | Same core cross-compiles; real Rev5 audio, clock, cycles and memory measured; selected 44.1 kHz clock/codec configuration qualified before expanding DSP |
| 4 / A01 + S02 + V01 | Sixteen-track mixed drum/synth emulator and Seed workload | Remaining MONO2K families ported in batches; independent instances, machine assignment, filters/drive/shared FX; full Seed graph meets callback deadlines and measured memory budget |
| 4a / X01 + X02 | Resonator audition and custom performance effects | DaisySP-first resonator comparison; routing/gestures settled before integration; allocated buffers and measured worst-case load |
| 5 / D01 + A02/A03 | Pattern save/reload | Confirm unsaved-edit/switch/reload behavior; versioned complete-pattern representation; desktop file round-trip, then recoverable flash saves outside audio callback |
| 6 / P01–P05 | G0 panel integration | Versioned bounded UART protocol, actual controls/display/LED checks, recovery from reconnect; same commands/state as the desktop panel |
| 7 / H01 + U01/U02 + V03 | Hardware acceptance and deployment | Carrier audio, stereo USB audio/MIDI, update/recovery and sustained jam checks on real hardware |

E01 is intentionally the existing two-track behavioral slice, followed by sixteen-track expansion. Do not wait for the whole desktop instrument before trying one voice on Seed. Shared source reduces the porting work; desktop success does not demonstrate MCU capacity. Future independent track rates/lengths, lock-only steps, swing, conditions, retriggers, live recording, fill and samples remain in the backlog rather than prerequisites for the first emulator.

### Rate, reproducibility and open product decisions

The reference ABI and SC plugin are explicitly **44.1 kHz**, including sample-count-based control cadence and DSP constants. Standard libDaisy [SAI rates](https://github.com/daisyaudio/libDaisy/blob/master/src/per/sai.h) do not expose 44.1 kHz. The owner selected 44.1 kHz on 12 November 2026. Preserve that engine rate in the offline and live emulator and qualify custom 44.1 kHz configuration on Seed; simply passing a sample-rate argument is insufficient with the current ABI. A desktop device-rate converter can adapt playback at the host boundary but does not solve Seed DSP-rate compatibility. Keep any 48 kHz bench mode clearly labeled and keep the selected rate and qualification status in [memory/runtime](docs/hardware/memory.md).

M01 makes SC builds optional and factors reusable `md_voices` and `md_core` libraries. `MD_VOICE_SET=EFM_BD` builds the first portable core without SC headers or private tables; the default full reference remains available. The registry also includes TRX-SD, which needs untracked `reference/out` tables. Local presence is not a reproducible clean checkout: make the initial EFM-only target self-contained, then explicitly resolve table provenance, availability and image size before enabling table-dependent voices. Do not regenerate or substitute sound tables silently.

Before storage and the full voice graph, budget H750 internal flash and the shared QSPI application/assets/saves partition. Link the actual code/tables and measure RAM, stack and external-memory traffic. Compare desktop renders with appropriate numeric tolerance across architectures; only same-build deterministic chunk-size checks require byte identity.

Keep existing provisional ringing-tail behavior during the first parity port. Save/reload semantics, tail/lock-only behavior, incompatible machine-lock handling and remaining gestures need focused owner decisions before their dependent cards. No new semantics are inferred from the old SC implementation.

## Next step

The M01 offline slice is implemented on `codex/emulator-core`: sample-timed bounded events, shared trigger data, EFM-BD adapter and WAV output. See [build/check commands and limitations](firmware/README.md#portable-core-m01). Next bounded card is E01, connecting native live audio and the existing panel. No live emulator, MONO2K port or Seed hardware result is claimed by M01.

## Earlier research and prototype

[Source reuse audit](docs/software-reuse.md) retains the original Norns/Mosaic/Zynthian investigation. These are behavioral/source references, not MCU runtime choices. The [previous software plan](docs/archive/pi-prototype/software.md) preserves the earlier Pi/SuperCollider deployment proposal and its evidence links.

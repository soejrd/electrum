# Software

Updated 30 October 2026. The production target is **Daisy Seed Rev5 / STM32H750** for the instrument runtime with **STM32G0B1RCT6** selected for panel firmware. Direct cutoff and explicit saves to onboard flash are selected; power circuitry is being reviewed in [hardware](hardware.md). See [hardware](hardware.md), [instrument requirements](docs/instrument.md) and [signal path](docs/signal-path.md).

## Responsibilities

| Component | Responsibility |
| --- | --- |
| Portable C/C++ instrument core on Seed | Pattern state, gestures, sequencing, sample-timed events, voice ownership, p-locks, synthesis, effects and mix |
| Seed hardware adapters | Revision-aware libDaisy/WM8731 audio DMA, USB audio/MIDI, TRS MIDI, memory and persistence |
| G0B1 panel firmware | Scan/debounce controls, decode encoders, read volume ADC, render OLED and drive LEDs |
| UART protocol | Logical input events toward Seed; semantic display/LED state toward G0B1 |
| Desktop simulator/reference | Preserve the existing browser/bridge/SuperCollider tool for development and behavioral/audio comparisons |

Musical state and timing have one owner on Seed. The panel does not duplicate lock resolution, patterns or the sequencer. Use bounded queues and explicit state/ownership; keep blocking storage/USB/UI operations and allocation outside audio callbacks.

## Reuse and current implementation

- `firmware/src/md_voice_instance.*` and the underlying C voices are host-independent reuse candidates. Eleven machines are currently wrapped; see [inventory](firmware/voices.json) and [table dependency audit](firmware/docs/dependency-audit.md).
- The shared integer C [SOURCE renderer](simulator/display/README.md) already serves native/WASM builds. Its existing Cortex-M33 object is build evidence for the earlier target, not a G0B1 firmware result.
- Two-track sequencing, locks and panel gestures exist in SuperCollider/browser code. Port their accepted behavior and fixtures; SuperCollider, JACK/ALSA and Python are not production MCU dependencies.
- Initial Pi correctness and short load results remain [reference measurements](firmware/results/pi-bringup/README.md). They do not establish Seed capacity.

No production MCU runtime, complete G0B1 firmware, final effects graph, storage implementation or stereo USB audio/MIDI has been validated yet.

## Next step

Preserve and checkpoint the current uncommitted implementation, then establish the portable runtime boundary and a **Daisy Seed audio harness**. The engine/reference contract remains 44.1 kHz; standard libDaisy does not expose it as an audio rate. Begin with labeled 48 kHz bench work and rate-aware DSP; qualify a custom 44.1 kHz configuration or explicitly settle a product-rate change. Test one C voice, then sixteen voices plus the intended filters/drive/shared effects, p-locks and pattern changes. Measure deadline misses, peak cycles, RAM/stack, binary/tables and external-memory traffic. Cross-check behavior on the owned Teensy 4.1.

Bring up G0B1 independently with SWD, the shared renderer and a versioned UART protocol. Validate the Seed carrier analogue/headphone and power circuits on actual hardware. Implement stereo USB audio/MIDI on Seed Full Speed USB; the owner has retired sixteen-channel USB recording. Validate descriptors, stream directions, rate/format, buffering and clock feedback on the selected host. Budget H750 internal flash and the shared QSPI application/assets/saves partition before porting large tables. [Task board](TASKS.md).

## Earlier research and prototype

[Source reuse audit](docs/software-reuse.md) retains the original Norns/Mosaic/Zynthian investigation. These are behavioral/source references, not MCU runtime choices. The [previous software plan](docs/archive/pi-prototype/software.md) preserves the earlier Pi/SuperCollider deployment proposal and its evidence links.

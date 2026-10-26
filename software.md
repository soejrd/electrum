# Software

Updated 26 October 2026. The production target is **STM32H743IIT6** for the instrument runtime and **STM32G0B1RCT6** for panel firmware. See [hardware](hardware.md), [instrument requirements](docs/instrument.md) and [signal path](docs/signal-path.md).

## Responsibilities

| Component | Responsibility |
| --- | --- |
| Portable C/C++ instrument core on H743 | Pattern state, gestures, sequencing, sample-timed events, voice ownership, p-locks, synthesis, effects and mix |
| H743 hardware adapters | AIC3204 SAI/I²S DMA, USB audio/MIDI, TRS MIDI, memory and persistence |
| G0B1 panel firmware | Scan/debounce controls, decode encoders, read volume ADC, render OLED and drive LEDs |
| UART protocol | Logical input events toward H743; semantic display/LED state toward G0B1 |
| Desktop simulator/reference | Preserve the existing browser/bridge/SuperCollider tool for development and behavioral/audio comparisons |

Musical state and timing have one owner on H743. The panel does not duplicate lock resolution, patterns or the sequencer. Use bounded queues and explicit state/ownership; keep blocking storage/USB/UI operations and allocation outside audio callbacks.

## Reuse and current implementation

- `firmware/src/md_voice_instance.*` and the underlying C voices are host-independent reuse candidates. Eleven machines are currently wrapped; see [inventory](firmware/voices.json) and [table dependency audit](firmware/docs/dependency-audit.md).
- The shared integer C [SOURCE renderer](simulator/display/README.md) already serves native/WASM builds. Its existing Cortex-M33 object is build evidence for the earlier target, not a G0B1 firmware result.
- Two-track sequencing, locks and panel gestures exist in SuperCollider/browser code. Port their accepted behavior and fixtures; SuperCollider, JACK/ALSA and Python are not production MCU dependencies.
- Initial Pi correctness and short load results remain [reference measurements](firmware/results/pi-bringup/README.md). They do not establish H743 capacity.

No production MCU runtime, complete G0B1 firmware, final effects graph, storage implementation or sixteen-channel USB capture has been validated yet.

## Next step

Preserve and checkpoint the current uncommitted implementation, then establish the portable runtime boundary and a **Daisy Seed audio harness**. Keep the engine contract at 44.1 kHz; label any temporary 48 kHz bench result explicitly. Test one C voice, then sixteen voices plus the intended filters/drive/shared effects, p-locks and pattern changes. Measure deadline misses, peak cycles, RAM/stack, binary/tables and external-memory traffic. Cross-check behavior on the owned Teensy 4.1.

Bring up G0B1 independently with SWD, the shared renderer and a versioned UART protocol. Validate the selected AIC3204/USB3300 circuits on actual hardware before manufacture and integrated acceptance. [Task board](TASKS.md).

## Earlier research and prototype

[Source reuse audit](docs/software-reuse.md) retains the original Norns/Mosaic/Zynthian investigation. These are behavioral/source references, not MCU runtime choices. The [previous software plan](docs/archive/pi-prototype/software.md) preserves the earlier Pi/SuperCollider deployment proposal and its evidence links.

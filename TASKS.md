# MD Controller task board

Updated 26 October 2026 for the selected STM32 architecture. This board tracks work; [instrument requirements](docs/instrument.md) define behavior. No code task is started by this documentation update.

## Next milestone

A playable sixteen-track synthesized instrument on **H743IIT6**, using **G0B1RCT6** panel firmware and the **AIC3204** codec: SOURCE editing, reliable per-hit locks, machine assignment and one safely saved/reloaded pattern. Bring up USB3300 and validate sixteen mono USB capture channels separately. Requirements for later sequencing features remain intact.

## Ready

| ID | Work | Deliverable |
| --- | --- | --- |
| B00 | Integrate/checkpoint current dirty work | Preserve simulator/renderer/startup changes, run relevant existing checks and make a reproducible base when assigned; no unsolicited push |
| D01 | Settle save/reload behavior | Owner-confirmed unsaved edits, switching/recovery rules and versioned single-pattern representation |
| D02 | Reconcile panel/net map | Match artwork, 35-button requirement, nine encoders, pot, LEDs and actual PCB nets; record discrepancies |
| H02 | Finish MCU/memory pin and clock plan | Simultaneous selected SDRAM/NOR, codec, ULPI, MIDI, panel UART and debug allocation; exact clock parts and timings |
| H03 | Design power system | Single USB-C 5 V/3 A load/inrush budget, CC detection, standby/main rails, rocker, red insufficient-power LED and safe storage shutdown |
| H04 | Complete audio/USB/MIDI schematic | AIC3204 analogue components/supplies, USB3300/USB-C and compliant MIDI circuits; coordinate H02/H03 |

B00 precedes implementation. Schematic planning can proceed using the selected architecture; no MCU benchmark is needed to reopen the settled shortlist by default.

## Implementation backlog

| ID | Work | Prerequisites / acceptance |
| --- | --- | --- |
| M01 | Portable instrument-core boundary | B00; reuse C voice wrapper and accepted gesture/lock behavior, explicit hardware adapters; preserve desktop reference |
| M02 | Daisy audio scaffold | M01; one C voice in real callback, correct rate/clock and measured cycles/RAM; identify actual Seed revision/memory |
| V01 | Sustained sixteen-voice MCU workload | M02; intended filter/drive/FX graph and dense controls; record peak callback load, misses, RAM/stack and memory traffic with settings/source revision |
| V02 | MCU margin and portability | V01; heavier workload and Teensy comparison; measured results, not extrapolated Pi capacity |
| P01 | Versioned panel UART protocol | B00 + D02 logical IDs; framing/version/length/error handling, held-control release, snapshots and traffic budget |
| P02 | G0B1 diagnostic firmware | P01; build/flash/SWD startup, portable renderer linked; distinguish compile-only evidence from real execution |
| P03 | Controls bring-up | P02 + assembled panel/confirmed pin map; matrix combinations, encoder speed, debounce, pot ADC and no stuck holds |
| P04 | OLED/LED bring-up | P02 + assembled panel/map; actual SOURCE fixtures, orientation/order, timer/DMA LED output and measured scan responsiveness |
| P05 | Panel↔H743 integration | P01/P03/P04 + M01; real inputs and authoritative display/LED feedback, reconnect recovery; no duplicated musical state |
| A01 | Sixteen-track runtime slice | M02; track isolation, first-hit locks, selection and clean transport; existing wrapped machines, no hidden master processing |
| A02 | Pattern codec/validation | A01 + D01; round-trip fixtures, ranges/version/machine validation; transient UI state excluded |
| A03 | Safe save/reload | A02 + selected storage; interrupted/corrupt saves preserve last good state; no writes in audio callbacks |
| A04 | Track machine assignment | A01; stable IDs, independent ownership and agreed incompatible-lock behavior |
| A05 | Ringing-tail/lock-only behavior | B00; focused owner-approved examples before changing semantics |
| H01 | AIC3204 hardware bring-up/latency | H02/H03/H04 + hardware; full duplex 44.1 kHz, loaded outputs, headroom/noise, volume/mute and actual loopback measurement |
| U01 | USB audio/MIDI | H02/H04 + USB3300 hardware/runtime; stereo first, then sustained sixteen mono capture channels, clock/host/Reaper checks |
| U02 | Shared-port firmware updates | Custom H743 USB/ULPI bootloader, interrupted-update recovery via SWD; panel update protocol/bootloader separately |
| V03 | Playable-hardware acceptance | V01/P05/A03/A04/H01; jam checklist, sustained load and owner review; USB acceptance reported separately |

IDs V01/V02 now mean **MCU** tests; the previous Pi soak briefs are retired. P02/P05 and H01 similarly target STM32/AIC3204 rather than Pico/Pi/DA7212. No work is currently claimed as Doing.

## Existing work and review

- Eleven wrapped C machines, native/SC comparison tools, two-track sequencer and per-hit locks remain reusable foundations.
- Browser panel and shared C SOURCE renderer exist; review outstanding artwork/gesture details and startup fixes with the owner. Preserve uncommitted work.
- [Initial Pi report](firmware/results/pi-bringup/README.md): reference correctness and short load measurements only. MCU capacity is unmeasured.
- Existing simulator builds target native/WASM and Cortex-M33; G0B1 execution still needs proof.

## Working rules

Claim one bounded card explicitly, record owner/branch, inspect current changes and preserve other work. Keep requirements, implementation and measured evidence distinct. Return changed files, checks, reproduction commands and limitations for review; do not automatically start dependent cards. Hardware resources need one test owner at a time.

## Later scope

Independent track lengths/rates, queued patterns/banks, probability/conditions/retriggers, swing/slide/accent, shared FX sequences, machine locks, fill/performance controls, live recording and remaining machine families. Samples follow synthesis; no new cue bus. Split each increment into a bounded card before implementation.

[Previous task briefs and statuses](docs/archive/pi-prototype/TASKS.md) are preserved for behavioral acceptance detail, not current Pi/Pico deployment instructions.

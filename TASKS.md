# MD Controller task board

Updated 30 October 2026 for the Seed Rev5 carrier architecture. This board tracks work; [instrument requirements](docs/instrument.md) define behavior. No code task is started by this documentation update.

## Next milestone

A playable sixteen-track synthesized instrument on **Daisy Seed Rev5**, using **G0B1RCT6** panel firmware and the onboard **WM8731** codec: SOURCE editing, reliable per-hit locks, machine assignment and one safely saved/reloaded pattern. Stereo USB audio/MIDI is accepted by the owner, replacing the sixteen-channel USB recording target. Preserve the 44.1 kHz reference contract while qualifying actual Seed rates. Requirements for later sequencing features remain intact.

## Ready

| ID | Work | Deliverable |
| --- | --- | --- |
| B00 | Integrate/checkpoint current dirty work | Preserve simulator/renderer/startup changes, run relevant existing checks and make a reproducible base when assigned; no unsolicited push |
| D01 | Settle save/reload behavior | Owner-confirmed unsaved edits, switching/recovery rules and versioned single-pattern representation |
| D02 | Reconcile panel/net map | Match artwork, 35-button requirement, nine encoders, pot, LEDs and actual PCB nets; record discrepancies |
| H02 | Close Seed carrier pin/clock/mechanics plan | Use hardware.md and pin-clock-plan.md; verify actual Rev5 schematic/module, socket/USB access, G0 map and 44.1 kHz versus standard libDaisy rates; final simultaneous pin map after architecture/power review |
| H03 | Redesign carrier power system | Architecture/budget selected: 5 V / 3 A, 2.10 A design allocation, TUSB320LAI + TPS259470A + TLV70433, direct cutoff/no standby. Enter/review schematic, refresh BOM stock and validate loads, thermal/inrush/fault/service-power behavior |
| H04 | Complete Seed audio/USB/MIDI schematic | PAM8908JER / C33233 selected; headphone suitability accepted by owner. Close headphone schematic/BOM and revise input/output support, use the selected protected micro-USB pigtail, check MIDI pin changes and power-off states; coordinate H02/H03 |

B00 precedes implementation. Schematic planning can proceed using the Seed direction; resolve circuit/rate gaps before board release. No firmware implementation is started by this update.

## Implementation backlog

| ID | Work | Prerequisites / acceptance |
| --- | --- | --- |
| M01 | Portable instrument-core boundary | B00; reuse C voice wrapper and accepted gesture/lock behavior, explicit hardware adapters; preserve desktop reference |
| M02 | Daisy audio scaffold | M01; one C voice in real callback, correct rate/clock and measured cycles/RAM; verify Rev5 WM8731 init, memory and executable/assets/saves partition |
| V01 | Sustained sixteen-voice MCU workload | M02; intended filter/drive/FX graph and dense controls; record peak callback load, misses, RAM/stack and memory traffic with settings/source revision |
| V02 | MCU margin and portability | V01; heavier workload and Teensy comparison; measured results, not extrapolated Pi capacity |
| P01 | Versioned panel UART protocol | B00 + D02 logical IDs; framing/version/length/error handling, held-control release, snapshots and traffic budget |
| P02 | G0B1 diagnostic firmware | P01; build/flash/SWD startup, portable renderer linked; distinguish compile-only evidence from real execution |
| P03 | Controls bring-up | P02 + assembled panel/confirmed pin map; matrix combinations, encoder speed, debounce, pot ADC and no stuck holds |
| P04 | OLED/LED bring-up | P02 + assembled panel/map; actual SOURCE fixtures, orientation/order, timer/DMA LED output and measured scan responsiveness |
| P05 | Panel↔Seed integration | P01/P03/P04 + M01; real inputs and authoritative display/LED feedback, reconnect recovery; no duplicated musical state |
| A01 | Sixteen-track runtime slice | M02; track isolation, first-hit locks, selection and clean transport; existing wrapped machines, no hidden master processing |
| A02 | Pattern codec/validation | A01 + D01; round-trip fixtures, ranges/version/machine validation; transient UI state excluded |
| A03 | Safe save/reload | A02 + onboard flash partition; explicit saves, wait for completion; interrupted/corrupt saves preserve last good state; no writes in audio callbacks |
| A04 | Track machine assignment | A01; stable IDs, independent ownership and agreed incompatible-lock behavior |
| A05 | Ringing-tail/lock-only behavior | B00; focused owner-approved examples before changing semantics |
| H01 | Seed carrier audio bring-up/latency | H02/H03/H04 + hardware; qualify selected rate, full duplex, line and headphone loads, headroom/noise, volume/mute and loopback latency |
| U01 | Stereo USB audio/MIDI | Seed Full Speed USB; close stream directions/rate/format, descriptors, buffers and clock feedback; sustained audio + MIDI/host/Reaper tests; sixteen-channel recording retired |
| U02 | Shared-port firmware updates | Verify ROM DFU via preferred micro-USB link or Daisy extdfu for header USB; large-image QSPI boot/partition and interrupted-update recovery; G0 SWD/bootloader separately |
| V03 | Playable-hardware acceptance | V01/P05/A03/A04/H01; jam checklist, sustained load and owner review; USB acceptance reported separately |

IDs V01/V02 now mean **MCU** tests; the previous Pi soak briefs are retired. P02/P05 and H01 similarly target Seed/WM8731 + G0 rather than the previous discrete codec or Pi/Pico. No work is currently claimed as Doing.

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

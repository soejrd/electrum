# Remaining work

Milestone: a playable sixteen-track Seed Rev5 instrument with G0B1 panel, qualified 44.1 kHz audio and safe pattern save/reload. Current firmware capabilities and checks: [firmware README](firmware/README.md). Intended behavior and unresolved decisions: [requirements](firmware/requirements.md). Hardware task details remain in [hardware.md](hardware.md).

## Backlog

| ID | Work | Prerequisites / acceptance |
| --- | --- | --- |
| D01 | Settle save/reload behavior | Owner-confirmed unsaved edits, switching/recovery rules and versioned single-pattern representation |
| D02 | Reconcile panel/net map | Match artwork, 35-button requirement, nine encoders, pot, LEDs and actual PCB nets; record discrepancies |
| H02 | Close Seed carrier pin/clock/mechanics plan | Use hardware.md and pin-clock-plan.md; verify actual Rev5 schematic/module, socket/USB access, G0 map and 44.1 kHz versus standard libDaisy rates; final simultaneous pin map after architecture/power review |
| H03 | Redesign carrier power system | Architecture/budget selected: 5 V / 3 A, 2.10 A design allocation, TUSB320LAI + TPS259470A + TLV70433, direct cutoff/no standby. Enter/review schematic, refresh BOM stock and validate loads, thermal/inrush/fault/service-power behavior |
| H04 | Complete Seed audio/USB/MIDI schematic | PAM8908JER / C33233 selected; headphone suitability accepted by owner. Close headphone schematic/BOM and revise input/output support, use the selected protected micro-USB pigtail, check MIDI pin changes and power-off states; coordinate H02/H03 |
| A06 | Portable effects graph | Define filter controls, drive/amp, sends, mixer and shared/master FX sequencing from requirements; measure buffers, tails and CPU on Seed |
| X01 | DaisySP resonator comparison/integration | Portable core; compare audio-excited DaisySP Resonator against desired Hortator behavior; decide routing/instances/tails in firmware/requirements.md before integration; record Seed CPU/RAM and missing features |
| X02 | Custom performance effects | Native emulator; follow mixed-machine slice; owner-selected initial effects, gestures/routing/release/reset rules and bounded buffers; implement with DSP primitives, no Hortator performance-code port assumed |
| R01 | Qualify shared-engine sample rate | M02; owner-selected 44.1 kHz engine rate; qualify custom Seed clock/codec configuration; report blockers before changing rate; decision belongs in docs/hardware/memory.md |
| M02 | Daisy audio scaffold | Portable core; one machine in real callback, correct rate/clock and measured cycles/RAM; verify Rev5 WM8731 init, memory and executable/assets/saves partition |
| V01 | Sustained sixteen-voice MCU workload | M02; mixed MD/MONO2K machines, intended filter/drive/FX graph and dense controls; record peak callback load, misses, RAM/stack and memory traffic with settings/source revision |
| P01 | Versioned panel UART protocol | D02 logical IDs; framing/version/length/error handling, held-control release, snapshots and traffic budget |
| P02 | G0B1 diagnostic firmware | P01; build/flash/SWD startup, portable renderer linked; distinguish compile-only evidence from real execution |
| P03 | Controls bring-up | P02 + assembled panel/confirmed pin map; matrix combinations, encoder speed, debounce, pot ADC and no stuck holds |
| P04 | OLED/LED bring-up | P02 + assembled panel/map; actual SOURCE fixtures, orientation/order, timer/DMA LED output and measured scan responsiveness |
| P05 | Panel↔Seed integration | P01/P03/P04 + portable core; real inputs and authoritative display/LED feedback, reconnect recovery; no duplicated musical state |
| A02 | Pattern codec/validation | D01; round-trip fixtures, ranges/version/machine validation; transient UI state excluded |
| A03 | Safe save/reload | A02 + onboard flash partition; explicit saves, wait for completion; interrupted/corrupt saves preserve last good state; no writes in audio callbacks |
| A05 | Ringing-tail/lock-only behavior | Owner decision; focused owner-approved examples before changing semantics |
| H01 | Seed carrier audio bring-up/latency | H02/H03/H04 + hardware; qualify selected rate, full duplex, line and headphone loads, headroom/noise, volume/mute and loopback latency |
| U01 | Stereo USB audio/MIDI | Seed Full Speed USB; close stream directions/rate/format, descriptors, buffers and clock feedback; sustained audio + MIDI/host/Reaper tests; sixteen-channel recording retired |
| U02 | Shared-port firmware updates | Verify ROM DFU via preferred micro-USB link or Daisy extdfu for header USB; large-image QSPI boot/partition and interrupted-update recovery; G0 SWD/bootloader separately |
| V03 | Playable-hardware acceptance | V01/P05/A03/H01; jam checklist, sustained load and owner review; USB acceptance reported separately |

The portable core, native emulator, 42-machine catalog, sixteen-track desktop runtime, assignment, SOURCE/TRIGGER locks, picker and mute window are implemented. Seed/panel execution, capacity and owner browser/listening acceptance remain unvalidated. Desktop completion does not close hardware acceptance.

Later sequencing work: independent lengths/rates, microtiming, queued patterns/banks, loop conditions/retriggers, swing/slide/accent, lock bypass, machine locks, live recording, custom fill and samples. Resolve the corresponding open requirements before splitting these into tasks.

Choose one bounded task before implementation; settle its open behavior first. Keep checks and limitations with the owning task/circuit instead of appending a running development diary here.

# MD Controller task board

Updated 12 November 2026 for the Seed Rev5 carrier architecture and emulator-first software plan. This board tracks work; [instrument requirements](docs/instrument.md) define behavior. Implementation began 13 November 2026 on `codex/emulator-core` (owner: Codex); M01 is the first bounded slice.

## Next milestone

A playable sixteen-track synthesized instrument on **Daisy Seed Rev5**, using **G0B1RCT6** panel firmware and the onboard **WM8731** codec: SOURCE editing, reliable per-hit locks, machine assignment and one safely saved/reloaded pattern. Stereo USB audio/MIDI is accepted by the owner, replacing the sixteen-channel USB recording target. The owner selected 44.1 kHz; qualify that rate on the actual Seed. Requirements for later sequencing features remain intact.

## Ready

| ID | Work | Deliverable |
| --- | --- | --- |
| B00 | Portable-core baseline preserved | Complete for M01: base `08312b5`, prior planning edits backed up locally, full existing lock checks pass and isolated EFM-only source build passes; no commit/push |
| D01 | Settle save/reload behavior | Owner-confirmed unsaved edits, switching/recovery rules and versioned single-pattern representation |
| D02 | Reconcile panel/net map | Match artwork, 35-button requirement, nine encoders, pot, LEDs and actual PCB nets; record discrepancies |
| H02 | Close Seed carrier pin/clock/mechanics plan | Use hardware.md and pin-clock-plan.md; verify actual Rev5 schematic/module, socket/USB access, G0 map and 44.1 kHz versus standard libDaisy rates; final simultaneous pin map after architecture/power review |
| H03 | Redesign carrier power system | Architecture/budget selected: 5 V / 3 A, 2.10 A design allocation, TUSB320LAI + TPS259470A + TLV70433, direct cutoff/no standby. Enter/review schematic, refresh BOM stock and validate loads, thermal/inrush/fault/service-power behavior |
| H04 | Complete Seed audio/USB/MIDI schematic | PAM8908JER / C33233 selected; headphone suitability accepted by owner. Close headphone schematic/BOM and revise input/output support, use the selected protected micro-USB pigtail, check MIDI pin changes and power-off states; coordinate H02/H03 |

B00 precedes implementation. Schematic planning can proceed using the Seed direction; resolve circuit/rate gaps before board release. M01 implements the desktop-portable offline slice; Seed and panel firmware are not yet started.

## Implementation backlog

| ID | Work | Prerequisites / acceptance |
| --- | --- | --- |
| M01 | Portable instrument-core boundary | B00; reuse C voice wrapper and accepted gesture/lock behavior, explicit hardware adapters; preserve desktop reference |
| E01 | Native desktop emulator | M01; miniaudio host + existing browser panel, two-track SOURCE/transport/lock parity, no SC runtime; cancellation/reconnect and callback-size checks; see [software plan](software.md#desktop-emulator--seed-plan) |
| S01 | First MONO2K synth in emulator | M01/E01; inventory non-drum engines and dependencies; extract one FM engine with caller-owned state, note/gate support, SOURCE/lock mapping; pinned upstream render comparison at 44.1 kHz; independent duplicate instances |
| S02 | Remaining MONO2K synth families | S01; port GND, SID, remaining FM, SWAV, DIGI-WAV and VOX in bounded batches; stable IDs/metadata, machine-change tests, mixed MD/synth patterns; measure Seed cost via M02/V01; duplicate drums and FX machines excluded |
| X01 | DaisySP resonator comparison/integration | M01/E01; compare audio-excited DaisySP Resonator against desired Hortator behavior; decide routing/instances/tails in signal-path.md before integration; record Seed CPU/RAM and missing features |
| X02 | Custom performance effects | E01; follow mixed-machine slice; owner-selected initial effects, gestures/routing/release/reset rules and bounded buffers; implement with DSP primitives, no Hortator performance-code port assumed |
| R01 | Qualify shared-engine sample rate | M01/M02; owner-selected 44.1 kHz engine rate; qualify custom Seed clock/codec configuration; report blockers before changing rate; decision belongs in docs/hardware/memory.md |
| M02 | Daisy audio scaffold | M01; one C voice in real callback, correct rate/clock and measured cycles/RAM; verify Rev5 WM8731 init, memory and executable/assets/saves partition |
| V01 | Sustained sixteen-voice MCU workload | M02; mixed MD/MONO2K machines, intended filter/drive/FX graph and dense controls; record peak callback load, misses, RAM/stack and memory traffic with settings/source revision |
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

IDs V01/V02 now mean **MCU** tests; the previous Pi soak briefs are retired. P02/P05 and H01 similarly target Seed/WM8731 + G0 rather than the previous discrete codec or Pi/Pico. M01 completed its first offline slice on 13 November 2026; E01 native live slice is implemented; owner browser/audio acceptance pending.

## M01 Result — 13 November 2026

Owner: Codex · branch: `codex/emulator-core` · base: `08312b5`. Existing planning edits preserved; pre-implementation patch saved locally at `/tmp/md-controller-before-m01.patch` (not a commit). The EFM-only target is reproducible without private tables; full historical voice availability still depends on `reference/out`.

Implemented optional SC builds, reusable voice/core libraries, bounded sample-timed trigger/base events, per-hit source locks, deterministic probability, gate expiry/replacement, caller-owned EFM-BD state and an offline stereo WAV host. Trigger pitch/velocity/gate/probability are one event contract as confirmed by the owner. M01 remains one voice without pattern sequencing or UI transport. EFM-BD supports neutral note 60 only (other notes rejected), linear harness velocity and one-shot tails; full musical pitch/velocity mapping is still pending.

Checks: native minimal core tests; default full reference/plugin build and existing lock tests; exact direct-C parity across seven callback sizes; identical two-second 44.1 kHz WAVs at 37/512-frame chunks. An isolated source build without SC headers/vendor or `reference/out` passes. Address/undefined-behavior sanitizer tests pass; generated registries reproduce exactly. Commands and limits: [firmware README](firmware/README.md#portable-core-m01). No audio-device, browser or Seed execution claimed. E01 is the next separate card.

## E01 Result — 13 November 2026

Owner: Codex · branch: `codex/emulator-core`. Native macOS AudioQueue host with EFM-BD/EFM-SD, sample-clock two-track sequencing, base/lock editing, transport, tempo and track mute. Existing browser input/reconnect paths connect over loopback HTTP; artwork updated to 0.40, including PERFORM, MUTE, SETTING and removed mode LEDs. Added snare metadata to the shared display renderer. No SuperCollider/private tables needed for `PANEL`. Run `simulator/start.sh`; see [simulator README](simulator/README.md). Native core checks pass; owner browser/audio acceptance remains pending. MONO2K, full effects, saving and sixteen-track expansion are not implemented in this card.

## S01 Result — 13 November 2026

Owner: Codex · branch: `codex/emulator-core`. Extracted MONO2K FM+STAT oscillator and required tables at `95d5763` with GPL source provenance. Added a shared Machine adapter and independent synth track 3 to the live host, source controls/locks, and display metadata. Initial gate/velocity amp wrapper is local, with C3/200 ms demo triggers; editable trigger page and arbitrary assignment remain later work. Core/FM tests pass; extracted oscillator matches upstream samples at neutral controls beyond the local attack ramp. Optional CMake `MD_MONO2K_REFERENCE_DIR` reproduces that test against the pinned checkout. Owner live acceptance pending; no browser automation performed for S01. S02 remains unstarted.

## Trigger page Result — 13 November 2026

Owner: Codex · branch: `codex/emulator-core`. Native trigger bases/locks resolve ROOT/VEL/LEN/COND into each hit; COND is 0–100% only. Browser page switching and shared display show four active controls, E–H empty. Source/trigger lock banks stay independent and both clear when disabling a trig. LEN is in 1/16-step units, gate sample count follows tempo. FM ROOT/gate feed the synth; initial MD ROOT uses playback-rate interpolation (including envelope-time scaling). Existing core/FM/upstream checks pass. Terminal integration checks cover trigger editing/locks and zero/full probability; owner listening acceptance pending.

## Existing work and review

- Eleven wrapped C machines, native/SC comparison tools, two-track sequencer and per-hit locks remain reusable foundations.
- Browser panel and shared C SOURCE renderer exist; review outstanding artwork/gesture details and startup fixes with the owner. Preserve uncommitted work.
- [Initial Pi report](docs/archive/pi-prototype/results/pi-bringup/README.md): reference correctness and short load measurements only. MCU capacity is unmeasured.
- Existing simulator builds target native/WASM and Cortex-M33; G0B1 execution still needs proof.

## Working rules

Claim one bounded card explicitly, record owner/branch, inspect current changes and preserve other work. Keep requirements, implementation and measured evidence distinct. Return changed files, checks, reproduction commands and limitations for review; do not automatically start dependent cards. Hardware resources need one test owner at a time.

## Later scope

Independent track lengths/rates, queued patterns/banks, probability/conditions/retriggers, swing/slide/accent, shared FX sequences, machine locks, fill/performance controls, live recording and remaining machine families. Samples follow synthesis; no new cue bus. Split each increment into a bounded card before implementation.

[Previous task briefs and statuses](docs/archive/pi-prototype/TASKS.md) are preserved for behavioral acceptance detail, not current Pi/Pico deployment instructions.

## Framework cleanup Result — 13 November 2026

Owner: Codex, branch `codex/emulator-core`. Extracted portable Instrument runtime from macOS audio adapter without changing render logic. Centralized playable emulator labels/IDs for Python and MONO2K display generation in `firmware/machines.json`. Archived Raspberry Pi measurements/procedure; Physical Modeling voices remain. Terminal trigger integration passes. Remaining framework work: portable gesture controller, typed commands/snapshots, explicit display views, unified generated machine inventory and effects routing. Browser acceptance belongs to owner; no browser used.

Framework continuation: portable Controller now owns gestures and page selection; typed CommandKind and named InstrumentSnapshot replace numeric core contracts/offsets. Instrument internals are private. Display v4 adds explicit view identity and shared parameter-view definitions. Terminal controller, trigger integration, sound parity and native/WASM display checks cover this refactor; no browser testing.

## Machine picker Result — 13 November 2026

SHIFT+SYNTH opens MD/M2K folders, navigated by arrows or DATA; YES assigns, NO goes back/cancels. Portable Controller owns navigation, Instrument assigns preallocated machine instances and publishes assignment in named snapshots. Display view 2 has an inverted header/list selection, folder arrows and static waveform motif. Current selectable engines are the three integrated machines; full catalogs remain pending integration. Source settings/locks reset on assignment, triggers remain. Four C++ tests, native trigger/picker regressions and 1012 native/WASM cases pass. No browser checks; owner visual/listening acceptance pending.

MD catalog expansion: all 30 existing clone descriptors compile with local private tables and are selectable in MD; M2K remains FM+STAT. Generated catalog unifies runtime names, picker indices, Python metadata and display labels. Scrolling list handles the full folder. Assignment/render regression covers all 31 entries; hardware memory/performance and owner listening remain separate.

MD picker columns: family/voice navigation lives in Controller; MD families are TRX/EFM/PI with role preservation across families. Renderer uses two columns, focus underline and scrolling voice selection. Terminal picker regression covers TRX SD → EFM SD and assignment. No browser testing.

Mute window: independent overlay/input interception, direct SHIFT+TRIG, immediate in-window toggles and staged batch commit on SHIFT release. Sixteen runtime tracks; extra patterns empty. Terminal mute/picker/trigger and C++ checks pass; 1015 native/WASM cases include overlays on all base views. Pixel inspection performed without browser.

Mute reopen fix: regression reproduced session release retaining global MUTE, causing plain TRIG to mute and SHIFT+TRACK to toggle closed. Controller now owns modal lifecycle through explicit entry/exit and session ownership; release/expiry clears modal and preparation, fresh sessions cannot inherit routing, and opening is idempotent. native_reconnect.py fails before fix and passes after, including multi-session and expiry cases. Existing terminal interaction/C++ checks pass. No browser testing.

Machine selection design: simultaneous two/three columns, original sidebar, exact 7px header and 9px item/1px gap grid, active dot/fill, inactive underline and scrollbar. Portable navigation updated; terminal interaction regression and native/WASM geometry checks cover focus changes. No browser testing.

Picker refinement: open on the selected track's assigned machine at final column; YES assigns from every column. Terminal regression covers reopening EFM-SD, preserving SD into TRX, confirmation from root/family/voice, M2K reopen and track-specific selection.

S02 synth batch: all twelve agreed MONO2K synth machines are exposed in M2K with eight source controls, shared note/gate/velocity, locks and preallocated independent instances. Fixed-point oscillator extraction retains pinned provenance. FM+STAT adapter unchanged. Six C++ checks include per-family chunk/instance/release and upstream oscillator comparisons at 0/64/127. Existing trigger/mute/reconnect/picker regressions pass; picker covers all 42 assignments. Mono output, DIGI original bank, hard triggers and upstream reserved VOX controls are documented limits. No browser testing or Seed validation.

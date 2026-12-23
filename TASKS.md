# Remaining work

Milestone: a playable sixteen-track Seed Rev5 instrument with G0B1 panel, qualified 44.1 kHz audio and safe pattern save/reload. Current firmware capabilities and checks: [firmware README](firmware/README.md). Intended behavior and unresolved decisions: [requirements](firmware/requirements.md). Hardware task details remain in [hardware.md](hardware.md).

## Backlog

| ID | Work | Prerequisites / acceptance |
| --- | --- | --- |
| D02 | Reconcile panel/net map | Match artwork, 35-button requirement, nine encoders, pot, LEDs and actual PCB nets; record discrepancies |
| A06 | Portable effects graph | Track SRR/drive, sends, two LFOs and mixer/master DSP are implemented; FX-SETUP shared-parameter editing is implemented; add independent FX/master lengths/rates; qualify buffers, tails and CPU on Seed |
| A08 | Track FX page redesign | Done: layout DRIVE/BIAS/TONE/TYPE + DEL/REV/SRR/BITS and four drive types, chosen by ear ([design](docs/firmware/signal/fx-mod-mixer.md)); they sound on Seed too. Left: cost per track on Seed; adjusting them there needs the encoders |
| X01 | Resonator sound/capacity qualification | Audition the implemented Hortator-style float adapter against the pinned source; measure all models, tails and dense sixteen-track Seed CPU/RAM before hardware acceptance |
| X02 | Custom performance effects | Sixteen punch-in effects are on the Seed, one for each step key while held ([use](firmware/seed/instrument/README.md#punch-in-effects)), checked on the desktop only. Left: judge them by ear on the board, the choice of effects included, and measure their load |
| R01 | Qualify shared-engine sample rate | M02; owner-selected 44.1 kHz engine rate; qualify custom Seed clock/codec configuration; report blockers before changing rate; decision belongs in docs/hardware/memory.md |
| M02 | Daisy audio scaffold | Portable core; one machine in real callback, correct rate/clock and measured cycles/RAM; verify Rev5 WM8731 init, memory and executable/assets/saves partition |
| V01 | Sustained sixteen-voice MCU workload | M02; mixed MD/MONO2K machines, intended filter/drive/FX graph and dense controls; record peak callback load, misses, RAM/stack and memory traffic with settings/source revision. Owner target now 12 tracks; measured 9/16 with every stage on every track, 16/16 voices only ([results, what was tried, open choice](firmware/seed/audio-test/README.md#measured-load--12-december-2026-owners-seed-480-mhz)) |
| P01 | Versioned panel UART protocol | D02 logical IDs; framing/version/length/error handling, held-control release, snapshots and traffic budget |
| P02 | G0B1 diagnostic firmware | P01; build/flash/SWD startup, portable renderer linked; distinguish compile-only evidence from real execution |
| P03 | Controls bring-up | P02 + assembled panel/confirmed pin map; matrix combinations, encoder speed, debounce, pot ADC and no stuck holds |
| P04 | OLED/LED bring-up | P02 + assembled panel/map; actual SOURCE fixtures, orientation/order, timer/DMA LED output and measured scan responsiveness |
| P05 | Panel↔Seed integration | P01/P03/P04 + portable core; real inputs and authoritative display/LED feedback, reconnect recovery; no duplicated musical state |
| A03 | Seed flash save/reload backend | Built and tested on the desktop with power failing at every step ([saving](firmware/seed/instrument/README.md#saving)). Left: check on the board that saving, restarting and cutting power during a save work, and time the silence |
| A07 | Project, bank and preset management | Desktop has project slots, 128 patterns with working/saved/temporary copies, project-wide mutes and the preset library ([storage](firmware/README.md#pattern-storage)). The Seed has these too, plus preset locks and a kit library ([use](firmware/seed/instrument/README.md)), checked on the desktop only. Left: try it on the board; open presets with the DATA encoder once it is fitted |
| A05 | Ringing-tail/lock-only behavior | Owner decision; focused owner-approved examples before changing semantics |
| H01 | Seed carrier audio bring-up/latency | Assembled carrier; qualify selected rate, full duplex, line and headphone loads, headroom/noise, volume/mute and loopback latency |
| H02 | Headphone output (CN3) distortion | Deferred by the owner, 14 December 2026. Owner heard a square-wave-like chopping on CN3 while the line output CN2 sounded right; callback load 18% peak, volume 5. Cause unknown. Check with stereo headphones at low volume first (a mono plug grounds OUTR), then the PAM8908 supply, charge pump and soldering |
| U01 | Stereo USB audio/MIDI | Seed Full Speed USB; close stream directions/rate/format, descriptors, buffers and clock feedback; sustained audio + MIDI/host/Reaper tests; sixteen-channel recording retired |
| U02 | Shared-port firmware updates | Verify ROM DFU via preferred micro-USB link or Daisy extdfu for header USB; large-image QSPI boot/partition and interrupted-update recovery; G0 SWD/bootloader separately |
| V03 | Playable-hardware acceptance | V01/P05/A03/H01; jam checklist, sustained load and owner review; USB acceptance reported separately |

Lengths, speeds and swing are built and tested on the desktop ([use](firmware/seed/instrument/README.md#length-speed-and-swing)); left: try them on the board.

Later sequencing work: microtiming, swing/slide/accent, lock bypass, machine locks, recording knob moves as locks (live recording of hits is on the Seed, checked on the desktop only), custom fill and samples. Resolve the corresponding open requirements before splitting these into tasks.

Choose one bounded task before implementation; settle its open behavior first. Keep checks and limitations with the owning task/circuit instead of appending a running development diary here.

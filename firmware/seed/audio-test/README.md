# Seed bench beat

Standalone bench test: starts at power-up and loops a two-bar electro pattern at
**130 BPM** on five TRX voices (BD, SD, CP, CH, OH) with their default SOURCE
settings from `md-defaults.json`, the default AMP page, and the default shared
delay (dotted-eighth ping-pong) and reverb from `fx_parameters.h`. No panel,
MIDI or transport needed. The pattern, per-track levels and delay/reverb sends
are tables at the top of `audio_test.h`.

AUDIO OUT 1 (left) and AUDIO OUT 2 (right) carry the stereo mix, so CN2 tip/ring
on the carrier. The headphone amplifier (PAM8908, EN on Seed D7) is enabled
300 ms after audio starts, so the headphone jack carries the same mix.

The default filter and resonator pages are exactly transparent (track_fx.cpp
bypasses both at BASE=0 / WIDTH=127, verified bit-identical on desktop), so the
fixture skips TrackFx to save CPU. Delay/reverb use the shared SendBus algorithm
with fixed buffers: the delay lines (176 KB) in SDRAM, the predelay and reverb
lines (44 KB) in DTCM. The engine runs at 44.1 kHz and is linearly
resampled to the standard 48 kHz Seed codec setting; this does not qualify the
production 44.1 kHz clock, fidelity or CPU budget. The Seed runs at 480 MHz
(`seed.Init(true)`) with a 34-frame callback: 34 outputs need ~31.2 engine
frames, so each callback runs at most one 32-frame engine/voice block (at 48
frames about four in ten callbacks ran two, so the peak was ~1.45x the average).

## Requirements

- The Seed runs the **Daisy bootloader, extdfu variant**
  (`dsy_bootloader_v6_4-extdfu-2000ms.bin`, from libDaisy `core/`). On the
  carrier, Seed header pins 36/37 (USB_HS D-/D+) are wired to J2 D-/D+, so the
  bootloader takes uploads through the carrier's USB-C (J1). Install it once
  through the Seed's own micro-USB in ROM DFU (hold BOOT, tap RESET):
  `dfu-util -a 0 -s 0x08000000:leave -D dsy_bootloader_v6_4-extdfu-2000ms.bin -d ,0483:df11`
- `APP_TYPE = BOOT_QSPI` with `bench_qspi.lds`: the TRX tables make the image
  ~600 KB, larger than the 480 KB SRAM app region, so it is stored in QSPI at
  `0x90040000`. Running the voices straight from QSPI starved the audio callback
  (first bench run: constant bit-crushed sound, LED never lit), so the linker
  script moves the per-sample code to ITCM and all TRX tables to AXI/D2 SRAM.
- Private tables in `reference/out` (MDKIT); do not commit them or the binary.
- Until G0 firmware exists, 5V_MAIN needs the temporary 10 kΩ from `3V3_P` to `EFUSE_EN`.

## Build and flash

From `firmware/seed/audio-test` (libDaisy path must not contain spaces):

```sh
ln -sfn "$PWD/../../vendor/libDaisy" /tmp/md-libDaisy
ln -sfn "$PWD/../../vendor/arm-gnu-toolchain-15.3.rel2" /tmp/md-arm-gnu
make clean
make LIBDAISY_DIR=/tmp/md-libDaisy GCC_PATH=/tmp/md-arm-gnu/bin -j4
```

Connect J1 to the computer. The bootloader pulses the Seed LED while it waits
(with no program it pulses, then blinks an error code and repeats). Then:

```sh
make LIBDAISY_DIR=/tmp/md-libDaisy program-dfu
# equivalent: dfu-util -a 0 -s 0x90040000:leave -D build/md_seed_audio_test.bin -d ,0483:df11
```

After the bootloader pulse the Seed LED lights for 1 s (program started), then reports CPU load in a loop: 1.5 s dark,
then N short blinks = peak audio-callback load in tens of percent (10 = overrun).
Steady 100 ms on/off blinking means voice initialization failed.

After each LED report the bench prints a cycle profile over USB serial (CDC) on
J1, e.g. `screen /dev/tty.usbmodem* 115200` on the Mac: callback average and
peak load against its budget, then per track the voice and Amp share of all CPU
time and the worst single 32-frame render, then the shared sends. It does not
wait for a host; lines are dropped while none is connected. Build with
`BENCH_LOG_INTERNAL=1` to print on the Seed's own micro-USB instead.
To reflash,
start `dfu-util -w ...` first, then replug J1: the bootloader listens ~2 s.
Without a replug: write `md-dfu` to the report port (for example
`printf md-dfu > /dev/tty.usbmodem*`) and the bench restarts into the Daisy
bootloader, which waits until a flash arrives. Do not hold BOOT while pressing
RESET: that enters the STM32 ROM DFU, which cannot write QSPI.

## Sixteen-track stress kit (V01 load)

`make LIBDAISY_DIR=/tmp/md-libDaisy BENCH_TRACKS=16 -j4` builds
`build16/md_seed_bench16.bin` (flash it the same way, `-D build16/md_seed_bench16.bin`).
Sixteen voices with default SOURCE settings: TRX BD, SD, CP, CH, OH, CB, CL,
CY, MA, RS, XT, B2, EFM HH and PI BD, SD, MT. All sixteen hit on each
downbeat and each track again once per beat, one sixteenth apart, so every
voice is always sounding. Same Amp, sends and 480 MHz as the beat; the full
per-track chain is on by default (below). Memory: TRX/EFM code in ITCM, PI code
in AXI SRAM, CP/CH tables in D2 and all other voice tables (~2.5 MB) in
SDRAM, copied from QSPI after `seed.Init()`; the shared EFM sine quarter
wave (32 KB, filled at voice init) in DTCM. The serial profile prints one
line per track. The pattern is a load test, not music. It starts with one
track and adds the next after each report while the peak callback load stays
under 80% (`BENCH_RAMP`), because at 100% the audio interrupt starves the
main loop and nothing is printed; the report header shows `N/16 tracks`.
First board run (owner, before the EFM sine table): 13/16 tracks reached,
callback average 88.5% and peak 110.5% at 13 tracks; EFM_HH alone 14.8%,
sends 9.2%, TRX voices 1.7–6.2% each. With the EFM sine table and faster sends
(owner, voice -> Amp -> sends only): 13 tracks at average 72.7% / peak 83.6%,
EFM_HH 3.4%, sends 5.8%.

The sixteen-track build also runs the full per-track chain (`BENCH_CHAIN`,
default on for sixteen tracks): filter swept by its envelope at moderate
resonance, LFO1 (sine) on filter BASE and LFO2 (triangle) on pan every 16
frames, an FX-insert drive cycling through the four types, and resonators on
TRX_CH (modal), TRX_RS (string) and TRX_B2 (chord). Each report line then shows
`mod` (LFO ticks and the 16-frame control updates), `fx` (resonator, filter
coefficients and filter), `ins` (FX insert) and `amp` (Amp plus the mix) per track. The
bench runs TrackFx with its block `process(io,n)` in spans between control
points. TrackFx hot functions (block path, drive-off filter spans, modal
batches) and the inline chain code run from ITCM.

Host regression (desktop, MDKIT tables present), from the repository root:

```sh
R=reference/machines; F=firmware; O=/tmp/seed_beat; mkdir -p $O
for c in $F/src/md_voice_instance.c $F/seed/audio-test/md_voice_registry_beat.c \
         $R/trx/bd/md_trx_bd.c $R/trx/sd/md_trx_sd.c $R/trx/cp/md_trx_cp.c $R/trx/ch/md_trx_ch.c; do
  cc -O2 -I$F/src -I$R/common -c $c -o $O/$(basename $c).o; done
c++ -O2 -std=gnu++17 -I$F/src -I$F/vendor-src/daisysp -I$F/vendor-src/daisysp/Utility -I$R/common \
  $F/tests/seed_audio_test.cpp $F/src/core/engine.cpp $F/src/core/efm_bd.cpp $F/src/core/track_fx.cpp $O/*.o -o $O/test
$O/test
```


Listening build: add `BENCH_LISTEN=1` (with `BENCH_TRACKS=16`). It plays only
BD, SD, CP and CH at a lower master level, with the resonator and FX insert
off, and switches the per-track filter (the stress-kit sweep: envelope and
LFO1 on BASE, moderate resonance, no filter drive) on and off every bar, so
bars 1, 3, 5 … are filtered and 2, 4, 6 … are dry. No ramp.

Build options (all with `BENCH_TRACKS=16`): `BENCH_CHAIN=0` voices, Amp and
sends only; `BENCH_BLOCK=64` renders 64 engine frames per call with a 66-frame
callback (default 32/34); `BENCH_LISTEN=1` listening build (above). The master
is 0.2 in every bench build because the headphone amplifier is on and has no
volume control. **`make clean` does not remove `build16/`**: `rm -rf build16`
before building with different options, or the old defines are silently kept.

### Measured load — 12 December 2026 (owner's Seed, 480 MHz)

| Build (master) | Tracks reached | Avg / peak |
| --- | --- | --- |
| Full chain, block 32 (3225431) | 8/16 | 73.2% / 85–87% |
| Voices only, block 32 (3225431) | 15/16 | 73.5% / 87–92% |
| Voices only, block 64 (47185ea) | 16/16 | 74.8% / 86–90% |
| Full chain, block 64 (47185ea) | 9/16 | 77.7% / 88–93% |
| Full chain, block 64, split profile (ad5256b) | 9/16 | 75.9% / 86–91% |

Per track at ad5256b, block 64 (share of all CPU time): voice 2.1–4.0% for
TRX (CY 4.0%, XT 0.9%), EFM_HH 2.7%, PI_BD 6.4%, PI_SD 7.4%, PI_MT 6.3% (from
the voices-only run); `mod` 0.5%; `fx` 1.9–2.0% (TRX_CH with the modal
resonator 3.9%); `ins` 0.6–2.2% by drive type (HARD/FOLD cheapest, SCRM
dearest); `amp` 0.7–0.8%; sends 5.5% shared. A track that uses no resonator
skips it; a bypassed filter (BASE 0, WIDTH 127) or insert costs almost nothing.

Twelve tracks with every stage on every track would average about 94–98%
(estimate from the per-stage costs, not measured);
the ramp needs the peak under ~80–90%, so roughly 70–75% average. Not reached.
The owner's decision (12 December 2026): stop optimizing here for now; keep
the current filter exactly as it is (A/B by ear later, once the display runs).
Open choice for later: limit how many tracks run the heavy stages at once,
deeper filter work (several tracks computed together), or fewer tracks. The
resonator stays an option used on few tracks; the FX-page drive must stay
economical.

Not measured yet: MONO2K machines, dense parameter locks, RAM/stack headroom.
Not checked by ear: the sound of these bench builds and the headphone jack.

What has been tried, so it is not repeated:
- Done and kept (bit-exact or within the tests' float tolerance): voice
  fixed-point helpers and loop rewrites (PRs 23–27), block TrackFx/insert/Amp
  processing (PRs 20, 21, 26), modal resonator cut to 8 modes (PR 19, owner
  choice), incremental `Amp::controls` (PR 30), insert idle SRR/BITS skip and
  `-fno-math-errno` (PR 33), 64-frame block (PR 31, gains one track; 1.4 ms
  instead of 0.7 ms callback).
- Measured to give little: PR 26 moved the full chain from 74.7% to 73.6% at
  8 tracks, PRs 27 and 30 together only to 73.2%. LFOs are only 0.5% per track, so
  slowing them saves little.
- Postponed: a cheaper/different filter design (changes the sound; the owner
  keeps the current one and will A/B filters by ear later).
- Not needed (owner): very high filter resonance and the filter drive.
- Rejected: doubling inside `md_mpy` (slower).

Flashing without buttons: start `dfu-util -w -a 0 -s 0x90040000:leave -D
build16/md_seed_bench16.bin -d ,0483:df11`, then `printf md-dfu >
/dev/cu.usbmodem*`. "Error during download get_status" after "File downloaded
successfully" is normal. Read the profile at 115200 for about 100 s (the ramp
adds one track per report). Every bench build must keep `md-dfu` and the ramp
limit: an overloaded Seed cannot hear `md-dfu`, and then only a replug helps.
Never press RESET (or BOOT+RESET) while `dfu-util -w` is waiting or writing:
it aborts the flash; a plain USB replug recovers.

## Status — 10 December 2026

Built with the pinned libDaisy (1289a000) and arm-none-eabi GCC 13.2 on Linux:
QSPI 616,932 bytes, SRAM 482,976, D2 145,260, ITCM 27,032, SDRAM 220,648; no errors.
Desktop render checked (39 hits per two-bar loop, peak 0.78, chunk invariant).
First Seed run (all code from QSPI) was CPU-starved: constant bit-crushed
sound, LED never lit. With bench_qspi.lds plus enabling the D2 SRAM clocks in
fast_copy (SystemInit is skipped under the bootloader), owner confirmed clean
playback on the carrier CN2 line out on 11 December 2026. LED load report: peak
up to 80–90% (9 blinks) — little headroom; the per-sample Amp sinf/powf calls in
QSPI-resident libm are the likely next saving.

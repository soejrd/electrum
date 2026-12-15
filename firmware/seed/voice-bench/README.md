# Voice bench

Plays one voice at a time on up to sixteen instances and reports how much of the
audio time its rendering takes, then moves on to the next voice. All thirty MD voices
of `reference/machines/` are in it: TRX BD SD XT CP RS CB CH OH CY MA CL XC B2, EFM BD
SD XT CP RS CB HH CY and PI BD SD MT ML MA RS RC CC HH; then the twelve MONO2K/FM+
voices (31–42, `src/md_voice_mono2k.c`): GND-SIN NOIS PERC, SID-6581, FM+PAR DYN,
SWAV-SAW PUL ENS, DIGI-WAV, VOX-6 and FM+STAT. The instrument and the beat player are
unchanged; this program only checks the voices on the board.

- **Pattern:** 120 BPM; instance *n* hits on sixteenth *n* of every bar, so sixteen
  instances give a hit on every sixteenth. Default knobs from `machines.json`. The
  MONO2K/FM+ voices play note 60 at full velocity with a 4,410-sample gate.
- **Rendering:** the voices alone (no filter, effects, AMP or mixer), 44.1 kHz in
  64-frame blocks, linearly resampled to the 48 kHz codec, both outputs the same,
  scaled by 0.5 / instances. Line out and headphones.
- **Memory:** the instrument's map (`voice_bench.lds`, from `../audio-test/bench16_qspi.lds`):
  TRX and EFM code in ITCM, PI and MONO2K code (and the MONO2K tables) in AXI SRAM, TRX-CP/CH tables in D2 SRAM, all
  other tables in SDRAM. Sixteen 13 KB voice slots in AXI SRAM.

## Use

Load `build/md_voice_bench.bin` like the other Seed programs and open the carrier's
USB-C serial port. Every 8 s it prints one line for the voice it just played (the first
2 s are not counted), then starts the next:

```
voice| PI-RC  x16 avg 23.10% (1.44% each) peak 61.02% hits 48 callback avg 25% peak 63%
```

`avg` is the voice renders' share of the audio time, `each` that share per instance,
`peak` the slowest 64-frame block against its own time; `callback` is the whole audio
callback (libDaisy's load meter).

| Command | Does |
| --- | --- |
| `voice <1-42>` | Keep playing that voice (`list` for the numbers) |
| `count <0-16>` | Instances; 0 is silence |
| `all` | Go back to stepping through every voice |
| `md-dfu` | Restart into the Daisy bootloader for the next upload |

## Build

Built with `MD_VOICE_TRIM=1` by default, the cheaper voices the instrument uses
(`reference/machines/common/md_sleep.h`); add `MD_VOICE_TRIM=0` to time the exact desktop
voices instead.


```sh
make -C firmware/seed/voice-bench LIBDAISY_DIR=/tmp/md-libDaisy GCC_PATH=/tmp/md-arm-gnu/bin -j8
```

Needs the private tables in `reference/out`; do not commit the binary.
Desktop check: `ctest -R voice_bench` (MDKIT) renders every voice through the bench
and compares one instance with the voice rendered straight through.

## Status, 15 December 2026

Built with arm-none-eabi GCC 13.2 and the pinned libDaisy: QSPI 3,853,624 bytes
(47%), SRAM 365,976 (70%), ITCM 56,512 (86%), D2 174,036 (66%), DTCM 32,772,
SDRAM 3,538,820. Desktop test passes for all thirty voices. **Not yet run on the
board**: no load figures yet.

With the twelve MONO2K/FM+ voices added: QSPI 3,938,528 bytes (48%), SRAM 417,760
(80%), ITCM, D2, DTCM and SDRAM unchanged. Desktop tests (`voice_bench`, `m2k_voice`)
pass for all forty-two. Not yet run on the board.

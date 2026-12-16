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

A kit prints `kit| HEAVY   unison   avg … peak …` instead. `avg` is the voice renders' share of the audio time, `each` that share per instance,
`peak` the slowest 64-frame block against its own time; `callback` is the whole audio
callback (libDaisy's load meter).

| Command | Does |
| --- | --- |
| `voice <1-42>` | Keep playing that voice (`list` for the numbers) |
| `count <0-16>` | Instances; 0 is silence |
| `kit <1-2> [spread\|unison\|quarters]` | Sixteen different voices at once (below) |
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

## Board run, 16 December 2026

Measured on the Seed (trimmed voices, sixteen instances, 6 s per voice, stepped with
`voice <n>`). Built with GCC 15.3: QSPI 3,906,172 bytes, SRAM 418,440 (80%), ITCM
57,304 (87%), D2 174,036, DTCM 32,772, SDRAM 3,538,820. Share of the audio time for
all sixteen instances, average / slowest block:

| Voice | x16 avg / peak | Voice | x16 avg / peak | Voice | x16 avg / peak |
| --- | --- | --- | --- | --- | --- |
| TRX-BD | 6.0 / 7.3 | EFM-BD | 18.4 / 23.3 | GND-SIN | 3.7 / 4.1 |
| TRX-SD | 7.8 / 9.6 | EFM-SD | 10.0 / 11.7 | GND-NOIS | 4.5 / 4.9 |
| TRX-XT | 4.5 / 5.5 | EFM-XT | 6.5 / 8.5 | GND-PERC | 3.9 / 4.2 |
| TRX-CP | 8.3 / 9.9 | EFM-CP | 5.9 / 7.1 | SID-6581 | 3.5 / 3.8 |
| TRX-RS | 5.9 / 8.0 | EFM-RS | 11.6 / 13.9 | FM+PAR | 4.1 / 4.5 |
| TRX-CB | 5.3 / 6.9 | EFM-CB | 12.1 / 13.5 | FM+DYN | 3.4 / 3.7 |
| TRX-CH | 7.2 / 9.1 | EFM-HH | 9.2 / 10.6 | SWAV-SAW | 5.0 / 5.5 |
| TRX-OH | 14.3 / 15.3 | EFM-CY | 27.3 / 30.9 | SWAV-PUL | 4.5 / 4.9 |
| TRX-CY | 20.4 / 23.6 | PI-BD | 31.8 / 36.3 | SWAV-ENS | 5.5 / 6.0 |
| TRX-MA | 6.9 / 7.7 | PI-SD | 19.6 / 26.3 | DIGI-WAV | 3.5 / 3.8 |
| TRX-CL | 3.8 / 4.9 | PI-MT | 19.9 / 24.2 | VOX-6 | 5.0 / 5.4 |
| TRX-XC | 4.5 / 5.5 | PI-ML | 38.6 / 40.6 | FM+STAT | 3.7 / 4.0 |
| TRX-B2 | 14.9 / 16.1 | PI-MA | 6.7 / 8.2 | | |
| | | PI-RS | 23.5 / 27.2 | | |
| | | PI-RC | 37.4 / 42.8 | | |
| | | PI-CC | 29.5 / 39.6 | | |
| | | PI-HH | **96.4 / 102.5** | | |

PI-HH overruns at sixteen instances (callback peak 105%) and starves the main loop,
which stops `all` from stepping on; eight PI-HH take 48.2 / 52.4. Every other voice
fits sixteen times. The audio-callback load matched the voice share within 1–2 points.

Later the same day, after the changes below (same sweep, x16 avg / peak, before → after):
PI-HH 96.4 / 102.5 → 19.3 / 26.7, PI-ML 38.6 / 40.6 → 18.3 / 20.9, PI-RC 37.4 / 42.8 →
23.9 / 28.4, PI-CC 29.5 / 39.6 → 19.7 / 27.5, EFM-CY 27.3 / 30.9 → 20.0 / 22.7; all
other voices unchanged. Heaviest now: PI-BD 32.0 / 36.2. QSPI 3,902,788 bytes, SRAM
415,400, ITCM 56,944.

- Trimmed, PI-HH freezes while open and wakes for its close (with CLOS high the ring
  took hours to close, so it never slept); PI-ML freezes as soon as its amplitude is
  spent, with its modes cleared. `voice_trim` passes; exact desktop builds unchanged.
- The PI metal stages (delay pages, filters, excitation, amplitude, coupling) and the
  EFM-CY operator and resonator loops keep their accumulators 8 bits higher and read
  the delay pages directly: bit-identical to the previous code, and with every voice
  kept awake, 4.3 → 3.4% per metal voice and 4.7 → 3.7% per EFM-CY.
- Running the PI drum modes and smoothers in pairs gave nothing on the board and was
  dropped.

Always-awake cost per instance (`MD_VOICE_SLEEP=0`, four instances): EFM-CY 3.7%,
PI-RS 3.9, PI-SD 3.5, PI metal 3.4, EFM-BD 3.2, PI-MT 3.2, PI-BD 2.9, PI-ML 2.4, the
TRX and other EFM voices 0.8–2.7.

## Kits on the board, 16 December 2026

`kit 1` (HEAVY) is the sixteen costliest voices: PI RS, SD, RC, CC, HH, MT, BD, ML,
EFM CY, BD, RS, CB, SD and TRX CY, B2, OH. `kit 2` (TYPICAL) is sixteen ordinary MD
voices: TRX BD, SD, CP, CH, OH, CY, RS, CB, EFM BD, SD, HH, XT and PI BD, SD, MA, RC.
Default knobs, 120 BPM, voices only (no filter, effects, AMP or mixer). Hits: `spread`
one voice per sixteenth, `unison` all sixteen together once a bar, `quarters` all
sixteen together on every quarter note. Two 6 s windows each, voice share of the audio
time:

| Kit | spread avg / peak | unison avg / peak | quarters avg / peak |
| --- | --- | --- | --- |
| HEAVY | 20.7 / 34.6 | 20.8 / 61.7 | 49.2 / 62.3 |
| TYPICAL | 13.4 / 21.4 | 13.5 / 44.0 | 30.8 / 43.9 |

The peak of sixteen voices starting together is about the sum of their awake costs;
sleeping only lowers the average. For the whole instrument add the track chain
measured in [panel-beat](../panel-beat/README.md) (filter, insert, AMP and mix, about
3 points a track with effects) and the shared sends and master (about 10).

### Second trim, 16 December 2026

Trimmed builds now also run EFM-BD in single precision (its feedback FM is chaotic at
some knobs: hits stay within the spread the exact voice shows when its start phase moves
by 1e-12), leave out PI-BD's six upper modes and PI-SD's modes 6 and 7 (together 40 dB
below the hit), and keep the PI mode coefficients while their inputs hold (the pitch
sweep after a hit retunes in steps under a cent; PI-ML keeps exact tuning). Sixteen
instances, avg / peak: EFM-BD 18.4 / 23.3 → 8.9 / 10.7, PI-BD 32.0 / 36.2 → 22.6 / 26.0,
PI-SD 19.6 / 26.3 → 17.2 / 24.5, PI-MT 19.9 / 24.2 → 18.6 / 22.8, PI-ML 18.3 / 20.9 →
16.7 / 19.2, PI-RS 23.5 / 27.2 → 21.7 / 25.4. HEAVY unison peak 61.7 → 57.7, quarters
62.3 → 58.7; TYPICAL unison 44.0 → 41.4.

Tried and dropped: the PI mode bank in single precision (slower on the board than the
integer form: PI-BD 32 → 45 at sixteen instances), and the PI ROM page in DTCM and D2
SRAM instead of SDRAM (under 1 point).

### Metal voices and EFM-CY, 16 December 2026 (not yet measured on the board)

- The PI metal filter (`metal_filter`, three per block in HH, CC and RC) regroups its
  sums: the two k1 products between snapshots as one, and the equal k2/k4 taps as one
  product. Bit-identical in every build; six multiplies a sample become four.
- Trimmed, EFM-CY runs its operator phase and feedback as 32-bit words and rounds
  its products half up without the tie fix-up: within 0.01 dB (`voice_trim`), about
  72 dB SNR against the exact voice. The operator loop goes from 46–53 to 42
  instructions on the M7.
- Then, by the owner's choice, trims that change the sound: trimmed EFM-CY runs three
  of its four operators (the 691 partial is left out, the mix rescaled to the same
  power), a quarter less operator work; the trimmed PI metals skip the first body
  filter and scale the excitation by a fixed gain per voice instead, a third less
  filtering. `voice_trim` only guards these against breakage (EFM-CY within 1.5 dB;
  metals within 6 dB, bands within 16 dB).


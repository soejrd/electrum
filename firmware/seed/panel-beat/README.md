# Panel beats

The first program that uses both chips: the panel selects one of 22 beats
and the Seed plays up to 16 voices with the shared delay and reverb.
Replaces the [flasher](../g0-flasher/README.md) on the Seed and carries all its commands,
so later panel updates need no other Seed program.

- **Beats:** [`beats.h`](../../g0/common/beats.h), shared by both chips: one bar of
  sixteenths per drum, tempo and swing. Sources and AMP use the default settings;
  levels and sends are tables in `beat_player.h`.
- **Panel to Seed:** text line `!<beat> <volume> <bpm>`, beat 0 is stop. Sent on each change
  and every 0.5 s, so either chip can restart. The Seed stops after 4 s without one.
- **Seed to panel:** one byte `0x80 + step` as each step sounds. Lights and screen follow it;
  without it they run on the panel's own clock and the screen says NO SOUND.
- This is a bench link, not the final panel protocol.
- Output: line out and headphones. The volume knob is not fitted, so volume (0-10) is on the
  Beats screen. Changing beat while playing keeps the place in the bar.

## Beat selection

On **Beats**, SW42 switches between the original 16 TRX patterns and **Kits**.
Switching banks keeps playback going. Press the active step again to stop.
Up/down adjusts volume and left/right adjusts tempo in both banks.

| Kits step | USB command | Pattern | Voices |
| --- | --- | --- | --- |
| 1 | `play 17` | EFM Pulse, 128 BPM | EFM BD, SD, HH and XT |
| 2 | `play 18` | PI Groove, 112 BPM | PI BD, SD, MA and MT |
| 3 | `play 19` | Stress 16, 130 BPM | Both kits plus eight TRX voices |
| 4 | `play 20` | EFM FX, 128 BPM | Same pattern as step 1 with effects |
| 5 | `play 21` | PI FX, 112 BPM | Same pattern as step 2 with effects |
| 6 | `play 22` | FX Eight, 126 BPM | Four EFM, PI MA and MT, TRX XT and CL |

Stress 16 triggers all 16 voices together on the downbeat. Its gain is
scaled to 32% of the selected level. Each active voice runs every block
with AMP, shared delay and reverb. The full instrument insert chain is
outside this test. The Seed renders 64 frames at 44.1 kHz per refill with
a 68-frame codec callback. Serial reports restart on pattern changes.

### Effects bank

Steps 4–6 run two LFOs per voice, sweeping filter base and stereo pan.
The track path runs resonator (modal on EFM XT, string on PI MT), envelope
filter, sample-rate and bit reduction on percussion, drive, tone, AMP and
stereo sends. The master uses the instrument's 0.2 mix scale, drive and
parallel compression. These patterns are quieter than steps 1–3. Turn the
level down before switching back. They use fixed presets.

Eight effect slots are initialized at startup. FX Eight reuses the PI BD
and SD slots for TRX XT and CL. A new owner starts processing at its first
note. Tracks shared between consecutive FX patterns keep their histories.
Control updates stay on 16-frame boundaries and triggers split the spans.
Pan uses cached equal-power coefficients. Inserts, AMP and master drive run
over larger blocks. The codec callback interval is 1.42 ms. The desktop
test compares 64-, 32- and 23-frame renders for all three FX kits.
Some drive curves differ from the first FX presets to reduce CPU cost.
The original 19 beats bypass this extra processing.

### Seed measurements, 14 December 2026

Peak is the highest reported percentage of the audio deadline in the
sampled windows. Reduction is relative to the first FX build. The patterns
match, but drive curves and callback sizes changed between builds.

| Kit | First peak | Final peak | Peak reduction | Final average |
|---|---:|---:|---:|---:|
| EFM FX | 76% | 54% | 29% | 41–42% |
| PI FX | 83% | 68% | 18% | 47–49% |
| FX Eight | 99% | 96% | 3% | 76% |

FX Eight peaked at 96% on cold start, 86% in the next window, 90% from
PI FX and 92% from Stress 16. Stress 16 itself averaged 78% and peaked
at 89%. These short USB measurements do not guarantee glitch-free output.
One startup log line was garbled. Display reports showed zero bus errors.

## Build and update both chips

```sh
make -C firmware/g0/diagnosis GCC_PATH=/tmp/md-arm-gnu/bin   # embedded panel image
cd firmware/seed/panel-beat
make LIBDAISY_DIR=/tmp/md-libDaisy GCC_PATH=/tmp/md-arm-gnu/bin -j4
```

Load `build/md_panel_beat.bin` like the [bench](../audio-test/README.md), then send `boot` and
`flash` when the panel image changed. Extra commands: `play <1-22>` and `stop`. Memory map:
the bench's `bench16_qspi.lds`, adapted by the Makefile. `main.cpp` must copy **three**
regions before use: ITCM code, D2 tables (clap and hats) and SDRAM tables. Needs the private
tables in `reference/out`; do not commit the binary.

Desktop check: `ctest -R panel_beat` (MDKIT). `panel_beat_test <folder>` also writes each beat
as a WAV.

## Seed measurements, 13 December 2026

Ten-second USB reports on the carrier with the 64-frame engine block.
Headroom is 100% minus the highest observed callback load.

| Beat | Reports | Average | Peak | Headroom |
| --- | ---: | ---: | ---: | ---: |
| ELECTRO | 2 | 47–48% | 52% | 48% |
| EFM PULSE | 2 | 22% | 27% | 73% |
| PI GROOVE | 2 | 27–28% | 32–34% | 66% |
| STRESS 16 | 4 | 78% | 90–92% | 8% |

The G0 verified the image and loaded settings. Screen 7 reported 198–199
frames per ten seconds and zero display bus errors during the new patterns.
Tests used USB beat selection. Physical switch behavior and audio quality
still need checking by hand and ear.

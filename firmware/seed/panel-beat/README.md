# Panel beats

The first program that uses both chips: the panel selects one of 19 beats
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

Stress 16 triggers all 16 voices together on the downbeat. Its gain is
scaled to 32% of the selected level. Each active voice runs every block
with AMP, shared delay and reverb. The full instrument insert chain is
outside this test. The Seed renders 64 frames at 44.1 kHz per refill with
a 66-frame codec callback. Serial reports restart on pattern changes.

## Build and update both chips

```sh
make -C firmware/g0/diagnosis GCC_PATH=/tmp/md-arm-gnu/bin   # embedded panel image
cd firmware/seed/panel-beat
make LIBDAISY_DIR=/tmp/md-libDaisy GCC_PATH=/tmp/md-arm-gnu/bin -j4
```

Load `build/md_panel_beat.bin` like the [bench](../audio-test/README.md), then send `boot` and
`flash` when the panel image changed. Extra commands: `play <1-19>` and `stop`. Memory map:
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

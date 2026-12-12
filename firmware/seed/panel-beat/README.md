# Panel beats

The first program that uses both chips: the panel's step buttons start one of sixteen
beats and the Seed plays it on eleven TRX voices with the shared delay and reverb.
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

```sh
make -C firmware/g0/diagnosis GCC_PATH=/tmp/md-arm-gnu/bin   # embedded panel image
cd firmware/seed/panel-beat
make LIBDAISY_DIR=/tmp/md-libDaisy GCC_PATH=/tmp/md-arm-gnu/bin -j4
```

Load `build/md_panel_beat.bin` like the [bench](../audio-test/README.md), then send `boot` and
`flash` when the panel image changed. Extra commands: `play <1-16>` and `stop`. Memory map:
the bench's `bench16_qspi.lds`, adapted by the Makefile. `main.cpp` must copy **three**
regions before use: ITCM code, D2 tables (clap and hats) and SDRAM tables. Needs the private
tables in `reference/out`; do not commit the binary.

Desktop check: `ctest -R panel_beat` (MDKIT). `panel_beat_test <folder>` also writes each beat
as a WAV.

**Status, 12 December 2026:** runs on the owner's board. All sixteen beats start from the
buttons; audio load 55-57% average, 60-66% peak. HOUSE played 20 s with the expected hit
count. Image 976 KB. The mix was balanced from measured levels, not by ear.

# Instrument on the board

Program beats with the panel buttons and play them from the Seed. Encoders and the
volume pot are not fitted yet, so the arrows do tempo and volume.

- The **Seed** keeps the patterns, runs the emulator's own button rules
  (`src/core/controller.h`) and plays through the optimized player of
  [panel-beat](../panel-beat/README.md). `session.*` joins these and is tested on the
  desktop; `main.cpp` is the hardware side.
- The **panel** ([g0/instrument](../../g0/instrument/README.md)) reports held buttons and
  draws the screen and lights the Seed asks for (`g0/common/link.h`).

## Use

| Buttons | Does |
| --- | --- |
| PLAY / STOP | Start from step one / stop |
| RECORD | Step editing on or off; tap steps to set or clear them |
| Steps, not in RECORD | Choose a track. In RECORD: TRACK + step |
| PATTERN + step | Choose a pattern; while playing it changes at step one |
| PATTERN + LEFT / RIGHT | Bank A: the sixteen TRX beats, to edit / bank B: sixteen empty patterns |
| SHIFT + PLAY | Clear the pattern, or in RECORD the track; again brings it back |
| SHIFT + step, SHIFT + TRACK | Mute a track / mute window (TRACK twice: global or pattern mutes) |
| LEFT / RIGHT, UP / DOWN | Tempo, volume; hold to repeat |
| PERFORM | Accent window |
| SHIFT + YES / NO | Keep the pattern as it is now / go back to that |
| SYNTH, TRIGGER, FILTER, FX, MOD | Look at the pages |

Tracks: TRX BD SD CP CH OH CB CL MA RS CY XT, EFM BD SD HH XT, PI MT.

**Not there yet:** choosing sounds, editing sounds and effects, locks, conditions and
retriggers, SETTING and saving. Sounds, levels and sends are fixed, so the pages show
defaults that do not all match what sounds. **Patterns are lost without power.**

## Build and load

```sh
make -C firmware/g0/instrument GCC_PATH=/tmp/md-arm-gnu/bin
make -C firmware/seed/instrument LIBDAISY_DIR=/tmp/md-libDaisy GCC_PATH=/tmp/md-arm-gnu/bin -j8
```

Load `build/md_instrument.bin` like the other Seed programs, then send `boot` and `flash`
to load the panel ([loader](../g0-flasher/README.md)). To go back to the beat player, do
the same with panel-beat. From the computer, `tap|down|up <SW>` press buttons and `state`
prints the pattern, page and lights. While the panel chip is in its loader, send it nothing
else: stray bytes can hang it until the power is cycled.

## Status, 14 December 2026

Desktop (`tests/instrument_panel_test.cpp`): programs, plays, mutes, clears and switches
patterns through button presses and draws every page. Board: both programs run.
Commands from the computer programmed a kick, snare and hat in an empty pattern (the
expected 14 hits per bar), changed pattern and stopped; load 12-16% average, 20% peak, no
damaged packets or display bus errors. The panel can be updated again from this program.
Not yet confirmed: presses by hand, and the picture, light colours and sound.

# Instrument on the board

Program beats with the panel buttons and play them from the Seed. Encoders and the
volume pot are not fitted yet, so the arrows do tempo and volume.

- The **Seed** keeps the patterns, runs the emulator's own button rules
  (`src/core/controller.h`) and plays through the optimized player of
  [panel-beat](../panel-beat/README.md). `session.*` joins these and is tested on the
  desktop; `main.cpp` is the hardware side.
- `store.*` keeps projects in the Seed's flash; `flash_writer.h` does the writing.
- The **panel** ([g0/instrument](../../g0/instrument/README.md)) reports held buttons and
  draws the screen and lights the Seed asks for (`g0/common/link.h`).

## Use

| Buttons | Does |
| --- | --- |
| PLAY / STOP | Start from step one / stop |
| RECORD | Step editing on or off; tap steps to set or clear them |
| Steps, not in RECORD | Choose a track. In RECORD: TRACK + step |
| PATTERN + step | Choose a pattern; while playing it changes at step one |
| PATTERN + LEFT / RIGHT | Bank A to H. A new project has the sixteen TRX beats in bank A, the rest is empty |
| SHIFT + PATTERN | The same without holding: steps 9 to 16 choose the bank, then a step the pattern |
| SHIFT + PLAY | Clear the pattern, or in RECORD the track; again brings it back |
| SHIFT + step, SHIFT + TRACK | Mute a track / mute window (TRACK twice: global or pattern mutes) |
| LEFT / RIGHT, UP / DOWN | Tempo, volume; hold to repeat |
| PERFORM | Accent window |
| SHIFT + SETTING | **Save the project.** Everything not saved is lost without power |
| SETTING, PROJECT | Save as, load, new, rename, write protect and delete projects |
| SHIFT + YES / NO | Keep the pattern for now, without saving / go back to that, or else to the saved one |
| SYNTH, TRIGGER, FILTER, FX, MOD | Look at the pages |

Tracks: TRX BD SD CP CH OH CB CL MA RS CY XT, EFM BD SD HH XT, PI MT.

**Not there yet:** choosing sounds, editing sounds and effects, locks, conditions and
retriggers, and presets. Sounds, levels and sends are fixed, so the pages show
defaults that do not all match what sounds.

## Saving

The last 3 MB of the Seed's 8 MB flash hold up to 128 projects of 128 patterns, as far as they fit: 768 sectors
of 4 KB, one for each different pattern and one for each project. The layout and what happens when power fails are
described in `store.h`. The program ends below 0x90500000 (the linker checks this), so loading new firmware leaves
the projects alone.

- The sound fades out and the pattern stands still while saving, then goes on. By the chip's typical figures this is
  about a tenth of a second for one changed pattern, and one to two seconds for the first save of a project, which
  also stores the sixteen beats.
- Losing power during a save leaves the project as it was before.
- The board starts with the project that was saved or loaded last. Loading stops playback and writes one sector.
- SETTINGS > PATTERN saves or reloads one pattern. KIT has nothing to do yet, because the sounds are fixed.

## Build and load

```sh
firmware/scripts/flash-board.py
```

This builds both programs, loads the Seed and then the panel, over USB-C. `--no-build` and
`--panel` do less. By hand: load `build/md_instrument.bin` like the other Seed programs, then
send `boot`, wait ten seconds and send `flash` ([loader](../g0-flasher/README.md)). To go back
to the beat player, do the same with panel-beat. From the computer, `tap|down|up <SW>` press buttons and `state`
prints the pattern, page and lights. While the panel chip is in its loader, send it nothing
else: stray bytes can hang it until the power is cycled.

## Status

22 December 2026: projects and saving pass on the desktop (`tests/project_store_test.cpp` on a pretend chip, with
power failing at every step, and `tests/instrument_panel_test.cpp`), and the program builds. **Saving, the flash
driver and the timings above have not run on a board yet.** The rest of this section is from 14 December 2026.

Desktop (`tests/instrument_panel_test.cpp`): programs, plays, mutes, clears and switches
patterns through button presses and draws every page. Board: both programs run.
Commands from the computer programmed a kick, snare and hat in an empty pattern (the
expected 14 hits per bar), changed pattern and stopped; load 12-16% average, 20% peak, no
damaged packets or display bus errors. The panel can be updated again from this program.
Not yet confirmed: presses by hand, and the picture, light colours and sound.

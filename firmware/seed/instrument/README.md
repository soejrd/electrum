# Instrument on the board

Program beats with the panel buttons and play them from the Seed. Encoders and the
volume pot are not fitted yet, so the arrows do tempo and volume.

- The **Seed** keeps the patterns, runs the emulator's own button rules
  (`src/core/controller.h`) and plays them through `player.h`: any of the 59 machines on each
  track, then the default AMP page and the shared delay and reverb. `session.*` joins these and
  is tested on the desktop; `main.cpp` is the hardware side.
- `voice_pool.h` holds the voices of the pattern that plays and of the queued one. The main loop
  builds a voice before the audio callback sees it. `machine_mix.h` has the fixed level and sends
  of each machine. `instrument.lds` says which code and tables go to which memory.
- `sounds.h` has the bytes of a preset and a kit, and the project's pool of preset-lock sounds.
- `store.*` keeps projects and both libraries in the Seed's flash; `flash_writer.h` does the writing.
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
| SYNTH + YES | **Presets** (until the DATA encoder is fitted). YES loads one on the track, SHIFT + YES saves this track's sound, SHIFT + NO deletes, LEFT / RIGHT jump five |
| Hold a step in RECORD, SYNTH + YES | **Preset lock**: YES gives that step the preset, SHIFT + NO takes it away. The title says which step; press another step to choose that one |
| PATTERN + YES | **Kits**: the same list for all sixteen tracks. TRX and 808 are always there |
| Hold FX, UP / DOWN | **DRIVE** of the track, until the encoders are fitted; hold to go faster. With a step held in RECORD it is a lock on that step |
| Hold FX, LEFT / RIGHT | **TYPE**: OVER, RAT, FUZZ, FOLD |
| LEFT / RIGHT, UP / DOWN | Tempo, volume; hold to repeat |
| PERFORM | Accent window |
| SHIFT + SETTING | **Save the project.** Everything not saved is lost without power |
| SETTING, PROJECT | Save as, load, new, rename, write protect and delete projects |
| SHIFT + YES / NO | Keep the pattern for now, without saving / go back to that, or else to the saved one |
| SHIFT + SYNTH | **Choose a machine** for the track: arrows, then YES. SHIFT + YES sorts by sound or by engine; NO goes back |
| SYNTH, TRIGGER, FILTER, FX, MOD | Look at the pages |

A new pattern has these machines: TRX BD SD CP CH OH CB CL MA RS CY XT, EFM BD SD HH XT, PI MT.
Each pattern keeps its own. A machine starts with its default SOURCE settings. When a pattern
change brings another machine to a track, the old sound fades out in 1.5 ms at step one.

**Not there yet:** editing sounds and effects other than DRIVE and TYPE (this needs the encoders), other parameter locks,
conditions and retriggers. The player follows the SOURCE page and SRR, BITS, DRIVE,
BIAS, TONE and TYPE of the FX page, with their locks; levels, sends and all other pages are fixed, so those pages show defaults that do not all match what sounds.

## Presets, preset locks and kits

- A preset is a machine with its SYNTH, FILTER, RESONATOR, AMP, FX and LFO pages. A kit is that for sixteen tracks, plus
  the mixer and master pages. Only the machine, its SOURCE settings and the drive, rate and bits of its FX page
  sound so far; the rest is kept for later.
- Loading either keeps the steps. The library holds 2048 presets and 128 kits, shared by all projects, and is written
  at once, so the sound stops briefly. What a pattern loaded is its own copy.
- A preset lock copies the preset into the project's pool, and changing or deleting the preset later does not reach it.
  The pool is not shown and forgets sounds that no step uses. A pattern can lock sixteen different presets.
- A lock on an empty step also sets the step. Clearing the step takes the lock away. SOURCE locks of that step go
  on top of the preset. The locked sound rings on until the track's next hit.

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
- SETTINGS > PATTERN saves or reloads one pattern. KIT does only its machines and sounds, SEQUENCE only its steps.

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
driver and the timings above have not run on a board yet.**

Also 22 December 2026, desktop only: presets, preset locks and kits work through the buttons and survive a restart and
power failing at every step of a library save. All 59 machines, the 808 voices included, can be chosen and sound, and the
sixteen usual voices are sample for sample what the beat player of panel-beat gives. The program fits with 97% of SRAM,
99% of ITCM and 82% of its flash space in use. **The processor load of the added machines on the board is not measured.**
The drive types cost nothing while DRIVE is 0; their load is not measured either. The report every ten seconds over USB (`audio| avg … peak …`) shows it. The 808 code runs from ITCM; EFM CP RS CB CY,
TRX B2 XC, PI and M2K run from AXI SRAM. The rest of this section is from 14 December 2026, with the earlier player.

Desktop (`tests/instrument_panel_test.cpp`): programs, plays, mutes, clears and switches
patterns through button presses and draws every page. Board: both programs run.
Commands from the computer programmed a kick, snare and hat in an empty pattern (the
expected 14 hits per bar), changed pattern and stopped; load 12-16% average, 20% peak, no
damaged packets or display bus errors. The panel can be updated again from this program.
Not yet confirmed: presses by hand, and the picture, light colours and sound.

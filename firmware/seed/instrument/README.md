# Instrument on the board

Program beats with the panel buttons and play them from the Seed. All nine encoders and the
volume pot are fitted since 29 December 2026.

- The **Seed** keeps the patterns, runs the emulator's own button rules
  (`src/core/controller.h`) and plays them through `player.h`: any of the 59 machines on each
  track through all its pages, then the shared delay and reverb and the master. `session.*` joins these and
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
| Hold RECORD, PLAY | **LIVE RECORDING** ([below](#live-recording)); PLAY again while RECORD is held switches quantize |
| SHIFT + FILL | **PAGE SETUP**, then **TEMPO** with SWING, then closed ([below](#length-speed-and-swing)) |
| FILL, in RECORD | **PAGE**: the next sixteen steps of a pattern longer than sixteen. The four small lights and the top right of the screen (`2:4`) show the page |
| Steps, not in RECORD | Choose a track. In RECORD: TRACK + step |
| PATTERN + step | Choose a pattern; while playing it changes at the end of the pattern, or as CHANGE says |
| PATTERN + LEFT / RIGHT | Bank A to H. A new project has the sixteen TRX beats in bank A, the rest is empty |
| SHIFT + PATTERN | The same without holding: steps 9 to 16 choose the bank, then a step the pattern |
| SHIFT + PLAY | Clear the pattern, or in RECORD the track; again brings it back |
| SHIFT + step, SHIFT + TRACK | Mute a track / mute window (TRACK twice: global or pattern mutes) |
| SYNTH + YES | **Presets** (until the DATA encoder is fitted). YES loads one on the track, SHIFT + YES saves this track's sound, SHIFT + NO deletes, LEFT / RIGHT jump five |
| Hold a step in RECORD, SYNTH + YES | **Preset lock**: YES gives that step the preset, SHIFT + NO takes it away. The title says which step; press another step to choose that one |
| PATTERN + YES | **Kits**: the same list for all sixteen tracks. TRX and 808 are always there |
| SHIFT + LEFT / RIGHT, UP / DOWN | On any page: **choose a value, and turn it**, as its encoder would. With steps held in RECORD (press the step first) it is a lock on them |
| FILL | Held, not in RECORD: steps with the condition FILL play, those with NFILL do not |
| Hold FX, UP / DOWN | **DRIVE** of the track, until the encoders are fitted; hold to go faster. With a step held in RECORD it is a lock on that step |
| Hold FX, LEFT / RIGHT | **TYPE**: OVER, RAT, FUZZ, FOLD |
| LEFT / RIGHT, UP / DOWN | Tempo, volume; hold to repeat |
| Volume pot | Volume, without steps; fully left is silent. After the arrows it takes over again once it turns |
| PERFORM | **PUNCH IN**: each step key is an effect for as long as it is held ([below](#punch-in-effects)) |
| SHIFT + PERFORM | Accent window, then slide window, then closed |
| SHIFT + SETTING | **Save the project.** Everything not saved is lost without power |
| SETTING, PROJECT | Save as, load, new, rename, write protect and delete projects |
| SHIFT + YES / NO | Keep the pattern for now, without saving / go back to that, or else to the saved one |
| SHIFT + SYNTH | **Choose a machine** for the track: arrows, then YES. SHIFT + YES sorts by sound or by engine; NO goes back |
| SYNTH, TRIGGER, FILTER, FX, MOD | Look at the pages |

A new pattern has these machines: TRX BD SD CP CH OH CB CL MA RS CY XT, EFM BD SD HH XT, PI MT.
Each pattern keeps its own. A machine starts with its default SOURCE settings. When a pattern
change brings another machine to a track, the old sound fades out in 1.5 ms at step one.

Every page sounds, on the track and as locks: SOURCE, TRIGGER, FILTER, RESONATOR, AMP, FX, both LFOs, the mixer level, and for all
tracks together MASTER, COMPRESSOR, DELAY and REVERB. The page buttons show them, SHIFT with the arrows changes them, and a page
button + NO takes the saved page back. SLIDE is not there yet. Each machine still has a fixed level and some fixed delay and reverb of
its own (`machine_mix.h`); LEVEL scales these, and DEL and REV add to them.

**When a pattern asks too much** of the processor, the player leaves out filters and resonators, from track 16 down, and after
those whole tracks, so that the buttons and the clock go on working. The screen says CPU FULL when it starts. They come back
one at a time when there is room. A stage at its neutral setting takes no time.

## Length, speed and swing

Up to 64 steps, after the Digitone II (manual 10.11 and 7.5). Both windows also work without encoders. LEFT / RIGHT choose a
field, UP / DOWN change it and repeat while held; YES or NO closes.

- **PAGE SETUP**, for the whole pattern: LENGTH 1 to 64 and SPEED 1/8, 1/4, 1/2, 3/4, 1, 3/2 or 2 times the tempo. FILL goes to
  16, 32, 48, 64 and back to 16. A step key sets the end within the last page. SHIFT with UP / DOWN goes by eight steps.
- A pattern that grows gets a copy of what it had on each new page that is still empty. Making it shorter keeps the steps
  behind the end for later.
- SHIFT + YES changes to **PER TRACK** and back. The tracks start with the pattern's length and speed. SHIFT or TRACK with a
  step key chooses the track. RESET says after how many steps all tracks start again together (INF: never), and CHANGE after how
  many steps a chosen pattern may take over (OFF: at RESET). With RESET at INF and CHANGE OFF another pattern waits for good, as on the Digitone.
- **TEMPO**: BPM and SWING, 50 to 80%. SHIFT with UP / DOWN goes by ten, for swing by five.
- Differences from the Digitone II: 64 steps instead of 128, and this keyboard has no PAGE or TEMPO key, so FILL does both.

## Conditions and retriggers

The TRIGGER page works for the track and as locks on steps: ROOT, VEL, LEN, COND / RTRG, RATE, MICR, GATE.

- COND: ALL, a chance (P75 P50 P25 P12), a turn of the loop (1:2 to 4:4), FILL, NFILL, 1ST, N1ST. The loop is that of the track.
  A chance is taken once for a step with all its retriggers. PRE, NEI and LST of the Digitone are not there.
- RTRG 1 to 8 hits with RATE between them play once GATE is not at its first setting. A track keeps up to eight steps'
  retriggers going; with more the oldest stops. When another pattern takes over they all stop.
- MICR moves a step up to half a step earlier or later. A step that is earlier than the first one of a pattern plays on time the first time.

## Live recording

After the Digitone II (manual 10.4). Hold RECORD and press PLAY; RECORD flashes. The step keys now play the tracks, with the
track's own VEL, ROOT and LEN, and each hit is written on the nearest step.

- A hit keeps its exact timing, to 1/128 of a step, as the MICR lock of its step. It is timed where it sounds, so a take plays
  back as it was heard. Press PLAY once more while RECORD is held for **QUANTIZE ON**: hits then go exactly on the step. It is
  off again after a restart.
- A take adds to what is there. A step that already has a hit keeps it, with its timing and locks.
- NO held with one or more step keys erases those tracks as the pattern passes.
- TRACK + step still selects and SHIFT + step mutes. PLAY leaves and the pattern goes on, RECORD goes to step editing, STOP stops.
- Turning a value changes the track as usual. Recording such moves as locks waits for the encoders.

## Punch-in effects

PERFORM opens the window, and PERFORM, YES, NO or a page button closes it. The pattern goes on underneath, so letting go lands on
the beat where it would have been. Nothing is stored. Several keys can be held together.

| Step | Name | While held |
| --- | --- | --- |
| 1 to 4 | RPT 8, 16, 32, 3 | Repeats the last 1/8, 1/16, 1/32 or 1/16 triplet of the mix, from the grid. Another of these four cuts the same sound shorter or longer |
| 5 | REV | The mix backwards, from where you press |
| 6 | TAPE | Slows down to silence within a beat |
| 7, 8 | LOW, HIGH | Low-pass to 400 Hz, high-pass to 1.3 kHz, gliding in and out |
| 9 | OCT- | Every machine an octave lower and twice as long |
| 10 | OCT+ | The mix an octave higher, about 20 ms late |
| 11, 12 | DEC-, DEC+ | Short plucks; longer decays from the next hit on |
| 13, 14 | STUT 8, 16 | Strikes the hits that sounded last again, in 1/8 or 1/16. The pattern waits |
| 15 | ARP | The same hits one at a time in 1/16, up and down in fifths and octaves |
| 16 | CRUSH | Fewer bits and a lower sample rate |

Of steps 1 to 6 the one pressed last counts. REPEAT loops recorded sound; STUTTER plays the machines again. The idea of these two
kinds, and of returning to the beat, is from JIANT FM; the code is our own (`src/core/punch_fx.h` and `player.h`).

## Presets, preset locks and kits

- A preset is a machine with its SYNTH, FILTER, RESONATOR, AMP, FX and LFO pages. A kit is that for sixteen tracks, plus
  the mixer and master pages.
- Loading either keeps the steps. The library holds 2048 presets and 128 kits, shared by all projects, and is written
  at once, so the sound stops briefly. What a pattern loaded is its own copy.
- A preset lock copies the preset into the project's pool, and changing or deleting the preset later does not reach it.
  The pool is not shown and forgets sounds that no step uses. A pattern can lock sixteen different presets.
- A lock on an empty step also sets the step. Clearing the step takes the lock away. SOURCE locks of that step go
  on top of the preset. The locked sound rings on until the track's next hit.

## Saving

The last 3 MB of the Seed's 8 MB flash hold up to 128 projects of 128 patterns, as far as they fit: 768 sectors
of 4 KB, one for each different pattern and one for each project. The layout and what happens when power fails are
described in `store.h`. The program ends below 0x904FF000 (the linker checks this), with one sector for the crash log behind it, so loading new firmware leaves
the projects alone.

- The sound fades out and the pattern stands still while saving, then goes on. By the chip's typical figures this is
  about a tenth of a second for one changed pattern, and one to two seconds for the first save of a project, which
  also stores the sixteen beats.
- A pattern has to fit in 4 KB. Trigs always do; parameter locks take about 2200 bytes at most. With more, saving
  says NO ROOM and nothing is written. Projects from before the long patterns load as they were.
- Losing power during a save leaves the project as it was before.
- The board starts with the project that was saved or loaded last. Loading stops playback and writes one sector.
- SETTINGS > PATTERN saves or reloads one pattern. KIT does only its machines and sounds, SEQUENCE only its steps.

## Encoders

The panel program reads all nine, 2000 times a second, and sends counts; the Seed turns the value they stand for on the page:
A to D the upper row, E to H the lower one, the ninth is LEVEL / DATA. At about ten
clicks a second a click is one step; faster, up to eight, and pressed while turning at least four (`core/knob_speed.h`, where the numbers
can be tuned). SETTINGS > SYSTEM > KNOB SPEED goes from OFF, always one step, over 5 to 9, and the panel chip keeps it.
Every value that glides has two decimals: turned slowly, a click is down to 0.01. That goes for all pages, the mixer and the pages all
tracks share, and for locks, presets and kits. SHIFT turns whole steps. Whole are the TRIGGER page, lists and switches, the chords of the
resonator, the delay TIME (note lengths) and the synced AMP speeds. On the SYNTH page a control has decimals where a fraction is heard
(`core/fine_controls.h`, measured by the panel test): most of them, but none on the EFM machines other than BD and on PI MA, which round
inside. FILTER BASE and WIDTH and the AMP speed show the frequency instead, with more digits.
The decimals cost work only when a value changes: the sound code calculates from a value once, and an LFO still moves in whole steps on top
of the value, so that a filter is not recalculated more often. A pattern, preset page or kit page with decimals is saved as record version
6 (version 5 had them on the SYNTH page only), which firmware from before cannot open; one without them is saved as before.
Lists always move one at a time. This follows how Elektron's encoders are described; their code is not public, and MCL, the open
firmware of a Machinedrum controller, has only the press and turn. A click, pressed and let go without turning, sets the value back to
its default, unless a step is held. A push does something else on the SEQ page (SHIFT + TRIGGER) and, for LEVEL / DATA, opens the presets. One click is four quarter steps
(`quarters` in `main.cpp`); an encoder of another type can need two. `state` on USB shows the counts and how often each was pressed, and
`turn <1-9> <clicks>` turns one from the computer. `set`, `store` and `load` are for `firmware/scripts/stress-board.py`, which builds and measures heavy patterns in a project of its own.

The panel sends the place of the volume pot in thousandths of its turn (`!p` in `link.h`); `state` on USB shows it. R25 has 3.3 V on
the end where it is fully left, so the panel program turns the reading round; measured on the board, left is 0 and right 1000. The design asks for a
linear 10 k; the board has an A100K, so the program also undoes the audio taper (`pot_place`). With a linear pot that has to go.

## When it stops or restarts

`crash_guard.h` catches faults, a main loop that stands still for 4 s and an audio callback that stands still for 1 s, writes
down where, and starts the board again; the screen then says RESTARTED. A restart that nobody asked for, by a power dip or the reset
pin, and one of the panel chip alone are written down too, with the lowest supply voltages of the second before. What was not saved is lost.
After three restarts within ten seconds the board waits for new firmware instead.

```sh
firmware/scripts/crash-report.py
```

reads the last 32 over USB, with the lines of code when the board runs the build made last. `crash 1`, `2` or `3` over USB stops it on
purpose (a fault, the main loop, the audio). `firmware/scripts/fuzz-panel.sh` looks for causes on the desktop: random buttons and knobs with
the callback interrupting anywhere, and checks for memory errors.

When the processor has too much to do, tracks from 16 down are no longer calculated. Until 28 December 2026 they were only silent, so
sixteen heavy machines could take all the time and freeze the board.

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

A dark screen after loading, with the Seed still running, means that the panel chip was erased but not written (29 December 2026). Unplug USB-C for a
few seconds, plug it in and run `firmware/scripts/flash-board.py --panel`.

## Status

22 December 2026: projects and saving pass on the desktop (`tests/project_store_test.cpp` on a pretend chip, with
power failing at every step, and `tests/instrument_panel_test.cpp`), and the program builds. **Saving, the flash
driver and the timings above have not run on a board yet.**

Also 22 December 2026, desktop only: presets, preset locks and kits work through the buttons and survive a restart and
power failing at every step of a library save. All 59 machines, the 808 voices included, can be chosen and sound, and the
sixteen usual voices are what the beat player of panel-beat gives, to within rounding (1e-7).
23 December 2026, desktop only: patterns of 64 steps, lengths and speeds, both windows by button presses, and loading of
records from the three earlier layouts, and conditions, retriggers, MICR and GATE, and the sound, locks and saving of every other page, the order in which stages
are left out under load, each punch-in effect, and live recording. Both programs build; SRAM is 87% full, ITCM 98%, DTCM 80%, SDRAM 77% and the flash space 85%.
Of the 448 KB used in SRAM, room for 48 voices takes 207 KB (two patterns of sixteen tracks and preset locks), sound code and its maths 154 KB, the BOHM
tables 24 KB and the rest of the player 29 KB. The TRX B2 sine copy is split over D2 and D3 SRAM, which it fills.
**Measured on the board, 23 December 2026** (commit f1c02f1, over USB): Seed and panel load and start. Processor load 15% stopped; pattern A01
at 128 BPM 24% average, 32% peak; with OCT+ and CRUSH held 31%, 37%; with OCT- and STUTTER 1/16 held 22%, 28%. Nothing was left out and no
panel report was damaged. **On the board, 28 December 2026** (commit 7176d13): `crash 2` and `crash 3` restarted it by themselves within about 8 s, and the report
gave the right lines, keys and supply (5.15 V, 3.17 V at the lowest). With df85f93 `crash 1`, a real fault,
restarted it too but was logged as "restart without a crash": the record stayed in the cache. Since f78b4e6 it is
logged as a fault with the right line (tried with 94c5dac). Ready 1.2 s after the start; A01 plays at 26% average, 37% peak. The overload guard is checked on the desktop only.
SRAM 98%, ITCM 99.9% full.
**Heavy patterns, measured on the board, 28 December 2026** with `firmware/scripts/stress-board.py` (dense patterns at 120 BPM, six seconds
each from the start, 48 kHz). `left out` counts from the last track back: 1 to 16 take the filter and resonator of that many tracks away,
above 16 whole tracks fall silent. "Before" is commit 69e7839. Average and peak are the highest over two seconds; a peak above 100% is a click.

| Pattern | Before: average, peak, left out | Now |
| --- | --- | --- |
| 16 TRX | 40%, 55%, 0 | 39%, 54%, 0 |
| 16 of the 808 | 77%, 102%, 17 | 75%, 95%, 17 |
| 16 PI | 71%, 107%, 19 | 73%, 103%, 18 |
| 16 mixed machines | 61%, 88%, 0 | 61%, 83%, 0 |
| The mixed ones with a filter on every track | 75%, 112%, 10 | 76%, 102%, 9 |
| … drive on every track | 75%, 111%, 19 | 76%, 106%, 19 |
| … filter and two LFOs on every track | 75%, 191%, 19 | 74%, 112%, 18 |
| … string resonator on 8 | 76%, 122%, 0 | 74%, 96%, 0 |
| … modal resonator on 8 | 75%, 109%, 10 | 75%, 103%, 10 |
| … everything on 4 tracks | 73%, 133%, 17 | 76%, 101%, 17 |
| … everything on 8, 12, 16 tracks | 73–77%, 189–433%, 23 | 73–74%, 112–144%, 21–23 |
| 16 PI, everything on every track | 74%, 467%, 24 | 79%, 190%, 23 |
| 16 TRX, everything on 4 tracks | 73%, 126%, 0 | 70%, 86–89%, 0 |
| 16 TRX, everything on 8 tracks | 72%, 195%, 19 | 76%, 111%, 15 |
| 16 TRX, everything on 16 tracks | 75%, 495%, 22 | 72%, 133%, 22 |

The rows for 16 TRX, 16 PI, 16 mixed, modal, everything on 8 to 16 tracks and 16 PI with everything are from just before the last change to the guard. A01 plays at 24% average, 34% peak.
"Everything" is filter with its drive, string resonator, drive with BITS, both LFOs and both sends. The board never stopped or restarted. Per track, in
shares of all processor time: a filter about 1%, a string resonator 1.5%, drive 1.7%, two LFOs 0.6–1.2% (1.4% before), AMP and mixer 0.6%; delay and
reverb together 6%. The sound of the faster version is the same bit for bit (desktop, 14 patterns of random settings).
Most of the peaks at the start came from LFOs of silent tracks, which saved up their work for the first hit.
**Not measured yet:** how anything sounds.
The drive types cost nothing while DRIVE is 0; their load is not measured either. The report every ten seconds over USB (`audio| avg … peak …`) shows it. The 808 code runs from ITCM; EFM CP RS CB CY,
TRX B2 XC, PI and M2K run from AXI SRAM. The rest of this section is from 14 December 2026, with the earlier player.

Desktop (`tests/instrument_panel_test.cpp`): programs, plays, mutes, clears and switches
patterns through button presses and draws every page. Board: both programs run.
Commands from the computer programmed a kick, snare and hat in an empty pattern (the
expected 14 hits per bar), changed pattern and stopped; load 12-16% average, 20% peak, no
damaged packets or display bus errors. The panel can be updated again from this program.
Not yet confirmed: presses by hand, and the picture, light colours and sound.

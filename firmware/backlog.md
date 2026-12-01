# Firmware backlog

Items that are decided but not scheduled. Newest first within each section.

## Sequencer
- ACCENT and SLIDE: copy, paste, clear and undo of the pattern, as on the Machinedrum (FUNCTION+RECORD / PLAY / STOP, manual pp. 46 and 50). Today NO only closes the window.
- Panel test of the FILL button against a real pattern (only unit-tested so far).

## Sound
- Track FX drive types (SOFT, SCRM, DIST, FUZZ, FOLD, HARD): model circuits more faithfully, listen by ear, measure cost per track on Seed. See `docs/firmware/signal/fx-mod-mixer.md`.
- TONE and BITS were never auditioned; tune their ranges by ear.

## Library
- Preset library stays as is for now; extend when more presets are needed.

## Tests
- Python live tests (`simulator/tests/native_*.py`) were updated for the new FX/MASTER layout but never run: `libmd_live` cannot be linked in the Linux sandbox. Run them on the Mac.

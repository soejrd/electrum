# Firmware backlog

Items that are decided but not scheduled.

## Sequencer and controls
- ACCENT and SLIDE: copy, paste, clear and undo, as on the Machinedrum (FUNCTION+RECORD / PLAY / STOP, manual pp. 46 and 50). Today NO only closes the window.
- Mutes: global (project) and pattern mutes with the dual-mode UI (manual p. 27).
- Project, bank and preset management: saving and loading beyond the pattern save and the fixed preset library.
- Physical MASTER pot is not connected.
- FILL button: panel test against a real pattern (only unit-tested so far).

## Name
- Boot animation still spells ELEKTRUM; the project is called Electrum. Change the logo glyph K to C in `simulator/display` and the playground, then rebuild the WASM and rerun the parity checks.

## Sound
- Track FX drive types (SOFT, SCRM, DIST, FUZZ, FOLD, HARD): model circuits more faithfully, listen by ear, measure cost per track on Seed. See `docs/firmware/signal/fx-mod-mixer.md`.
- TONE and BITS were never auditioned; tune their ranges by ear.
- Compressor: gain-reduction meter and external sidechain/routing options.
- AMP: listening and browser acceptance (see `docs/firmware/signal/amp.md`).
- M2K: stereo side output, full upstream effects/amp chain, legato and glide.

## Library
- Preset library stays as is for now; extend when more presets are needed.

## Tests and hardware
- Python live tests (`simulator/tests/native_*.py`) were updated for the new FX/MASTER layout but never run: `libmd_live` cannot be linked in the Linux sandbox. Run them on the Mac.
- Nothing is measured or tested on the Seed yet (CPU per track, memory, audio).

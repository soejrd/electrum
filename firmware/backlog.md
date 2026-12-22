# Firmware backlog

Items that are decided but not scheduled.

## Sequencer and controls
- Projects, banks and presets on the Seed: a flash storage adapter; the desktop has them.
- Preset locks with the 128-preset project pool, and a kit library.
- PRESET in grid RECORD: held TRIG+PRESET stores a step's sound.
- Physical MASTER pot is not connected.
- FILL button: panel test against a real pattern (only unit-tested so far).

## Sound
- Track FX drive types (SOFT, SCRM, DIST, FUZZ, FOLD, HARD): model circuits more faithfully, listen by ear, measure cost per track on Seed. See `docs/firmware/signal/fx-mod-mixer.md`.
- TONE and BITS were never auditioned; tune their ranges by ear.
- Compressor: gain-reduction meter and external sidechain/routing options.
- AMP: listening and browser acceptance (see `docs/firmware/signal/amp.md`).
- M2K: stereo side output, full upstream effects/amp chain, legato and glide.

## Library
- Preset library stays as is for now; extend when more presets are needed.

## Tests and hardware
- Nothing is measured or tested on the Seed yet (CPU per track, memory, audio).

# 2 — Finish audio and MIDI

Start after: task 1 · [Plan/rules](../../schematic-plan.md)
Circuit sources: [audio](../../audio.md), [MIDI](../../io.md)

## Starting findings

[A1](../completed/A1.md): headphone circuit, audio-jack terminals and MIDI absent. [A2](../completed/A2.md): amp/opto/MOSFET library pins verified. Read its diode polarity warning before placing/reusing C81598.

## Do

Complete input divider, line-output terminals, PAM8908 input/pump/bypass/enable circuitry, ESD, isolated MIDI receiver and MOSFET MIDI transmitter. Add labelled functional jack terminals when actual sockets are unspecified. Wire through to Seed. Verify electrical contact mapping, L/R, diode/MOSFET polarity, ratings, isolation, gain straps and default-off EN. Note UART TX inversion on the schematic.

## Done when

Audio and MIDI circuits connected and traced end-to-end; support parts accounted for; no duplicated Seed onboard parts. Scoped netlist/ERC reviewed. Headphone selection stays settled; the jack terminals are now the selected PJ-320A parts, with only their placement and the continuity check outstanding.

## Result

Status: PASS — 2 November 2026 (re-verified against the post-task-1/3 sheet)
Checkpoint: `5jglroz7opu4cil2` (post-cleanup snapshot; the earlier `xrblju6x93jqfca9` was pre-cleanup)
Changed: none in this pass — the 31 October circuit work is intact. The master-pot RC (R21/C50, R25 ends) was closed by batch 3D.
Checked: [refreshed scoped checks](evidence/02_MD-01_audio_midi_checks.txt) — 45/45 assertions pass on the current 259-component sheet: input divider/ESD, line and headphone terminals, PAM8908 inputs/pump/bypass/gain/default-off EN, isolated MIDI IN, MOSFET MIDI OUT, Seed audio and UART4 links, and the on-sheet TXINV and sleeve-isolation notes. Scoped ERC: 0 errors, 9 warnings (aggregate only in this build).
Open: ERC per-item detail and bench qualification (loop current, gain, isolation) remain. The jack footprints are no longer deferred — all five are XKB PJ-320A, placed and wired as CN1–CN5; see [audio.md](../../audio.md#jacks) and [io.md](../../io.md) for the pad map and the continuity check owed before the PCB is ordered.

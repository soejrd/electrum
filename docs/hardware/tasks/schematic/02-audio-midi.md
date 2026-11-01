# 2 — Finish audio and MIDI

Start after: task 1 · [Plan/rules](../../schematic-plan.md)
Circuit sources: [audio](../../audio.md), [MIDI](../../io.md)

## Starting findings

[A1](../completed/A1.md): headphone circuit, audio-jack terminals and MIDI absent. [A2](../completed/A2.md): amp/opto/MOSFET library pins verified. Read its diode polarity warning before placing/reusing C81598.

## Do

Complete input divider, line-output terminals, PAM8908 input/pump/bypass/enable circuitry, ESD, isolated MIDI receiver and MOSFET MIDI transmitter. Add labelled functional jack terminals when actual sockets are unspecified. Wire through to Seed. Verify electrical contact mapping, L/R, diode/MOSFET polarity, ratings, isolation, gain straps and default-off EN. Note UART TX inversion on the schematic.

## Done when

Audio and MIDI circuits connected and traced end-to-end; support parts accounted for; no duplicated Seed onboard parts. Scoped netlist/ERC reviewed. Headphone selection stays settled; physical jack footprints are deferred.

## Result

Status: PROVISIONAL — 31 October 2026. Checkpoint: pre-edit `qcrticr2oaivrx5i`; final saved checkpoint `xrblju6x93jqfca9` (pre-cleanup). Owner removed duplicate nets/symbols afterward; final snapshot checkpoint pending.
Changed: audio input divider/filter/ESD; line and headphone terminals plus five Nexperia ESD diodes; PAM8908 inputs, pump, bypass, 0 dB gain and default-off enable; isolated H11L1 MIDI IN with corrected C81598 polarity; AO3400A MIDI OUT; Seed audio/UART links; functional J4–J9 terminals and UART note.
Checked: [netlist](evidence/02_MD-01_audio_midi_netlist_protel2.txt) after cleanup: 92/92 scoped assertions pass; no duplicate designators or detached pins; sleeve isolated; no matrix contamination. ERC returned 18 aggregate warnings; per-item detail unavailable, so ERC is not passed.
Open: Saved visual snapshot pending reconnect; physical jack footprints in task 5; ERC detail and bench qualification remain.

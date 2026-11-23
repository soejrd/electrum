# 2 — Finish audio and MIDI

Start after: task 1 · [Plan/rules](../../schematic-plan.md)
Circuit sources: [audio](../../audio.md), [MIDI](../../io.md)

## Starting findings

[A1](../completed/A1.md): headphone circuit, audio-jack terminals and MIDI absent. [A2](../completed/A2.md): amp/opto/MOSFET library pins verified. Read its diode polarity warning before placing/reusing C81598.

## Do

Complete input divider, line-output terminals, PAM8908 input/pump/bypass/enable circuitry, ESD, isolated MIDI receiver and MOSFET MIDI transmitter. Add labelled functional jack terminals when actual sockets are unspecified. Wire through to Seed. Verify electrical contact mapping, L/R, diode/MOSFET polarity, ratings, isolation, gain straps and default-off EN. Note UART TX inversion on the schematic.

## Done when

Audio and MIDI circuits connected and traced end-to-end; support parts accounted for; no duplicated Seed onboard parts. Scoped netlist/ERC reviewed. Headphone selection stays settled; CN1–CN5 must match the selected PJ-3200 / C2689690 pin map (4 tip, 2 ring, 3 sleeve); owner CAD replacement and affected checks are pending.

## Result

Status: PROVISIONAL — 20 November 2026 jack-replacement documentation; original 2 November PASS remains historical (checkpoint `5jglroz7opu4cil2`).

Changed: specified XKB PJ-3200 / C2689690 for CN1–CN5, factory-soldered; updated audio/MIDI pin tables to pad 4 tip, 2 ring, 3 sleeve. Old sleeve nets move from pad 5 to pad 3; remove pad-3 NC flags and preserve CN4 sleeve isolation. No CAD edits performed; owner will replace symbols/footprints/routing.

Checked: manufacturer drawing reviewed; documentation consistency checked. Original [45/45 scoped checks](evidence/02_MD-01_audio_midi_checks.txt) and scoped ERC 0 errors/9 warnings apply to the earlier circuit, not the replacement.

Open: owner CAD implementation, changed-pad net verification, affected fit/routing/DRC/pour checks and regenerated assembly/fabrication files. Unchanged work retains prior owner confirmations. Bench qualification remains later validation. [Audio](../../audio.md#jacks) and [MIDI](../../io.md#trs-midi-circuit) own the connection requirements.

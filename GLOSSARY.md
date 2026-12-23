# Instrument language

Terms for the personal drum machine and its musical workflow.

## Language

**Machine**:
A selectable drum synthesis model that produces a sound and exposes parameters for shaping it. The initial instrument is intended to offer approximately 30 machines; sample playback is a future extension.
_Avoid_: Device, when referring to a synthesis model rather than physical hardware.

**Live jam**:
A performance built through hands-on editing and switching patterns or banks during playback, rather than following a prearranged song.

**Track**:
One of 16 independently sequenced instrument parts, with its own assigned machine and sound settings. Multiple tracks may use the same machine independently.

**Pattern**:
A self-contained musical unit containing the tracks' sequences, machine assignments and sound settings. Each pattern owns its sounds rather than referring to a shared kit.

**Parameter lock (p-lock)**:
A per-step override of a parameter's base value. It applies for that step without replacing the stored base value.

**Lock-only step**:
A step containing parameter changes without a sound trigger.

**Microtiming**:
An individual trigger's timing offset before or after its grid position.

**Master pattern cycle**:
The pattern-level cycle that provides a boundary for queued pattern changes, independent of individual tracks' lengths and rates.

**PAGE SETUP**:
The window for the length and speed of the pattern or of each track, after the Digitone II.

**CHANGE / RESET**:
With per-track settings: after how many steps another pattern may take over, and after how many all tracks start again together.

**Send bus**:
A shared audio effect input, such as delay or reverb, that receives separately controlled sends from multiple tracks.

**FX sequence track**:
A proposed sequenced control lane for parameter locks on shared effect settings. Its exact structure is not yet decided.

# Examples

Runnable SuperCollider scripts. They assume the plugin and class files are
installed (see [../README.md](../README.md)), or that the launch script supplies
the project class path and the built plugin directory.

| File | Shows |
| --- | --- |
| `01_single_voice.scd` | one EFM-BD, fingerprinted |
| `02_triggering.scd` | impulses, held gates, microtiming with `MDTrigger` |
| `03_voice_sweep.scd` | every buildable voice in turn |
| `04_stress.scd` | the full stress graph: two filters and drive per voice, shared delay/reverb, master drive/compression, dense knob traffic and machine replacement |
| `05_two_track.scd` | two-track sequencer with parameter locks: EFM-BD and TRX-SD, 16 steps, live tempo/trig/lock commands |

These produce audio and are meant to be listened to. `04_stress.scd` is the one
that has been run end to end on this Mac; see [../tests/README.md](../tests/README.md)
and [../docs/pi-measurement.md](../docs/pi-measurement.md). Nothing has been
measured on a Pi.

## Live demo

`04_stress.scd` is driven by [`../scripts/md_stress.sh`](../scripts/md_stress.sh):

```
firmware/scripts/md_stress.sh                 # 16 tracks, live audio
MD_TRACKS=20 firmware/scripts/md_stress.sh    # 20-voice stress case
MD_RECORD=1 firmware/scripts/md_stress.sh     # 20 s to ~/md_stress_live.wav, then exit
firmware/scripts/md_stop.sh                   # stop (or Ctrl-C in the launcher)
```

It needs SuperCollider in `/Applications` and the plugin built in
`firmware/build`. It starts its own `scsynth` on `MD_PORT` (default 57130) at
**44100 Hz**, so an open SuperCollider IDE is left alone. The MD voices are
44.1 kHz-only; the script refuses any other rate rather than detuning.

## Two-track sequencer

`05_two_track.scd` is driven by
[`../scripts/md_sequence.sh`](../scripts/md_sequence.sh) and stopped with
[`../scripts/md_sequence_stop.sh`](../scripts/md_sequence_stop.sh):

```
firmware/scripts/md_sequence.sh                 # 120 BPM, live audio
MD_TEMPO=96 firmware/scripts/md_sequence.sh     # different tempo
MD_RECORD=1 firmware/scripts/md_sequence.sh     # 8 s to ~/md_two_track.wav
firmware/scripts/md_sequence_stop.sh            # stop (or Ctrl-C)
```

It uses its own scsynth on `MD_PORT` (default 57131). Design, lock behavior and
the measured control-settling evidence are in
[../docs/sequencer.md](../docs/sequencer.md).

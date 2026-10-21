# Plugin validation

Run from the repository root. SuperCollider must be installed or available in an intact application bundle. The native binaries alone cannot validate plugin loading.

## Generate SynthDefs

Add the absolute path to `firmware/sc` to a SuperCollider language config:

```yaml
includePaths:
  - "/absolute/path/to/md-controller/firmware/sc"
excludePaths: []
postInlineWarnings: false
```

Then run:

```sh
sclang -l /path/to/sclang_conf.yaml -D firmware/tests/gen_synthdefs.scd
python3 firmware/tests/run_validation.py --scsynth /path/to/scsynth --plugins /path/to/stock/plugins
```

Classes must be compiled at language startup; `executeFile` cannot load class definitions. `SC_PLUGIN_PATH` does not replace language include paths. The runner explicitly supplies stock and project plugin paths to scsynth.

## Coverage

The runner compares non-real-time scsynth output against `md_render`, at 44.1 kHz, for every wrapped voice and server block sizes 1, 64 and 128:

- Untriggered output.
- Control-rate triggers, retriggers, decay changes and a simultaneous control/trigger update.
- Audio-rate periodic triggers.

Native rendering uses 37-frame chunks. The runner checks output lengths, finite samples and maximum absolute error (tolerance 1e-6). Control-rate events are deliberately placed on server block boundaries; arbitrary within-block timing is not implied by these tests. Both routes share `md_voice_instance`, so this validates the SC integration rather than independently proving DSP fidelity.

The scenario files remain additional native-render inputs; they are not automatically translated into SC scores. Reset/node replacement, concurrent instance isolation, unsupported-rate behavior and the full stress graph are not covered by this comparison runner.

## Results

On 20 October 2026, SuperCollider 3.14.1 on this Mac passed all 90 comparisons (10 voices × 3 block sizes × 3 cases), with maximum absolute sample error **0** in every case. This confirms offline plugin loading and audio rendering.

On 21 October 2026, after adding TRX-SD, the same runner passed all **99**
comparisons (11 voices × 3 block sizes × 3 cases) with maximum absolute sample
error **0** in every case, including TRX-SD. TRX-SD's `updates` case exercises
control changes and retriggers placed on block boundaries; the `audio` case
exercises periodic audio-rate triggers. The previously wrapped 10 voices still
pass unchanged. `md_render` also renders `TRX_SD` byte-identically at chunk 512
and 37, and the `dense.txt`/`retrigger.txt` native scenarios run clean.

## Live stress graph

[../examples/04_stress.scd](../examples/04_stress.scd) is the live counterpart:
two filters and drive per voice, shared delay/reverb, master drive/compression,
dense knob traffic and repeated machine replacement. It was run end to end on
this Mac, live on the CoreAudio output at 44100 Hz:

- 16 tracks (the nominal count) and 20 tracks (the stress setting).
- No server errors, no node-not-found failures, no xrun or late-block warnings.
- Server CPU stayed below about 27% peak on this machine at both counts.
- The recorded output is stereo, finite, non-silent, and peaks near 0.4 with the
  conservative gain; nothing clips.

That is a Mac observation. It is **not** a Pi measurement: Pi CPU headroom,
xruns, latency and thermals remain unmeasured. See [Pi procedure](../docs/pi-measurement.md).

Still outside this runner: reset/node replacement correctness, concurrent
instance isolation, unsupported-rate behavior and arbitrary within-block timing.

## Sequencer (two-track slice)

The sequencer has its own checks, in order of cost. See
[../docs/sequencer.md](../docs/sequencer.md) for the design and the measured
lock-settling behaviour.

```
# 1. deterministic model checks: merge, restoration, removal, bypass,
#    track isolation, wraparound, stop/restart, lead dispatch. No server.
sclang -l <config> firmware/tests/sequencer_test.scd

# 2. live transport on a private 44.1 kHz server: real clock, live tempo/trig/
#    lock edits, repeated start/stop, no stray nodes or routines.
sclang -l <config> firmware/tests/sequencer_live_test.scd

# 3. what a locked hit actually receives (native + scsynth settling).
python3 firmware/tests/sequencer_audio_check.py \
    --scsynth /path/to/scsynth --plugins /path/to/stock/plugins
```

`gen_gate_probes.scd` regenerates the server-gated probe SynthDefs used by the
audio check.

Results on 21 October 2026, this Mac:

- `sequencer_test.scd`: 37/37 pass.
- `sequencer_live_test.scd`: 23/23 pass.
- `sequencer_audio_check.py`: pass. With the sequencer default (one-step lead)
  both voices deliver the locked decay; with lead 0 the hit receives the
  pre-change value.
- The existing plugin comparison still passes 99/99 (11 voices).

These are Mac observations, not Pi measurements.

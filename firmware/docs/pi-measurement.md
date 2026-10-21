# Measuring the plugin on the Raspberry Pi

Procedure for the capacity test in [../../software.md](../../software.md). No
Pi figures appear on this page because none have been measured; every number so
far is from an Apple Silicon Mac and must not be quoted as Pi performance.

## What to record

- **CPU load**: `md_bench` realtime factor and worst block time, plus system
  load while the audio device is live.
- **Audio underruns / xruns**: JACK or ALSA xrun counters over a sustained run.
- **Latency**: reported by JACK and confirmed with a round-trip measurement.
- **Thermals**: `vcgencmd measure_temp` and `vcgencmd get_throttled` sampled
  across the run, ideally with the enclosure shut.

## Offline capacity run

Build on the Pi (see [../README.md](../README.md)) and run:

```
# 16 voices, the nominal track count
./build/md_bench --voices 16 --block 64 --seconds 300

# 20-voice stress case
./build/md_bench --voices 20 --block 64 --seconds 300
```

Repeat with `--block 128` and `--block 256`. The harness already includes dense
control updates, repeated voice replacement, two filters and drive per voice,
shared delay and reverb, and master drive/compression. Desktop reference from
this machine (16 voices, 64-frame block, 3 s) was roughly 20x realtime with zero
deadline misses; that figure is **not** transferable to the Pi.

## Live audio path

The live graph is [../examples/04_stress.scd](../examples/04_stress.scd), driven
by [../scripts/md_stress.sh](../scripts/md_stress.sh). It has been run end to end
on this Mac at 16 and 20 tracks; see [../tests/README.md](../tests/README.md).
That is a Mac observation only — it says nothing about Pi CPU, xruns or thermals.

1. Start `scsynth` at 44100 Hz with the plugin path pointed at `build/` and a
   block size to test. Use JACK on the Pi, as in the SuperCollider Raspberry Pi
   notes.
2. Run the same graph: `MD_TRACKS=16 ../scripts/md_stress.sh` (the launcher
   hardcodes 44.1 kHz and its own server port; adjust `SC_APP` and, if needed,
   `MD_PORT` for the Pi).
3. Let it run for at least ten minutes while watching xruns and temperature.
4. Trigger via OSC at a known rate and check for dropped hits.

Record the exact commands, image version, kernel, JACK settings and ambient
temperature alongside the results. Hardware, sample-rate and driver behavior are
the parts emulation cannot answer.

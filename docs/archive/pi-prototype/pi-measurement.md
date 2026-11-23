# Measuring the plugin on the Raspberry Pi

> **26 October 2026:** Previous Pi prototype measurement procedure. Its results remain valid for the recorded build/device; this is not the current MCU acceptance plan. See [task board](../../TASKS.md) and [MCU validation](../../docs/archive/discrete-stm32/docs/hardware/mcu-direction.md#software-migration-and-acceptance).

Procedure for the capacity test in [../../software.md](../../software.md). Initial Pi measurements are now recorded in [the bring-up report](../results/pi-bringup/README.md).
The longer sustained test below remains outstanding; do not substitute Mac figures
for Pi measurements.

## What to record

- **CPU load**: `md_bench` realtime factor and worst block time, plus system
  load while the audio device is live.
- **Audio underruns / xruns**: JACK or ALSA xrun counters over a sustained run.
- **Latency**: reported by JACK and confirmed with a round-trip measurement.
- **Thermals**: `vcgencmd measure_temp` and `vcgencmd get_throttled` sampled
  across the run, ideally with the enclosure shut.

## Offline capacity run

Build on the Pi (see [../README.md](../README.md)) and run from the repository root:

```
# 16 voices, the nominal track count
./firmware/build/md_bench --voices 16 --block 64 --seconds 300

# 20-voice stress case
./firmware/build/md_bench --voices 20 --block 64 --seconds 300
```

Repeat with `--block 128` and `--block 256`. The native harness uses simplified effects, not the exact SuperCollider graph.
It is a useful baseline, not a substitute for the live test. It includes dense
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
2. Use `firmware/scripts/md_stress_linux.py` with an already-running JACK
   server. Set `SC_BIN` to the directory containing `sclang`/`scsynth` and
   `MD_SC_PLUGINS` to the installed stock plugin directory. For example:

   ```sh
   SC_BIN="$HOME/.local/bin" MD_SC_PLUGINS="$HOME/.local/lib/SuperCollider/plugins" \
     python3 firmware/scripts/md_stress_linux.py --tracks 16 --block 64 --seconds 60
   ```

   Check the actual install paths first. Repeat with 20 tracks and blocks
   128/256. The Mac zsh launcher remains Mac-specific. The timed Linux launcher
   stops its own language/server processes; the separately started JACK server
   must be stopped by its owner after testing.
3. Let it run for at least ten minutes while watching xruns and temperature.
4. Trigger via OSC at a known rate and check for dropped hits.

Record the exact commands, image version, kernel, JACK settings and ambient
temperature alongside the results. Hardware, sample-rate and driver behavior are
the parts emulation cannot answer.

## SSH deployment without GitHub credentials

The Pi does not need a GitHub login. For initial development, copy the current
working sources from the Mac over SSH and build on the Pi. This includes local
uncommitted work, so record the Mac commit and dirty status with test results.
Do not copy the Mac plugin/build cache: the Pi needs a native ARM build.

From the repository root on the Mac, substitute the actual SSH user/address:

```sh
PI_TARGET='your-user@your-pi.local'
ssh "$PI_TARGET" 'mkdir -p ~/md-controller'
rsync -av --exclude='.DS_Store' --exclude='__pycache__/' \
  --exclude='build/' --exclude='vendor/' --exclude='synthdefs/' \
  firmware reference simulator docs README.md software.md hardware.md GLOSSARY.md \
  "$PI_TARGET:md-controller/"
```

This deliberately uses no deletion option and does not transfer Git credentials.
It copies a working tree, not Git history. Use a dedicated directory and avoid
editing both copies independently. A read-only GitHub deploy key is an optional
later alternative for cloning/pulling the private repository directly.

First inspect the Pi model, OS version, architecture, available storage,
audio device, cooling and installed tools. Install compatible SuperCollider,
JACK and build dependencies for that OS; obtain matching public SC headers
separately (`firmware/vendor` is excluded). Build the plugin on the Pi with
`SC_SOURCE_DIR` set to that checkout. The build instructions live in
`firmware/README.md`; The Linux launcher is now supplied; verify its runtime and plugin paths during bring-up.

## First hardware test session

1. Confirm SSH and the available audio output. A temporary USB/headphone output
   can establish compute headroom; it cannot validate the final DA7212 driver
   or latency. Record which device is tested.
2. Build natively, run `md_lock_test`, then native/offline voice comparisons.
3. Run the native 16/20-instance harness at 64/128/256 frames for five minutes
   each. Record elapsed CPU work, worst blocks and the exact voice mix.
4. Run the full live SC effects graph at 44.1 kHz, beginning at a stable larger
   buffer, then test smaller buffers. Distinguish SC processing block size from
   JACK period size and period count; record both.
5. Soak the chosen setting for at least 30 minutes with 16 instances, then 20.
   Monitor xruns, CPU peaks, temperature and changes in undervoltage/throttle
   flags. Include dense control changes and machine replacement. Do not treat
   historical sticky throttle flags as newly observed events.
6. Exercise the sequencer with first-step locks and the panel connected; compare
   with audio-only operation. Record latency as unmeasured unless a loopback
   measurement was actually performed.

Report results before optimizing. Success means correct sound and no observed
underruns during the stated runs, with measured headroom and thermal conditions;
it is not a guarantee for arbitrary future machines or workloads.

## Bring-up completed — 21 October 2026

- Pi 4 Model B Rev 1.5, about 4 GB RAM, aarch64 Debian 13 (trixie).
- Working sources copied over SSH into `~/md-controller`; GitHub credentials
  are not required. SuperCollider source at `~/supercollider`, revision
  `426edf6d8742e1cc3bd85b51ca0c4e595d37a903` (3.14.1), matches the Mac headers.
- Native ARM plugin/helpers compile; `md_lock_test` passes all 97 checks.
- Built-in headphone ALSA device rejects JACK 256-frame periods at 44.1 kHz;
  its minimum period time is 10 ms. JACK opened successfully at 512 frames,
  three periods, 16-bit stereo, 44.1 kHz. This is not the final DA7212 path.
- Runtime compilation, correctness checks, two 30-second live runs and a short
  native block-size sweep completed. See the [results and exact run commands](../results/pi-bringup/README.md).
  The 30-minute soak, final audio interface and measured round-trip latency remain open.

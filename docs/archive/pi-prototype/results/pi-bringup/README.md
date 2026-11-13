# Pi bring-up results — 21 October 2026

Initial validation, not the final sustained-capacity sign-off. Sources were copied
from the Mac working tree based on commit `0dd997a`, including uncommitted startup
fixes and simulator work. This is a source snapshot, not a Git checkout on the Pi.

## Environment

Pi 4 Model B Rev 1.5, 4 GB RAM, aarch64 Debian 13.7; GCC 14.2.0.
SuperCollider 3.14.1, source `426edf6d8742e1cc3bd85b51ca0c4e595d37a903`,
headless Release build, JACK backend. Project at `~/md-controller`;
SC source/build at `~/supercollider`. Runtime staged under
`~/.local/sc-stage/usr/local` without sudo. Set the class-library path explicitly
because the build's compiled resource prefix is `/usr/local`.

Audio: ALSA `hw:Headphones`, JACK real-time mode, stereo 16-bit at 44100 Hz,
512-frame periods, three periods. The headphone driver rejected 256-frame periods
(minimum period time 10 ms). SC processed 64-frame blocks in the live runs.
JACK reported 34.8 ms maximum output latency; round-trip latency was not measured.
The DA7212 is not connected/tested. Physical cooling/enclosure conditions were
not independently inspected. No audible quality judgment was made remotely.

## Correctness

- Native parameter-lock assertions: **97 pass** (`native-locks.log`).
- Eleven voices, three block sizes, three cases: **99 pass**, zero sample error
  between native and SC rendering (`offline-validation.log`). Portable SynthDefs
  for these comparisons were copied from the Mac; both audio renderers ran on Pi.
- Pitch/decay locks for both sequencer voices at 90/120/160 BPM: **12 pass**,
  zero native/SC sample error (`latch-audio.log`).
- Actual production SynthDefs generated on Pi: **7 startup/output checks pass**,
  including first-hit locks at frames 0/64/512 and linear master (`startup.log`).

## Short live runs

Same `04_stress.scd` graph as Mac: per-track filters/drive, shared delay/reverb,
master drive/compression; dense target changes and repeated machine replacement.
These intentional stress effects are separate from the now-linear simulator
master output. Both runs cycled through the eleven currently wrapped machines.

| Concurrent voices | Run duration | Sampled average CPU range | Largest sampled peak CPU | Xrun messages observed |
| --- | --- | --- | --- | --- |
| 16 | 30 seconds | 27.9–42.3% | 42.3% | 0 |
| 20 | 30 seconds | 32.2–33.2% | 33.4% | 0 |

CPU reports are sampled every five seconds, not continuous maxima. Randomized
machine/control changes mean the two runs are not identical per-voice workloads.
No server errors were observed; both runs shut down cleanly. Logs are `live-16.log`,
`live-20.log` and `jack-512.log`. The failed 256-frame driver attempt is `jack.log`.
After live runs, temperature read about 36.5–37°C and `throttled=0x0`.
These spot readings are not a thermal soak. Compilation had ended before any
performance measurements; no other test was run during either live workload.

## Short native harness sweep

Each case renders 30 seconds of audio offline, taking roughly 6.7–8.0 seconds
wall time. These are **not 30-second wall-clock soak tests**. The harness uses
simplified effects and is distinct from the live SC graph.

| Voices | Frames | Real-time factor | Worst processing block (ms) | Missed processing deadlines |
| --- | --- | --- | --- | --- |
| 16 | 64 | 4.481× | 0.5360 | 0 |
| 16 | 128 | 4.457× | 0.9059 | 0 |
| 16 | 256 | 4.510× | 1.4448 | 0 |
| 20 | 64 | 3.752× | 0.5739 | 0 |
| 20 | 128 | 3.785× | 1.0986 | 0 |
| 20 | 256 | 3.764× | 1.8724 | 0 |

Native output peaks reached 1.0 in the harness; these are capacity results, not
an unclipped sound-quality certification. See `native-<voices>-<frames>.log`.

## Reproduce on this Pi

Start JACK in one SSH terminal:

```sh
jackd -R -d alsa -d hw:Headphones -P -r 44100 -p 512 -n 3
```

In another:

```sh
cd ~/md-controller
export SC_BIN="$HOME/.local/sc-stage/usr/local/bin"
export SC_CLASS_LIBRARY="$HOME/.local/sc-stage/usr/local/share/SuperCollider/SCClassLibrary"
export MD_SC_PLUGINS="$HOME/.local/sc-stage/usr/local/lib/SuperCollider/plugins"
python3 firmware/scripts/md_stress_linux.py --tracks 16 --block 64 --seconds 60
# Repeat with --tracks 20; --seconds 1800 for the later soak.
```

The workload exits automatically; Ctrl-C stops it early. Stop the separately
started JACK terminal with Ctrl-C after testing. No test audio processes were
left running after this session. No boot service or system configuration was changed.

## Still to do

10-minute sustained runs, final audio-interface/driver bring-up, real round-trip
latency measurement, live buffer-size sweep, full panel-connected load, all planned
machine types and final enclosure thermals. Current results support continuing
with SuperCollider; they do not establish those unmeasured properties.

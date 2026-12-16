# Panel beats

The first program that uses both chips: the panel selects one of 22 beats
and the Seed plays up to 16 voices with the shared delay and reverb.
Replaces the [flasher](../g0-flasher/README.md) on the Seed and carries all its commands,
so later panel updates need no other Seed program.

- **Beats:** [`beats.h`](../../g0/common/beats.h), shared by both chips: one bar of
  sixteenths per drum, tempo and swing. Sources and AMP use the default settings;
  levels and sends are tables in `beat_player.h`.
- **Panel to Seed:** text line `!<beat> <volume> <bpm>`, beat 0 is stop. Sent on each change
  and every 0.5 s, so either chip can restart. The Seed stops after 4 s without one.
- **Seed to panel:** one byte `0x80 + step` as each step sounds. Lights and screen follow it;
  without it they run on the panel's own clock and the screen says NO SOUND.
- This is a bench link, not the final panel protocol.
- Output: line out and headphones. The volume knob is not fitted, so volume (0-10) is on the
  Beats screen. Changing beat while playing keeps the place in the bar.

## Beat selection

On **Beats**, SW42 switches between the original 16 TRX patterns and **Kits**.
Switching banks keeps playback going. Press the active step again to stop.
Up/down adjusts volume and left/right adjusts tempo in both banks.

| Kits step | USB command | Pattern | Voices |
| --- | --- | --- | --- |
| 1 | `play 17` | EFM Pulse, 128 BPM | EFM BD, SD, HH and XT |
| 2 | `play 18` | PI Groove, 112 BPM | PI BD, SD, MA and MT |
| 3 | `play 19` | Stress 16, 130 BPM | Both kits plus eight TRX voices |
| 4 | `play 20` | EFM FX, 128 BPM | Same pattern as step 1 with effects |
| 5 | `play 21` | PI FX, 112 BPM | Same pattern as step 2 with effects |
| 6 | `play 22` | FX Eight, 126 BPM | Four EFM, PI MA and MT, TRX XT and CL |

Stress 16 triggers all 16 voices together on the downbeat. Its gain is
scaled to 32% of the selected level. Each active voice runs every block
with AMP, shared delay and reverb. The full instrument insert chain is
outside this test. The Seed renders 64 frames at 44.1 kHz per refill with
a 68-frame codec callback. Serial reports restart on pattern changes.

### Effects bank

Steps 4–6 run two LFOs per voice, sweeping filter base and stereo pan.
The track path runs resonator (modal on EFM XT, string on PI MT), envelope
filter, sample-rate and bit reduction on percussion, drive, tone, AMP and
stereo sends. The master uses the instrument's 0.2 mix scale, drive and
parallel compression. These patterns are quieter than steps 1–3. Turn the
level down before switching back. They use fixed presets.

Eight effect slots are initialized at startup. FX Eight reuses the PI BD
and SD slots for TRX XT and CL. A new owner starts processing at its first
note. Tracks shared between consecutive FX patterns keep their histories.
Control updates stay on 16-frame boundaries and triggers split the spans.
Pan uses cached equal-power coefficients. Inserts, AMP and master drive run
over larger blocks. The codec callback interval is 1.42 ms. The desktop
test compares 64-, 32- and 23-frame renders for all three FX kits.
Some drive curves differ from the first FX presets to reduce CPU cost.
The original 19 beats bypass this extra processing.

### Seed measurements, 14 December 2026

Peak is the highest reported percentage of the audio deadline in the
sampled windows. Reduction is relative to the first FX build. The patterns
match, but drive curves and callback sizes changed between builds.

| Kit | First peak | Final peak | Peak reduction | Final average |
|---|---:|---:|---:|---:|
| EFM FX | 76% | 54% | 29% | 41–42% |
| PI FX | 83% | 68% | 18% | 47–49% |
| FX Eight | 99% | 96% | 3% | 76% |

FX Eight peaked at 96% on cold start, 86% in the next window, 90% from
PI FX and 92% from Stress 16. Stress 16 itself averaged 78% and peaked
at 89%. These short USB measurements do not guarantee glitch-free output.
One startup log line was garbled. Display reports showed zero bus errors.

## Build and update both chips

```sh
make -C firmware/g0/diagnosis GCC_PATH=/tmp/md-arm-gnu/bin   # embedded panel image
cd firmware/seed/panel-beat
make LIBDAISY_DIR=/tmp/md-libDaisy GCC_PATH=/tmp/md-arm-gnu/bin -j4
```

Load `build/md_panel_beat.bin` like the [bench](../audio-test/README.md), then send `boot` and
`flash` when the panel image changed. Extra commands: `play <1-22>` and `stop`. Memory map:
the bench's `bench16_qspi.lds`, adapted by the Makefile. `main.cpp` must copy **three**
regions before use: ITCM code, D2 tables (clap and hats) and SDRAM tables. Needs the private
tables in `reference/out`; do not commit the binary.

Desktop check: `ctest -R panel_beat` (MDKIT). `panel_beat_test <folder>` also writes each beat
as a WAV.

## Seed measurements, 13 December 2026

Ten-second USB reports on the carrier with the 64-frame engine block.
Headroom is 100% minus the highest observed callback load.

| Beat | Reports | Average | Peak | Headroom |
| --- | ---: | ---: | ---: | ---: |
| ELECTRO | 2 | 47–48% | 52% | 48% |
| EFM PULSE | 2 | 22% | 27% | 73% |
| PI GROOVE | 2 | 27–28% | 32–34% | 66% |
| STRESS 16 | 4 | 78% | 90–92% | 8% |

The G0 verified the image and loaded settings. Screen 7 reported 198–199
frames per ten seconds and zero display bus errors during the new patterns.
Tests used USB beat selection. Physical switch behavior and audio quality
still need checking by hand and ear.

## Optimization handoff

Baseline on 14 December 2026 is `codex/panel-kits` at `e029d72`.
Start with display measurements on the STM32G0. Then profile the current
Seed player before changing any DSP. The following targets are experiments.
Keep the existing menus, settings, LEDs, kit selection and sound.

### 1. Measure and improve the OLED refresh rate

See [panel setup](../../g0/diagnosis/README.md), [main loop](../../g0/diagnosis/main.c)
and [OLED driver](../../g0/common/oled.h). The G0 handles the screen, LEDs and
buttons independently of Seed audio. Monitor the UART link under load.

The 50 ms gate in `main.c` caps redraws at 20 FPS. USB reported about
200 redraws per 10 seconds, 2 ms slowest draw and zero display bus errors
in the last run. The counter increments after `oled_show()`, even when
nothing changed. Drawing time excludes the asynchronous transfer.

1. Count requested redraws, unchanged frames, completed changed frames,
   bytes, bus occupancy, errors, longest button scan gap and input latency.
   Count a completion after the last dirty page finishes successfully.
   Use the same animated scene and button sequence for each comparison.
2. Try 33 ms first. Preserve `oled_ready()`, sleep, contrast, inversion,
   missing-display recovery and slow-bus fallback. Exercise all menus
   while playing FX Eight. Verify LED timing and UART reports.
3. In `oled_show()`, track the first and last changed column per 128×8
   page. In `oled_service()`, set both column address nibbles and transmit
   only that span. A single 8-, 24- or 64-column change saves 94%, 81% or
   50% of page payload respectively. Full-width changes save nothing.
   Test edge columns, disjoint edits, page boundaries and reconnects.
4. Schedule redraws according to activity. Aim for on-change updates when
   static, 40–60 FPS for navigation, 60 for parameters and playhead,
   50–60 for meters and 30–40 for full-screen animation. Keep timed
   animations and wake events working. Compare completed FPS and latency.
5. If polling competes with scans, evaluate I²C TX DMA. Check channel
   conflicts and buffer lifetime through STOP and error recovery. DMA
   frees CPU time without raising the wire speed.

| Target FPS | Interval | Increase over 20 FPS | Expected use |
|---:|---:|---:|---|
| 30 | 33.3 ms | 50% | First full-screen trial |
| 40 | 25 ms | 100% | Near full-screen limit |
| 50 | 20 ms | 150% | Partial updates |
| 60 | 16.7 ms | 200% | Small moving regions |

**Result, 14 December 2026:** steps 1–4 are done
([how it works](../../g0/diagnosis/README.md)) and measured on the owner's
board while FX Eight played. Each cell is completed changed frames per
10 s / share of time the bus was busy, from 10-second windows without presses.

| Screen | Old 50 ms | 33 ms | + changed columns only | + scheduling (final) |
|---|---:|---:|---:|---:|
| Lights | 200 / 20% | 300 / 29% | 297 / 6% | 458 / 14% |
| Emulator page 1 | 170 / 25% | 182 / 25% | 181 / 7% | 189 / 8% |
| Beats | 84 / 21% | 84 / 22% | 84 / 6% | 84 / 5% |
| Display test | 7 / 2% | 7 / 2% | 7 / 2% | 7 / 2% |

Beats and the display test change only with the step or the test picture.
Beats needs 80% fewer bytes. No bus errors occurred. The longest button scan
gap was 5.5–7.4 ms in all builds, and Seed load stayed at 75–78% average.

A full-screen change takes about 40 ms instead of the calculated 24.5 ms,
because the bus waits while the CPU sends LED data or draws. That limits
full-screen animation to about 25 FPS. Step 5 (DMA) is not needed for the
present screens. Reconsider it for full-screen animation.

Delay from accepted press to finished picture, final build, 65 presses by hand
during FX Eight (add 4–8 ms debouncing; the older builds were not measured):

| Presses | Count | Average | Worst |
|---|---:|---:|---:|
| Light brightness, on an emulator page | 15 | 15 ms | 23 ms |
| Mostly changing screens | 28 | 51 ms | 79 ms |
| Mixed, ending on Settings | 22 | 25 ms | 56 ms |

That emulator page (number not recorded) completed 40 frames/s at 19% bus
time, with draws up to 6 ms and a longest scan gap of 10.4 ms.

Not measured: the other emulator pages, sleep and wake, screen brightness,
inversion and reconnecting the display. The last four pass only the desktop
driver test.

Stay at 400 kHz. The [SSD1309 timing table, p. 58](https://seengreat.com/upload/file/2024/158/SSD1309Datasheet.pdf#page=58)
specifies a 2.5 µs minimum I²C clock cycle. Eight pages × (128 data + 7
header + 1 address) × 9 clocks take 24.48 ms before gaps or rendering.
That gives an ideal ceiling near 41 full transfers/s. Consider SPI for a
future board if sustained full-screen 60 FPS becomes a requirement.

### 2. Profile the Seed player

Use the [audio bench](../audio-test/README.md) for profiling techniques and
prior experiments. Its historical stage costs came from a different build.
Instrument [BeatPlayer](beat_player.h) and the [codec callback](main.cpp)
to separate voices by machine, modulation, filter, resonator, insert, AMP,
mix, sends, master, resampling and kit setup. Accumulate cycles in bounded
storage, publish snapshots and print outside audio. Measure profiler overhead.
Preserve 44.1 kHz synthesis, 64-frame refills, 68-frame codec callbacks
and 16-sample control timing. A longer 104-frame callback hit 105% on a
switch and coincided with dropped panel characters.

| Kits step | Pattern | USB | Average | Peak | Spare at peak |
|---:|---|---|---:|---:|---:|
| 1 | EFM Pulse | play 17 | 22% | 26% | 74% |
| 2 | PI Groove | play 18 | 28% | 31% | 69% |
| 3 | Stress 16 | play 19 | 78% | 89% | 11% |
| 4 | EFM FX | play 20 | 41–42% | 54% | 46% |
| 5 | PI FX | play 21 | 47–49% | 68% | 32% |
| 6 | FX Eight | play 22 | 76% | 96% | 4% |

For comparison start cold and play 22 → 17 → 20 → 18 → 21 → 22 → 19 →
22 → stop. Keep tempo, volume and panel activity consistent. Capture multiple
10-second windows, separating first start, transitions and steady playback.
Also verify by ear at low volume. USB counters cannot detect every audible
defect. Investigate the garbled startup line if reproducible.

#### Result, 14 December 2026

`make PROFILE=1` (with the usual arguments) builds `build-profile/md_panel_beat.bin`,
which prints `prof|` lines every 10 s: per track voice, modulation, filter
(including resonator), insert, AMP and mix, then the shared stages, in
hundredths of a percent. `worst` breaks down the single slowest render.
Sound is identical with the profiler on or off (desktop). On the board it adds
0–2 points to the average and up to 5 to a peak. Normal builds contain none of it.

Measured on the owner's board in the kit order above, steady windows after the
first, as percent of real time:

| Stage | EFM Pulse | PI Groove | Stress 16 | EFM FX | PI FX | FX Eight |
|---|---:|---:|---:|---:|---:|---:|
| Voices | 13.3 | 17.6 | 58.4 | 13.3 | 17.7 | 27.3 |
| Filter and resonator | – | – | – | 10.1 | 10.3 | 19.8 |
| Insert (drive, rate, bits) | – | – | – | 4.9 | 3.9 | 8.5 |
| Modulation | – | – | – | 1.4 | 1.5 | 2.9 |
| AMP | 2.6 | 2.6 | 10.5 | 2.6 | 2.6 | 5.2 |
| Pan and mix | 0.6 | 0.7 | 2.7 | 1.1 | 1.1 | 2.3 |
| Delay and reverb | 5.1 | 5.2 | 5.2 | 5.3 | 5.4 | 5.4 |
| Master | 0.4 | 0.4 | 0.4 | 4.0 | 4.8 | 4.7 |
| Triggers and setup | 0.1 | 0.4 | 0.4 | 0.1 | 0.4 | 0.3 |
| Sum | 22.2 | 26.9 | 77.6 | 42.9 | 47.8 | 76.4 |

Resampling to 48 kHz adds about 1 point per callback.

Voice cost per track: EFM BD 6.3–6.6; TRX CL 5.2–5.8, PI BD and SD 5.3–5.8,
TRX CB 5.3, PI MT 5.1; TRX SD 4.2, TRX BD 3.9; the rest 1.3–2.7. Averages
are close to the slowest render, so voices cost nearly the same between hits.
A filter costs about 2.0 per track; the modal (EFM XT) and string (PI MT)
resonators add about 1.9 each, estimated from tracks without one. Since 16 December the
delay models (string, tube, chord) skip the pitch-glide arithmetic while the pitch
holds (identical output), and Seed builds (`MD_VOICE_TRIM=1`) run MODAL's eight
modes as direct-form band-passes, about 77 instructions a sample, which should be
roughly a third cheaper. Neither is measured on the board yet.

What this says, in order of gain against risk:

1. **First-note peak.** After a kit change FX Eight peaks at 94–96% (96–99%
   profiled) against 86–87% steady. In those renders each starting track
   spends 10–14% in modulation instead of 0.35%. A waiting slot only counts
   LFO samples (`Chain::advance`), and `Lfo::catch_up` works through all of
   them at the first note. Fixed: waiting tracks now
   keep their LFOs current.
2. **Filters**, 26% of FX Eight and the largest cost that grows with effects.
3. **Voices**: start with EFM BD and TRX CL, which cost at least as much as
   the PI voices named below.
4. **Sends and master**, 10% of real time in FX Eight, independent of tracks.

#### After the first optimization round, 14 December 2026

Same board, kit order and stages. The table above is the starting point. Load is
from the normal build, stages from the profiled one, steady windows.

| | EFM Pulse | PI Groove | Stress 16 | EFM FX | PI FX | FX Eight |
|---|---:|---:|---:|---:|---:|---:|
| Load, average | 18 | 20 | 50 | 34 | 36 | 55 |
| Load, peak | 21 | 23 | 63 | 40 | 43 | 65 |
| Voices | 10.3 | 12.1 | 37.6 | 10.4 | 12.3 | 17.7 |
| Filter and resonator | – | – | – | 6.9 | 6.8 | 13.9 |
| Insert | – | – | – | 4.3 | 3.1 | 7.2 |
| AMP | 1.0 | 1.0 | 4.0 | 1.0 | 1.0 | 2.0 |

Before, FX Eight peaked at 86–87% (94–96% on its first notes, now 68%) and
Stress 16 at 88–89%.

- **Sine table.** TRX BD, SD, CB, CL and RS read a 128 KB sine from SDRAM, about
  200 cycles per read. `MD_TRX_B2_SINE_SPLIT` copies it to internal RAM: TRX CL
  4.5 to 1.2, TRX CB 4.4 to 1.6. This leaves about 21 KB of AXI SRAM.
- **Voices.** EFM BD 6.3 to 3.3; TRX BD 2.9 to 1.6; PI BD, SD and MT to about 3.5. Raw float output
  is identical to before (300–400 random desktop runs per voice).
- **Compares.** A float compare costs about 7 cycles, other float operations 1.5,
  a double multiply 5.4. Prefer `fast::min`, `max`, `clamp` and `floor`.
- **Filter.** Both oversampling passes are one state step. This is the only change
  that alters normal output: at most 3 steps of 16 bits in the three FX kits, 90 dB
  below the signal. The owner chose to keep it without a listening test. Commit
  `cd47e93`.

What is left is spread out, with no single large waste found:

- **PI BD**, cycles per 32-sample block (11,300): modes 3,325, smoothers 1,930,
  excitation 1,460, coefficients 1,400, coupling 1,300, body 545. Running the PI
  code from ITCM instead of AXI SRAM saved under 0.5 points on Stress 16. Not kept.
- **EFM BD** (3.3) is double-precision math. Single precision would change its sound.
- **Filter**, cycles per track: control step 465 every 16 samples, both filters
  about 55 per sample at best.
- **Sends** 5.3, the same in every kit.

Sleeping quiet tracks (section 3) is the next step that can save much more.

### 3. Reduce work on quiet tracks

The player already skips inactive tracks and delays new FX slots until
the first note. Extend this to gaps between hits. Prototype one machine
with a known end of decay. Compare always-running and sleeping renders.

- Playing and decaying tracks run normally.
- During tails, keep every stage that can still produce output or feed
  another stage. Keep shared delay and reverb alive.
- Sleep only after proving the track is quiet. Advance timing, oscillator
  phase, random state, LFOs, gates and queued events as required.
- Wake at the exact sample of a hit or parameter change. Test long rests,
  retriggers, locks, stop/restart, slot reuse and different block sizes.

Expect the largest benefit on sparse patterns. Simultaneous hits still
need separate peak optimization.

#### Result: sleeping voices, 14 December 2026

All 19 voices rest between hits (`reference/machines/common/md_sleep.h`), in one
of two ways:

- **Exact:** TRX BD, CH, OH, CB, CL, RS and XT, EFM SD, HH and XT. They sleep once
  the envelope is exactly zero and the filters have settled. Noise and oscillator
  phase still advance. Asleep they cost 1–8% of awake (desktop).
- **Frozen:** TRX CP, SD, MA and CY, EFM BD, PI BD, SD, MA and MT. Exact output
  would keep most of their work going, so everything but the control clock stops
  and the next hit goes on from there. CP, SD and MA freeze at exact silence, the
  others below -90 dB (CY and PI after 23 ms of that). Frozen they cost 1–3% of
  awake (desktop).
  Since 15 December PI-SD keeps its noise running while frozen, so its next hit
  is no longer the same after any rest; its loudness stays within 0.2 dB of the
  always-running voice (it was up to 1.6 dB off after a 4 s rest). The other
  thirteen MD voices, outside this player, are in the
  [voice bench](../voice-bench/README.md).

Desktop checks (`tests/voice_sleep_test.c`): the exact voices equal always-running
copies over about 240 million samples each. A frozen voice's first hit is exact, it
leaves out at most 1.3 steps of 16-bit audio, and the next hit is the same after
any rest. Over 200 hits each at default and at random knobs, mean loudness stays
within 0.04 dB of the always-running voice.

The owner chose freezing over exact output and heard no difference in A/B tests of
all frozen voices and three beats (desktop renders, 14 December 2026).

#### Board result: sleeping and resting together, 14 December 2026

Audio load on the owner's board (profile builds, panel screen off), from before any
voice slept to resting voices and effects. Stopped is after the tails are gone.

| Beat | Playing, average | Playing, peak | Stopped, average |
|---|---:|---:|---:|
| FOUR FLOOR | 31 to 19% | 37 to 31% | 30 to 10% |
| BOOM BAP | 30 to 14% | 34 to 18% | 30 to 10% |
| EFM PULSE | 18 to 16% | 22 to 21% | 17 to 8% |
| PI GROOVE | 20 to 20% | 24 to 23% | 19 to 8% |
| STRESS 16 | 51 to 45% | 64 to 60% | 48 to 12% |
| EFM FX | 35 to 32% | 40 to 40% | 31 to 11% |
| PI FX | 37 to 36% | 44 to 42% | 33 to 11% |
| FX EIGHT | 56 to 50% | 66 to 61% | 50 to 13% |

Voices that a beat does not use cost 0.24–0.38% each, against 0.9–2.4% before.

The normal build agrees while switching between kits for 5 minutes: STRESS 16 peaks
at 59% and FX EIGHT at 61%, first notes included, without a reset or bus error.

#### Result: resting track effects, 14 December 2026

On FX kits the filter, drive, pan and mix stages of a track stop once its voice is
silent and nothing above -90 dB has left the drive stage for 23 ms. The LFOs and
the AMP envelope keep time. A hit wakes the track at its exact sample. In the other
kits a track whose AMP has closed skips AMP and mix, which covers the unused TRX
tracks of beats 1–16. Delay and reverb always run.

Desktop (`tests/panel_beat_test.cpp`, against a player without resting, at normal
tempo and 60 BPM and across a stop): beats 1–19 are exactly the same, the FX kits
differ by at most 0.1 of a 16-bit step. Share of track time at rest while playing:

| Beat | Normal tempo | 60 BPM |
|---|---:|---:|
| EFM FX | 13% | 29% |
| PI FX | 0% | 6% |
| FX EIGHT | 15% | 36% |

Not covered: a PI MA grain that arrives after the effects went to rest, which these
beats never produce. Board results are above.

Patterns are free to change, so what matters is how a voice behaves when left
alone. Seconds from one hit until it stops changing for good (desktop, default
knobs, then the median of 60 random settings):

| Voice | Default | Random | Settles at |
|---|---:|---:|---|
| TRX BD, SD, CH, MA, RS, XT | 0.1–0.5 | 0.3–1.4 | zero |
| TRX OH, CY | 0.8, 1.7 | 1.1, 2.7 | zero; 31% of OH settings ring on past 20 s |
| TRX CP, CB, CL | 0.2–0.4 | 0.2–0.6 | a tiny constant, sometimes zero for CL |
| EFM HH | 0.3 | 0.9 | zero |
| EFM SD, XT | 0.3–0.4 | 0.7–0.9 | zero or a tiny constant |
| EFM BD | 6.6 | 13.6 | zero; below -100 dB after 0.7 and 1.5 |
| PI MA | over 20 | 0.9 | below -100 dB after 0.2 and 0.7 |
| PI BD, MT | over 20 | over 20 | residue; below -100 dB after 1.8 and 1.2 at default |
| PI SD | over 20 | over 20 | stays above -100 dB |

These were measured before any voice froze. Sleeping lowers the average only: the load with every track sounding stays the limit.

Beats 1–16 also run all eleven TRX tracks, including those without a single hit.

### 4–5. Optimize measured hotspots

These ranges are rough planning estimates from the discussion. They overlap,
have different denominators and should never be summed or reported as results.

| Candidate | Possible reduction | Scope |
|---|---:|---|
| Sleep quiet voices and tails | 10–35% | Typical pattern CPU |
| PI voice loops | 10–25% | PI processing |
| Interleave independent filters | 10–25% | Filter processing |
| Reuse equivalent modulation calculations | 10–30% | Modulation |
| Optimize drive curves | 10–25% | Drive |
| Code and data placement | 3–10% | Overall |
| Delay and reverb | 10–25% | Shared sends |
| Compiler and instruction tuning | 2–8% | Overall |

Profile PI BD, SD and MT first. Preserve the existing filter response and
independent per-track state. Try interleaving filter arithmetic before
changing algorithms. Historical filter cost near 2% per track would imply
32% across 16 active filters. Recheck on this build. A/B any audible
change with the owner, especially drive, oversampling and reverb.

After the first round: ITCM 91.78%, SRAM 95.85%, DTCM 58.76%.
Seed image 3,004,344 bytes. Linker usage at baseline was ITCM 95.39%,
DTCM 58.76%, SRAM 83.55%, D2 68.31%, D2 DMA 50%, SDRAM 4.03% and QSPI
36.97%. Measure stack high-water marks before using the roughly 53 KB
unallocated DTCM. Rank hot code by cycles saved per ITCM byte. Move cold
code out before adding more. Check the linker map and report size changes.

### 6–7. Scale up and verify stability

Aim for 16 independent tracks. Increase full-chain load from 8 to 10, 12,
14 and 16. Stress 16 currently uses AMP and shared sends only after the
voices. FX Eight uses fixed presets and selected resonators. Neither
establishes that all effects can run on all 16 tracks.

| Hypothetical 16-track full chain | Estimated average CPU |
|---|---:|
| Before further changes | 130–150% |
| 20% reduction | 104–120% |
| 35% reduction | 85–98% |
| 45% reduction | 72–83% |

This rough extrapolation suggests exploring 40–50% savings. Shared costs,
voice selection and simultaneous starts make linear scaling unreliable.
Target roughly 70–75% average and peaks below 90% for working headroom.

Run three workloads at each track count. Use a musical pattern with gaps,
a dense pattern with modulation and parameter locks, then simultaneous
hits with every expensive stage active. Soak-test kit switches, tempo
changes, stops and restarts alongside animated screens and button input.
Record duration, deadline misses, audible glitches, UART loss and bus errors.

Run `firmware/scripts/check.sh native` from the repository root. Compare
renders against the baseline, including reset, duplicate voices and chunk
invariance. Follow [firmware rules](../../CLAUDE.md) and the build steps
above. Keep private tables and binaries out of Git. Flash only when
authorized. Make small commits per verified change. Report desktop and
board results separately, with before/after averages, peaks and relative
CPU reduction calculated as 100 × (old − new) / old.

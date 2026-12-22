# 8W8 TR-808 voice circuits

Source: https://github.com/athousanddetails/schwung-8W8/tree/1dbef27e13a6c63cb1fc078dd9b4d86172237c51 (`src/dsp/`)

**8W8 by A Thousand Details - https://github.com/athousanddetails/schwung-8W8**

GPL-3.0 with additional terms under section 7: see `LICENSE` and `NOTICE`. The attribution line above must stay unaltered in the source, the documentation and any credits/about/legal screen of a product that contains this code, and modified versions must be marked as changed and not presented as the original. As long as the firmware is not distributed, GPL-3.0 asks nothing more; distributing a firmware image that contains this code means offering its complete corresponding source under GPL-3.0.

## What was imported, and how it was changed

Only the voice headers: `w8_dsp.h`, `w8_circuit_common.h`, `w8_shape.h` and the `w8_*_circuit.h`/`w8_rim.h` circuits. The Schwung plugin wrapper, engine, parameter tables, send FX, master stage, UI and tools are not imported; `src/core/tr808_lane_table.h` copies the pot ranges/defaults (`w8_params.h`), base notes, kit trims and velocity gain (`w8_engine.cpp`) it needs, and `src/core/tr808_lane.inc` follows `w8_trigger`/`voice_sample` for one lane.

The headers are **modified**: `tools/vendor_8w8.py <checkout>` converts them to single precision (code `double` to `float`, float literals suffixed, libm calls to their float versions, `tanhf` to the Padé approximation in `w8_fastmath.h`, which is an md-controller file) and marks each file as changed. Re-run it to update to a newer upstream; do not hand-edit the converted headers.

## Differences from 8W8 as a kit

- One machine per instrument, on its own track: there is no shared kit bus, send reverb/delay, master drive/comp or volume pot (the default volume is folded into the level), and the CH/OH choke does not exist across tracks.
- Each metal voice (CB, CH, OH, CY) owns its six-oscillator bank, and the bank only ticks while that voice sounds. 8W8 free-runs one shared bank; here hits still differ because the bank's drift/jitter random walk carries on from note to note.
- Velocity follows 8W8's line with its Velocity pot at the default (full depth). TRIGGER note offsets the tuned voices in semitones and the metal voices' ratio; RS clamps its band edges below Nyquist when a note pushes them past it.

## Checks

`tr808_test` covers every lane (sounding, bounded, self-silencing, chunk invariance, independent instances, reset, locks, velocity, note tracking). `tr808_upstream_test`, enabled by `MD_8W8_REFERENCE_DIR=<8W8 checkout>`, builds the same lane code against the original double-precision headers and compares all sixteen lanes at defaults, minimum, maximum and a mixed setting, three velocities each: the first 50 ms must match within 45 dB SNR (measured worst 54 dB) and the 10 ms RMS envelope within 1.5 dB over two seconds. Long metal tails drift in phase against the reference (free-running oscillators), which is why the tail is compared as an envelope. These are desktop checks, not Seed measurements.

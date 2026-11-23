# Checks

Native build, CTest and emulator regressions: [firmware README](../README.md#build-and-checks). Display parity: [renderer README](../../simulator/display/README.md). Optional upstream M2K comparisons require the pinned checkout described beside the [vendor source](../vendor-src/mono2k/README.md).

## SuperCollider comparison reference

These checks exercise the retained SC adapter, not the current native controller. Build with `MD_BUILD_SC_PLUGIN=ON` and `MD_VOICE_SET=ALL`; provide SuperCollider headers through `SC_SOURCE_DIR` or `SC_INCLUDE_DIR`.

Add the absolute `firmware/sc` path to `includePaths` in a language config, then run from the repository root:

```sh
sclang -l /path/to/sclang_conf.yaml -D firmware/tests/gen_synthdefs.scd
python3 firmware/tests/run_validation.py --scsynth /path/to/scsynth --plugins /path/to/stock/plugins
```

Classes load at language startup; `executeFile` and `SC_PLUGIN_PATH` do not replace language include paths. The runner compares SC output against `md_render` at 44.1 kHz and block sizes 1/64/128, tolerance 1e-6. Both share `md_voice_instance`, so this checks integration rather than independently proving DSP fidelity.

Additional reference checks:

- `sequencer_test.scd`: model/lock resolution.
- `md_lock_test`: native per-hit latch/restore assertions (built with the full reference set).
- `sequencer_live_test.scd`: live SC transport/resource lifecycle.
- `sequencer_latch_check.py`: SC/native latch audio comparison.
- `startup_check.py`: first-hit locks and linear output gain.

Use `sclang -l /path/to/config` for `.scd` checks; Python audio runners accept `--sclang`, `--scsynth` and/or `--plugins` as described by their `--help`. These require installed SC tools; native tests alone cannot establish SC plugin loading. They do not measure Seed performance.

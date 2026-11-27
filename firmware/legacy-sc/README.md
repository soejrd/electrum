# SuperCollider comparison reference

Retained SC adapter, classes, demos and audio checks. This is not the product path; the native controller and Seed targets do not depend on it. Don't extend it unless asked.

| Path | What |
| --- | --- |
| `voices.json` | Wrapped-voice list; `tools/gen_sc_classes.py` generates `../src/md_voice_registry*.c`, `../src/md_voice_voices.inc` and `sc/generated/` from it |
| `sc/` | SC classes (sequencer, triggers, voices) |
| `examples/` | Demo scripts ([README](examples/README.md)) |
| `scripts/` | macOS/Linux launch/stop scripts for the stress and two-track demos |
| `tests/` | SC validation and latch/startup audio comparisons |

The plugin source (`../src/md_voice_ugen.cpp`) and native helpers (`md_render`, `md_bench`, `md_lock_test`, `mono2k_stat_reference`) stay in the main CMake tree.

## Checks

These checks exercise the retained SC adapter, not the current native controller. Build with `MD_BUILD_SC_PLUGIN=ON` and `MD_VOICE_SET=ALL`; provide SuperCollider headers through `SC_SOURCE_DIR` or `SC_INCLUDE_DIR`.

Add the absolute `firmware/legacy-sc/sc` path to `includePaths` in a language config, then run from the repository root:

```sh
sclang -l /path/to/sclang_conf.yaml -D firmware/legacy-sc/tests/gen_synthdefs.scd
python3 firmware/legacy-sc/tests/run_validation.py --scsynth /path/to/scsynth --plugins /path/to/stock/plugins
```

Classes load at language startup; `executeFile` and `SC_PLUGIN_PATH` do not replace language include paths. The runner compares SC output against `md_render` at 44.1 kHz and block sizes 1/64/128, tolerance 1e-6. Both share `md_voice_instance`, so this checks integration rather than independently proving DSP fidelity.

Additional reference checks:

- `tests/sequencer_test.scd`: model/lock resolution.
- `md_lock_test` (in `../tests/`): native per-hit latch/restore assertions (built with the full reference set).
- `tests/sequencer_live_test.scd`: live SC transport/resource lifecycle.
- `tests/sequencer_latch_check.py`: SC/native latch audio comparison.
- `tests/startup_check.py`: first-hit locks and linear output gain.

Use `sclang -l /path/to/config` for `.scd` checks; Python audio runners accept `--sclang`, `--scsynth` and/or `--plugins` as described by their `--help`. These require installed SC tools; native tests alone cannot establish SC plugin loading. They do not measure Seed performance.

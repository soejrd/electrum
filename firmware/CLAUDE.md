# Firmware

Read [README.md](README.md) (architecture, code ownership, storage, limits) and [requirements.md](requirements.md) (intended behavior, open decisions) before changing behavior. Page designs live in `../docs/firmware/signal/`.

## Build and test

Run from the repository root.

```sh
firmware/scripts/check.sh          # configure + build (MDKIT) + ctest, and compile both board images
firmware/scripts/check.sh native   # configure + build + ctest only
firmware/scripts/check.sh board    # compile the panel and Seed images only
firmware/scripts/check.sh sim      # simulator Python regressions only (needs a prior build)
firmware/scripts/check.sh display  # rebuild + test the shared display renderer
```

The script wraps the commands documented in [README.md#build-and-checks](README.md#build-and-checks). Individual pieces:

```sh
cmake -S firmware -B firmware/build/live -DMD_BUILD_SC_PLUGIN=OFF -DMD_VOICE_SET=MDKIT -DCMAKE_BUILD_TYPE=Release
cmake --build firmware/build/live -j 4
ctest --test-dir firmware/build/live --output-on-failure -R <name>   # e.g. controller, pattern, amp
python3 simulator/tests/native_<area>.py                             # trigger, picker, mute, reconnect, storage, filter, amp, mix_fx, fx_setup
```

- The owner works on the board, not in the emulator ([why and what that means](../CLAUDE.md)). The simulator regressions are optional: run one when a change to shared code could break what it covers and no CTest does.
- Run the emulator with `simulator/start.sh` (macOS; audio through AudioQueue) and open http://127.0.0.1:8766/simulator/.
- Machine catalog changes: `python3 firmware/tools/gen_emulator_catalog.py`, then the display checks. The generator owns `machines.json`, `src/core/catalog.h`, the MDKIT registry and `mdkit.cmake`; do not hand-edit those.
- Display changes: `sh simulator/display/build.sh && node simulator/display/test.mjs` (the WASM build uses Homebrew LLVM/lld; set `WASM_CC`/`WASM_LD` otherwise).
- Which checks to run: any firmware change → `all`; anything touching the snapshot, display bytes or renderer → `display` too. The panel compiles the renderer with `-Werror`, which the desktop build does not.

### Daisy Seed

Seed targets live in `firmware/seed/<target>/` and use libDaisy's Makefile. The toolchain and libDaisy live in the ignored `firmware/vendor/`. The repo path contains a space, which libDaisy's Makefile cannot handle, so build through `/tmp` symlinks:

```sh
ln -sfn "$PWD/firmware/vendor/libDaisy" /tmp/md-libDaisy
ln -sfn "$PWD/firmware/vendor/arm-gnu-toolchain-15.3.rel2" /tmp/md-arm-gnu
make -C firmware/seed/audio-test LIBDAISY_DIR=/tmp/md-libDaisy GCC_PATH=/tmp/md-arm-gnu/bin -j4
```

Report image size and linker RAM usage after a Seed build. **Flashing replaces the firmware on the owner's board: only do it when asked**. `firmware/scripts/flash-board.py` does the whole job over USB-C; when a permission check refuses it, give the owner the command. A compile is not hardware evidence.

## Rules

- Real-time safety: only the audio owner mutates `Instrument`; hosts read published snapshots. No allocation, locks, file/flash/network I/O or logging inside rendering. Controller commands go through the bounded SPSC queue.
- Rendering must be chunk-size invariant. New machines need independent per-instance state; test duplicate instances, assignment/reset, source/trigger locks, gate release and callback-size independence.
- `MDKIT` needs the private tables in `reference/out/`. Never fabricate, regenerate or commit replacements for them. `PANEL` and `EFM_BD` voice sets build without them.
- Keep the existing MD/M2K engines and their internal processing cadence. Imported code stays in `vendor-src/` with its license and pinned provenance beside it.
- Pattern JSON format changes require a deliberate schema bump plus migration and tests (see README "Pattern storage").
- Desktop ABI/display bytes are not the final panel UART protocol.
- When a task changes current capabilities or limits, update the owning section in `README.md` (and `TASKS.md` acceptance if relevant) instead of adding new status files.

# Shared display renderer

`source.c` renders a 128×64 monochrome framebuffer in portable C. The browser calls the same implementation through WASM. No hardware driver is included; G0B1 execution remains unvalidated.

## Add a screen

1. Add a stable view ID in `source.h` and portable Controller selection in `firmware/src/core/controller.h`.
2. Project the required semantic presentation data in `simulator/native.py`. Do not send musical decisions back from the renderer.
3. Add a view definition/renderer in `source.c`. SOURCE/TRIGGER share parameter-grid helpers; settings/list screens should get their own layout using common drawing helpers.
4. Extend `test.mjs` with representative/invalid states, rebuild WASM and run native/WASM parity checks. Let the owner check legibility in the browser.

State v4 is 50 bytes, documented in `source.h`: byte 39 is loop count, byte 40 is view ID (0 SOURCE, 1 TRIGGER, 2 PICKER), bytes 41–42 are picker folder (255 root) and voice cursor; bytes 43–44 are MD family and focused column. Unknown versions/views produce diagnostics. Legacy v2 SOURCE and v3 page-in-byte-39 inputs remain readable. This local display contract is not a selected UART protocol.

`browser.js` packs state and paints framebuffer bytes; it contains no layout rules. `generate_metadata.py` generates `metadata.h` from MD `firmware/voices.json` plus FM metadata in `firmware/machines.json`. Do not hand-edit generated metadata. `font.h` is local bitmap data. Frame byte `(y>>3)*128+x`, bit `y&7`; 1024 bytes total.

From repository root:

```sh
sh simulator/display/build.sh
node simulator/display/test.mjs
```

Build requires LLVM WASM/ARM backends and wasm-ld (paths overridable in build.sh). It produces native/WASM and an earlier Cortex-M33 compile-only artifact, not G0 firmware. Tests compare native/WASM bytes, determinism, output guards and ASan/UBSan. `review.html` is an optional owner preview. Generated previews are evidence, not live screen implementations.

[Historical validation and hardware budgets](../../docs/archive/pi-prototype/display-reference.md).

Window composition follows base-view rendering. Bytes 45–49 are window ID (0 none, 1 MUTE), muted mask and prepared toggle mask (two little-endian uint16s). Windows do not replace view IDs.

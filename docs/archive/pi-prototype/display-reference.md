Historical reference; relative paths describe the original directory. Current development instructions are in the owning subtree README.

Current native emulator uses display state **v4**, 41 bytes: bytes 0–39 retain presentation fields, byte 39 is the loop counter, byte 40 is view ID (0 SOURCE, 1 TRIGGER). Legacy v2/v3 inputs remain supported. SOURCE/TRIGGER use shared parameter-grid drawing with explicit view definitions; unknown views return a diagnostic. The following v2 reference contract and hardware budgets are historical context.

# S3: one shared SOURCE renderer

> **26 October 2026 target update:** production display MCU is G0B1RCT6 (Cortex-M0+). Native/WASM/Cortex-M33 results below describe the existing renderer build; they do not prove an M0+ firmware build or execution. Reuse the C renderer and validate it in the G0B1 scaffold.

## Launch and inspect

From the repository root, use the unchanged S2 launch command:

```sh
simulator/start.sh
```

Open **http://127.0.0.1:8766/simulator/** for the live panel, or **http://127.0.0.1:8766/simulator/display/review.html** for enlarged native-pixel comparisons with both supplied SVG/PNG. Ctrl-C in the launch terminal stops the application/bridge; browser closure still leaves the application's audio running. The checked-in 3.3 KB `source.wasm` makes normal launch require no new compiler or package installation.

## Artwork interpretation and visual decisions

`reference/md-display-01.svg` and `.png` are both 128×64: their complete image is OLED content, without a surrounding presentation or bezel. Both are preserved unchanged. The reference is never used as the rendered SOURCE background.

The renderer follows the reference geometry:

- Sidebar x=0..23: inverted track 01..99 at y=0..13, black separator at 14, inverted two-line machine identity at 15..27, separator at 28. Meter section at 29..63: wide volume well x=1..10, narrow delay well x=13..16 and reverb well x=19..22. Filled send meters use an actual one-bit checker pattern, not grayscale.
- Header: title x=26, y=1; inverted bar counter x=96..110 and tempo x=112..127, both y=0..6.
- Eight 17×17 ring silhouettes centred at x=38/64/90/116, y=20/48. Labels begin at y=31/59. Metadata's longest labels (RAMP/RDEC/MFRQ/MDEC/BUMP/BENV/SNAP/TONE/TUNE/CLIP) are four glyphs, 19 pixels, and fit within 24-pixel label regions.

Deliberate deviations from the static artwork:

1. Actual EFM-BD and TRX-SD labels replace the repeated `PITCH` placeholders and the reference's isolated `12`. Full potentiometer needles remain inside the rings, with a 270-degree sweep from bottom-left through top to bottom-right.
2. While changing an A–H control, its name becomes the edited number in an inverted label, for **two seconds after the most recent detent**. The application owns this expiry and supplies `selectedParameter=255` when it ends. The ring also shows that last edited value during the transient overlay, then returns to the application-resolved view. Stored lock values can therefore be inspected even while locks are bypassed. An enabled stored lock inverts the full knob tile, matching the supplied image; bypassed locks leave the knob normal. There are no lock badges. All base/stored/effective values remain separate in the table. There are no numbers inside the circles.
3. The application has no pattern name. The same header slot shows `SOURCE`; no pattern naming or persistence was added. When editing a held step, the spare title area shows `S 1`..`S 16`; otherwise a small triangle shows playing transport.
4. Owner confirmed the counter means bar `n:8`. The current application has a one-bar/16-step pattern. While playing, the adapter derives an **eight-repetition display counter** from its existing TempoClock beats (`floor(beats/4) mod 8 + 1`); it does not add musical bars, another clock or pattern length. Stopped/unavailable shows `-:8`. The reference's example header is illustrative, not an eight-bar pattern implementation. The clock resets on the existing start behavior.
5. Owner confirmed the three bars mean volume/delay send/reverb send. These have no state/controls in the current SOURCE slice. Live frames show empty wells with unavailable dashes; a gallery fixture explicitly illustrates solid/dithered levels. MASTER has not been wired to audio, and delay/reverb have not been invented.
6. A small original 4×5 label font and 3×5 numerals reproduce the pixel typography's weight and scale, not every outline of its unnamed source font. Track numerals are 2×. Fractional SVG edges/gray fringes are replaced with exact binary pixels. Tempo is shown as integer BPM in its three-digit slot (tenths are retained in semantic state, display truncates the fractional part).

## Shared code and output adapters

`source.c`, `source.h`, `font.h`, `metadata.h` are freestanding C99: integer-only, no heap, libc calls, graphics dependency, musical model, input handling or hardware calls. `md_source_render(state, framebuffer)` reads an explicit presentation state and overwrites **all 1,024 bytes**. `generate_metadata.py` gets IDs, machine family/role and stock labels from the authoritative `firmware/voices.json`; nothing is renamed to make the mockup fit. `font.h` is hand-authored local bitmap glyph data, under the accompanying MIT license, with no downloaded/system font dependency. User artwork remains under its owner's existing terms.

`build.sh` builds this exact C implementation natively, as WebAssembly, and as an ARM Cortex-M33 object (Pico 2/RP2350's Arm target). `browser.js` only packs presentation state, calls the WASM renderer and unpacks the monochrome bytes into Canvas ImageData. It contains no font/layout/lock rules. C rendering does not run in Python or on a Pi before sending images to the browser. A G0B1 adapter can call the same function with a local 1 KB buffer and hand its pages to a display driver; no GPIO, scanning, I²C driver, SDK startup or firmware image is included in S3.

Framebuffer packing: upper-left origin, x increases right, y increases down. Byte index = `(y >> 3) * 128 + x`, bit = `1 << (y & 7)`. Eight vertical pages of 128 columns; bit 0 is the upper pixel of each page. 1 = white, 0 = black. Buffer length is exactly 1024. This is a local buffer convention, **not a selected H743→G0B1 UART packet**; controller orientation/column offsets may require a hardware adapter.

Canvas intrinsic dimensions are exactly 128×64. Both previews use integer CSS sizes and `image-rendering: pixelated`; the output adapter also disables `imageSmoothingEnabled`. No SVG/image/text scaling is used to create SOURCE pixels.

## Semantic display-state contract, version 2

`panel.scd` builds `snapshot.display` from the existing application API. This object contains no pattern/trig array and can be sent as semantic presentation state to G0B1. Held-step values come from `seq.effectiveValues`; stored locks and base are separate read-only inputs. Selection tracks the last edited encoder for two seconds and has no musical effect. Local ABI version 2 reuses byte 5 for the transient edited value; playhead remains in application snapshots, outside the renderer ABI. A disconnected browser supplies an explicit disconnected presentation state and clears the old frame.

| JSON field | Meaning | Local byte ABI |
| --- | --- | --- |
| `v`, `connected` | version 2; valid connection | 0, 1 |
| `track`, `machineId` | 1-based track; inventory ID 32/17 | 2, 3 |
| `playing`, `selectedValue` | transport; transient last edited value 0..127 | 4, 5 |
| `selectedParameter`, `editStep` | index 0..7; held edit step 0..15; 255 none | 6, 7 |
| `locksEnabled`, `lockMask` | global bypass flag; bit i = stored lock on displayed step | 8, 9 |
| `bpmTenths` | BPM × 10; uint16 little endian | 10..11 |
| `base[8]` | track base values, 0..127 | 12..19 |
| `stored[8]` | stored locks; 255 if absent | 20..27 |
| `effective[8]` | application-resolved displayed values, 0..127 | 28..35 |
| `levels[3]` | volume, delay send, reverb send; 0..127 or 255 unavailable | 36..38 |
| `loopBar` | displayed repetition 1..8, 255 unavailable | 39 |

The 40-byte ABI is for C/WASM tests and local memory access, avoiding struct alignment and endianness surprises. It is not a committed UART wire format. Version/unknown machine errors render diagnostic text and return an error code. Fonts and metadata stay compiled/local on the renderer side; they need not be resent per update. The existing browser snapshot transport still includes S2's full inspection state on localhost; only the `display` projection belongs to this presentation contract.

## Transport budget — assumptions, not a finalized protocol

Current hardware uses **3.3 V crossed UART** between H743 and G0B1; exact pins, baud, framing, packet format and refresh rate remain unselected. No STM32 UART measurement exists. For an explicit planning example, assume **115200 baud, 8N1**, giving 11,520 bytes/s **per direction**. A hypothetical full semantic update of 40 payload + 12 envelope/sequence/CRC bytes = 52 bytes:

| Update rate | Bytes/s panel-bound | UART capacity | Wire time/update |
| --- | ---: | ---: | ---: |
| 10 Hz | 520 | 4.5% | 4.51 ms |
| 20 Hz | 1040 | 9.0% | 4.51 ms |
| 50 Hz | 2600 | 22.6% | 4.51 ms |

For comparison only, 1024-byte frames + the same 12-byte assumed envelope at 20 Hz would require 20,720 bytes/s, ~180% of that rate. **No Pi-rendered framebuffer transport was added.** Controller inputs use the other full-duplex direction; e.g. 100 twelve-byte events/s would occupy 1200 bytes/s (10.4%) there. Actual framing, retries, priority, pacing and clock observations need their own validation.

The G0B1 drives the OLED over I²C; the matrix is scanned directly without an expander. Bus frequency and refresh remain to validate. Assuming a future 400 kHz bus, 1024×9 bits is already ~23 ms before address/commands, ~46% of bus time at 20 full frames/s. At 100 kHz it is ~92 ms/frame, making 20 Hz full refresh impossible. Rendering ownership is G0B1-side; dirty pages/rate limiting and matrix scan scheduling must be decided/tested with the real module. These are budgets, not driver implementation or hardware validation.

## Rebuild and verify

Existing compiler choices inspected: repository C99/CMake tooling and voice metadata; no display library, pixel font or Pico SDK implementation existed to reuse. This adds no runtime graphics dependency. Rebuild requires an existing LLVM compiler with WASM/Arm backends and `wasm-ld`; on this Mac these were already installed via Homebrew:

```sh
simulator/display/build.sh
node simulator/display/test.mjs
```

`CC`, `WASM_CC`, `WASM_LD` override compiler/linker locations. Equivalent Pico build: compile `source.c` with the target's C99 compiler and include this directory; `build.sh` uses `--target=arm-none-eabi -mcpu=cortex-m33 -mthumb -ffreestanding -fno-builtin`. No SDK dependency is needed to compile the renderer. Native executable checks use the host compiler's AddressSanitizer and UndefinedBehaviorSanitizer. `fixtures.json` is generated by `make_fixtures.py`, explicitly example display states, not a second pattern model.

Actually verified:

- 1008 fixed/seeded-fuzz states: native and WASM output byte-for-byte identical; repeated rendering deterministic; output guard bytes intact; AddressSanitizer/UndefinedBehaviorSanitizer pass.
- Browser Canvas bytes match native frames for all eight review cases; strict opaque black/white pixels, exact dimensions, integer 4× scale and smoothing disabled. Live simulator consumes 40-byte presentation state and a 1024-byte C-rendered framebuffer.
- EFM-BD/TRX-SD, all real labels including longest four-character labels, values 0/127/three digits, base/selected/locked/bypassed states, all eight locks and disconnected view. All inverted knob tiles fit inside x=127.
- Re-ran the live S2 interaction suite with the shared renderer: track/step isolation, all eight SOURCE edits, held locks, bypass, blur/cancel/offline release, reconnect and start/stop. Application-owned parameter selection and the advancing eight-repetition counter also passed. A fresh 7.233 s stereo recording remained non-silent in each complete 500 ms window across browser freeze/closure. Physical-event/geometry checks passed at 1440/1000/390 px; gallery output also checked at 2× on narrow viewports.
- Cortex-M33 object compiled with no unresolved symbols. Object sections: see `llvm-size source.pico.o` for current text/rodata size; 1064 bytes static buffers (40-byte state + 1024-byte framebuffer), zero initialized mutable data. This is compilation/object inspection, **not an executed Pico build, linked SDK firmware or physical OLED validation**.

With the S2 bridge running and optional Playwright/Chrome installed:

```sh
NODE_PATH=<directory-containing-playwright> node simulator/display/browser-test.cjs
```

The S2 integration test (`simulator/tests/s2.cjs`, fresh application required) and physical input/geometry test (`simulator/verify.cjs`) remain the regression checks. Browser snapshots still poll at ~10 Hz, independent of musical scheduling.

Hardware-dependent questions left open: actual OLED white/yellow, orientation/column offsets and initialization, bus timing/shared scanning budget, legibility and contrast of inverse text/knob tiles, final selection/lock visual approval, actual volume/send state, and whether an eight-bar musical pattern should eventually replace the eight-repetition display counter. No S4 work is included.

Owner-confirmed panel modes: RECORD toggles step editing and its red LED. Default buttons select tracks and LEDs pulse for 150 ms on actual dispatched trigs, observed through `MDPanelFeedbackSink` without altering the delegated audio block. There are currently two tracks. Held steps are cancelled on either mode transition, including holds from other browser sessions. P-lock gestures are available only in record mode. Record mode is independent of transport and lock bypass.

After the mode/needle revision, `simulator/tests/modes.cjs` verified default selection without trig edits or p-locks, RECORD toggle/LED, record-mode trigs and locks, cancellation of a held step on exit, stored-lock preservation, both dispatched track-hit indicators, and expiry of the numeric overlay after two seconds. The existing S2 suite runs in record mode. `make_previews.py` optionally regenerates the static contact sheet from tested native frames using Pillow (development artifact tooling only).

Record-mode step taps shorter than 0.5 seconds toggle the trig. Holds of 0.5 seconds or more are inspection/lock gestures and never toggle it on release. Disabling a trig clears every stored lock on that step through the existing `clearLocks` application API; enabling it later starts clean. Wheel scrolling was reversed per owner feedback (positive delta increases the value). `simulator/tests/holds.cjs` verifies these cases.

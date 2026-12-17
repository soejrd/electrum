# OLED playground

Plain HTML/CSS/JS prototyping bench for the 128×64 monochrome OLED (2.42"). No build step, no dependencies:

```sh
python3 -m http.server 8000      # from the repository root
# open http://localhost:8000/simulator/playground/
```

Tabs: **Screens** (every existing firmware view, live, with machine/parameter/lock/window controls), **Page dials** (dial options side by side on the real page for the page still being designed, now the new FX layout from `lib/fxdials.js`, which draws its own labels because the firmware FX view still has the old layout; FILTER/RESONATOR/AMP are decided and left this tab, their choices persist in localStorage and the Screens tab draws them), **Dial lab** (the new control variants, the chosen LFO/filter/resonator page dials and the remaining firmware artwork, integer tweens, drop them into a real SOURCE page) and **Menus & overlays** (the machine picker, drawn by the firmware's own renderer `lib/ui.js` = `display/ui.h`, with its TABS / CAROUSEL interaction from `lib/picker.js`; the navigable SETTINGS prototype and the BURST boot from `lib/system.js`, the boot drawn by `lib/ui.js`: project save / save as / load / rename / manage slots, pattern clear-save-reload, MIDI and SYSTEM options, confirm/progress/toast flow; plus the machine picker, mute / accent / slide overlays, settings list, value popup, confirm, toast, edit HUD, page slide, screen transitions, step grid).

## SEQ page (the emulator uses the firmware port, `firmware/src/core/seq_editor.h`)

The **Page dials** tab opens on **Sequence**, the SHIFT+TRIGGER page for the selected track's 16 steps (`lib/seqpage.js` drawing and generators, `seq-tab.js` bench). Encoder A selects the mode (EUCL, GRID, XFRM, PRST); the other slots are the mode's controls. Controls only edit values until YES writes the steps; a double YES switches LIVE on (every move writes) and off again; NO undoes. PRST is one list like LFO DEST. The OLED draws no step strip: the 16 step buttons' LEDs already show steps and playhead (the bench shows them as LEDs). The pure logic (generators, preset library, the editing model) lives in `display/seqmodel.js`, shared with the emulator (SHIFT+TRIGGER), where the C renderer draws the page from state bytes 92..105. Per-step trig types (RTRG, RATE, MICR, GATE) belong on TRIGGER E-H and are not part of this page.

## Pixel-faithful by construction

- `lib/fb.js` is a 1024-byte framebuffer with the exact layout of `simulator/display/source.c` (`byte (y>>3)*128+x`, bit `y&7`). Primitives mirror the C helpers: `pixel`, `rect`, `line` (= `dial_line`), `ring` (= `dial_ring`), `text`, `invert`. Use `idiv()` where C divides ints.
- `lib/font.js` is `font.h`; `lib/metadata.js` is generated from `display/metadata.h` (`node tools/sync-metadata.mjs`).
- `lib/dials.js` ports `dials.h`; `lib/screens.js` ports `render_view()` and the overlays and takes the same state ABI (87 bytes, 107 with the v6 extension; see `display/source.h`).
- `lib/final.js` is the reference for what the emulator shows (base `v2long` frame, page dials, LFO page, SEQ page, toast, 107-byte state). `tools/parity.mjs` renders ~15,000 states (every view, selections, locks, frame times, SEQ modes, junk bytes) with both that and `display/source.wasm` and requires **0 differing bytes**. Run it after any change to `source.c`, `pages.h`, `seq.h`, `dials.h` or the JS ports (`pagedials.js`, `fxdials.js`, `trigdials.js`, `lfo.js`, `seqpage.js`, `browser.js`).
- The display look (tint, pixel grid, glow) is cosmetic; frames are always plain 1-bit.

## Layout

| Path | Role |
| --- | --- |
| `lib/fb.js`, `font.js`, `oled.js` | framebuffer, glyphs, canvas painter |
| `lib/dials.js`, `screens.js` | ports of existing firmware rendering (parity-checked) |
| `lib/variants.js`, `anim.js` | new dial/control variants; integer tweens (snap/linear/ease/spring), drivers, sin/cos LUT |
| `lib/patterns.js` | menu/window/overlay/transition prototypes (`init/draw/input`) |
| `app.js`, `index.html`, `style.css` | the bench UI |
| `tools/` | `parity.mjs`, `sync-metadata.mjs` |

## Prototype a new thing

- **Dial/control:** add an entry to `lib/variants.js` with `draw(fb, x, y, value 0..127, {t, prev, editing})` drawing into a 24×19 tile. Use only integers and the LUT; it appears in the Dial lab.
- **Menu/window/overlay:** add `{id,name,note,hint,init,draw,input}` to `lib/patterns.js`. `draw(fb, st, t, bg)` gets `bg()` = a real firmware screen frame to draw over.
- **Whole screen:** write a function `(fb, state) => void` in the same style; the Screens tab can host it by adding a view id.

## Porting to firmware

1. Prototype uses the fb API, so translate call-for-call to the C helpers in `source.c` (`fb.rect(...)` → `rect(fb,...)`; `Math` is replaced with ints or the LUT in `anim.js`).
2. Add the view id/state bytes to `source.h` per `simulator/display/README.md` ("Add a screen"), put the drawing in `source.c`/`dials.h`, rebuild WASM and extend `display/test.mjs`.
3. Port `lib/screens.js` changes too and re-run `tools/parity.mjs` so the playground keeps matching the real renderer.
4. Animation clocks: the prototype uses frame time `t`. The real renderer is deterministic and clockless; pass a frame counter through the state ABI when a firmware version needs one.

## Feeding the simulator

The simulator already consumes the shared C→WASM renderer through `display/browser.js`. Two compatible options, both optional and not wired yet:

- Keep WASM as the truth; use the playground only for design. (current state)
- Because `lib/screens.js` is parity-tested, `simulator/app.js` could import `renderState(packState(state))` instead of the WASM when a prototype view should be shown before it exists in C. A new view id would then render from the playground module while hardware/WASM still lack it.

## Locked: track header (left column)

Chosen in `lib/sidebar.js` (`HEADER` constants and `drawTrackHeader()`): 18px wide, no divider line. Track block 12px tall, 2px gap, voice block 13px tall; track number and voice name share a 1px left margin. Volume is a 12-row hollow-end segmented bar (8px wide, rows at pitch 3, 2px tall, bottom row y=62). Send/return are plain 2px vertical bars at x=11 and x=15, filled in 11 steps of 3px from y=61 upward, no empty markers. Port to `source.c` `sidebar()` as `rect`/`pixel` calls with these constants; the 6px recovered at the left lets pages start at x=20.

## Layouts (lib/screens.js `LAYOUTS`)

`renderState(state, fb, layout)`: `firmware` (default, byte-identical to `source.c`, what `tools/parity.mjs` checks), `v2` (locked 18px track header; dial pitch 27 instead of 26, content from x=20, mixer bars on a 14px pitch) and `v2long` (v2 plus 5-letter labels from a demo dictionary). The PICKER view in `v2` layouts is the new macOS-style column picker (roots > families > voices); the `firmware` layout keeps the old picker. The playground tabs default to `v2long`.

## UI conventions (use these primitives everywhere)

`lib/fb.js`: `rrect`/`rframe` (1px corner radius: the four outermost pixels removed), `scrollbar` (checkerboard track, hollow outlined 5px thumb), `textP` (proportional glyphs, constant 1px gap; fixes the font's blank cell columns). Windows use `window_()` in `lib/patterns.js` (hard 2px shadow, rounded frame, inverted title bar).

## LFO page (final design)

`npm run dev` (from this folder, no install needed) serves the playground at http://localhost:5173 with caching off. The **Screens** tab draws LFO 1 / LFO 2 with the final LFO page design from `lib/lfo.js` (`makeLfoScreen()`): SPD half gauge, MULT/MODE value boxes, FADE curve box, DEST section tab with a pop-up destination list while it changes, wave + phase as one wide cycle over encoders E and F, DEP bipolar dial. Sizes live in `LFO`. The new controls also appear in the Dial lab (`lfoVariants`).

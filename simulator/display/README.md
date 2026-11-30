# Shared display renderer

`source.c` renders a 128×64 monochrome framebuffer in portable C. The browser calls the same implementation through WASM. No hardware driver is included; G0B1 execution remains unvalidated.

## Add a screen

1. Add a stable view ID in `source.h` and portable Controller selection in `firmware/src/core/controller.h`.
2. Project the required semantic presentation data in `simulator/native.py`. Do not send musical decisions back from the renderer.
3. Add a view definition/renderer in `source.c`. SOURCE/TRIGGER share parameter-grid helpers; settings/list screens should get their own layout using common drawing helpers.
4. Extend `test.mjs` with representative/invalid states, rebuild WASM and run native/WASM parity checks. Let the owner check legibility in the browser.

State v6 is 87 bytes plus an optional 20-byte extension (107 in total; bytes 87–106 are all zero when absent, so 87-byte senders stay valid: frame time for animated dials, LFO list/phase hints, the SEQ page fields, toast; see `source.h`). View 15 is the SEQ page. `pages.h` holds the page dials, `seq.h` the SEQ page, preset browser and toast. The base v6 layout is: bytes 54–86 append the ASCII pattern name to the original v5 54-byte prefix, documented in `source.h`: byte 39 is loop count, byte 40 is view ID (0 SOURCE, 1 TRIGGER, 2 PICKER, 3 FILTER, 4 RESONATOR, 5 AMP, 6 FX, 7/8 LFO 1/2, 9/10 mixer 1/2, 11 MASTER, 12 COMPRESSOR, 13 DELAY, 14 REVERB, 15 SEQ), bytes 41–42 are picker folder (255 root) and voice cursor; bytes 43–44 are MD family and focused column. Unknown versions/views produce diagnostics. Bytes 50–53 hold application-supplied lower/upper nominal cutoff Hz (little-endian uint16). Legacy v2 SOURCE, v3 page-in-byte-39, v4 50-byte and v5 54-byte inputs remain readable. The pattern name remains available in v6 packets; mixer/FX headers show the page name and position for every supported packet version. This local display contract is not a selected UART protocol.

`browser.js` packs state and paints framebuffer bytes; it contains no layout rules. `generate_metadata.py` generates `metadata.h` from `firmware/machines.json`. Do not hand-edit generated metadata. `font.h` is local bitmap data. Frame byte `(y>>3)*128+x`, bit `y&7`; 1024 bytes total.

## Control artwork

`dials.h` owns reusable integer pixel templates in a **24×19 px** tile: regular, bipolar, attack, decay, highpass resonance and lowpass resonance. The supplied SVG/reference geometry is represented directly by raster outlines and drawing primitives; these are source assets, not generated sprite frames. Add future dial styles here and map them to parameters in `source.c`.

FILTER maps A–H to attack / decay / regular delay / clipped-wave drive / shared BASE-WIDTH / paired resonance peaks / bipolar envelope: ATK, DEC, DLY, DRV above BASE, WDTH, RES, ENV. `draw_base_width` is a reusable two-value template spanning **50×19 px** (two 24px slots and their 2px gap). BASE moves the low cutoff guide; WIDTH moves the high guide relative to it, clipped at the right edge. Both labels and lock tiles remain independent; guides and slopes update from both displayed values. Circular outlines are 17×17 px with a 1px top/bottom margin. Active locks invert the corresponding 24×19 tile, including curve frames and bipolar signs. SOURCE and TRIGGER retain their existing controls.

Animation follows the displayed 0–127 parameter: needles sweep, attack/decay slopes change, and resonance peaks rise. Bipolar 64 points straight up. Each render uses the current effective value (or transient edited value), so playback locks animate too. There is no free-running animation, smoothing or musical envelope simulation; the renderer remains deterministic. `review.html` includes a looping value sweep for visual review. Tests sweep all 128 values, check tile containment/inversion and native/WASM parity; hardware execution remains unvalidated.

The BASE/WIDTH graph reserves horizontal space for both diagonal shoulders throughout its range. Default BASE 0 / WIDTH 127 places dotted guides at local x=12 and x=38 with the flat passband at y=7, matching the supplied default reference. BASE and BASE+WIDTH map into that inset guide range; the high guide saturates at x=38. Only the two diagonal shoulders, center passband and dotted guides are drawn inside the frame; there are no horizontal baseline tails. This is symbolic control artwork, not a frequency-response plot. Edited BASE/WIDTH labels show the nominal lower/upper cutoff in Hz or compact kHz (for example 65HZ or 14K7). The host uses an absolute logarithmic 20 Hz–14.7 kHz cutoff scale before envelope/resonance compensation. Bypassed edges display OPEN (state value 65535): BASE 0 opens HP, BASE+WIDTH at or above 127 opens LP. WIDTH 0 puts both cutoffs together; neutral 0/127 bypasses the entire filter exactly. This replaces the earlier note-relative display mapping. It is a setting readout, not a live envelope measurement.

RESONATOR (FILTER page 2) uses TUNE, MIX, EXCT, DEC / TYPE, TONE, STRC, POS. TYPE has four dots for STRNG/PIPE/CHORD/MODAL; the chosen dot expands, while OFF leaves all four small with a center dash. The parameter view's optional `parameter_format` choice list makes any enumerated parameter show its selected name persistently, both during and after editing. All parameter text shares a fitted 24px rendering path, so five-character choices stay inside their tile. No TYPE-specific label-rendering branch is required. Small discrete ranges use the controller's reusable `EncoderDivider` (eight ticks per change, direction reversal clears partial movement); session/context changes discard partial movement.

TUNE uses the bipolar dial over MIDI 24–96, centered exactly at MIDI 60. DEC uses the decay template; MIX uses the regular dial. Trigger-key tracking is always full. EXCT is a packet-fed resonant body whose charged diamond grows with the input amount; it has no circular MIX needle. EXCITE feeds new audio into the resonator; at zero the body can still ring. Its audio effect is independent of the output MIX setting. TONE is a glass bulb with a rising filament and emerging light rays. STRC morphs a slender flexible diamond into a broad braced crystal without loose dots. POS moves a hollow pickup and dotted guide across a standing string wave. These symbolic animations follow values; they do not simulate audio or add a clock to the renderer. The review page sweeps FILTER and RESONATOR. Tests cover all values, model choices, persistent labels, frequency formatting, tune center, pickup endpoints, tile boundaries, inversion and native/WASM parity.

From repository root:

```sh
sh simulator/display/build.sh
node simulator/display/test.mjs
```

Build requires LLVM WASM/ARM backends and wasm-ld (set `MD_DISPLAY_ARM=0` to explicitly skip the optional ARM compile check with a WASM-only toolchain) (paths overridable in build.sh). It produces native/WASM and an earlier Cortex-M33 compile-only artifact, not G0 firmware. Tests compare native/WASM bytes, determinism, output guards and ASan/UBSan. `review.html` is an optional owner preview. Generated previews are evidence, not live screen implementations.

[Historical validation and hardware budgets](../../docs/archive/pi-prototype/display-reference.md).

Window composition follows base-view rendering. The former FX-SETUP picker/window 4 is removed; SHIFT+FX directly selects views 13/14. Bytes 45–49 are window ID (0 none, 1 MUTE), muted mask and prepared toggle mask (two little-endian uint16s). Windows do not replace view IDs.

Storage uses window IDs 2 (six-row save/reload menu) and 3 (status notice). Bytes 48–49 are window-specific: menu row 0–5 plus confirmation bit 3, or notice code 1 saved / 2 reloaded / 3 missing baseline / 4 error. See `source.h`; these overlays share the first 50 bytes of the ABI.

AMP uses the shared parameter grid with persistent ONE/GATE/LOOP names. AMF returns to its label after the standard edit timeout. Its edited readout uses the tempo division tag or application-supplied Hz in bytes 50–51. AMP uses bytes 52–53 for the selected division denominator (zero for Hz), and byte 41 for the fractional Hz digit below 10 Hz. Its dial value is a frequency projection, independent of storage tags.

AMP top row is ATK / DEC / CURV / TYPE. ATK/DEC share FILTER templates; CURV uses a bending envelope segment, and TYPE uses the supplied three-position SVG geometry with ONE/GATE/LOOP positions.

FX, both LFOs, master, compressor, shared delay and reverb use the shared parameter grid. The two track-level banks use a dedicated bar renderer with exact 5px columns at x=31+13i (8px gaps), caps at y=15, dotted guides, fill ending at y=56 and labels at y=59. Headers are FILTER 1/2, RESONATOR 2/2, MIXER 1/4, MIXER 2/4, MASTER 3/4, COMP 4/4, DELAY 1/2 and REVERB 2/2; held-step readouts have a reserved header area so these indicators stay visible. Shared HPF/LPF use a paired 50×19 response graph with independent cutoff guides; reverb FREQ/GAIN use the supplied shelf shape, with independently inverted lock halves. FX TYPE uses the existing three-position switch; FX SR.RT and Delay PING use its two-position endpoint variant. Waveforms, modes, multiplier families, destinations, compressor ratios and sidechain sources have persistent names. Bipolar LFO/sidechain-filter readouts show signed values. The original 54 bytes retain their v5 meanings in the v6 contract and 24×19 lock tiles. Windows display tests invoke the native compiler through WSL while executing WASM in host Node.

Delay sends/returns use concentric circles: zero is one hollow circle, then inner circles appear at 32, 64 and 96. Delay TIME and both filter/reverb predelay keep regular dials; delay WIDTH keeps the bipolar plus/minus dial. Reverb sends/returns and decay use the filling cube. AMP pan is only a horizontal line with a left/centre/right vertical marker. All symbol animation is deterministic and preserves lock inversion. RESONATOR 2/2 keeps normal glyph spacing; its full title takes priority over the optional held-step marker and transport triangle.

The machine picker uses sharp 28×9 MD rows (58×9 for M2K voices), at x=29/59/89 and y=12+10i. Folder/family paths are underlined, the actually assigned voice is filled with a dark marker, and the independent browsing cursor is outlined. When both coincide, the assigned fill remains visible. Browsing another family does not falsely fill its matching voice role. The five-pixel scrollbar describes the visible voice list.

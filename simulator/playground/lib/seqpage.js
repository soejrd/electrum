// SEQ page prototype (thread "Brainstorm sequencer page OLED"). SHIFT+TRIGGER opens it; it works on the selected track's 16 steps.
// The 16 step buttons' LEDs already show the steps and the playhead, so the OLED draws no step strip: just 8 slots.
// A = MODE (EUCL, GRID, XFRM, PRST), the mode's controls fill the other slots. Every move writes the steps directly;
// hold SHIFT to move without writing. Integer maths + fb API only, so it ports to source.c call-for-call.
// Steps are velocities 0..127 (0 = no trig).
import {pixel, rect, rrect, hdots, vdots, idiv, textP, textPWidth, text} from './fb.js';
import {SIN, COS} from './anim.js';
import {K, draw_dial} from './dials.js';
import {valueBox, rbox, ctext} from './lfo.js';
import {columnsOverlay} from './browser.js';

import {MODES, modeIndex, hitsOf, rotOf, euclid, GRID_LAYERS, gridLevels, grid, FLIPS, flipIndex, transform, LIBRARY, PRESETS, presetIndex, preset, MODE_PARAMS, MODE_DEFAULTS, generate, folderStart, rawOfPreset} from '../../display/seqmodel.js';
export {MODES, modeIndex, hitsOf, rotOf, euclid, GRID_LAYERS, gridLevels, grid, FLIPS, flipIndex, transform, LIBRARY, PRESETS, presetIndex, preset, MODE_PARAMS, MODE_DEFAULTS, generate, folderStart, rawOfPreset};
const clamp = (v, a, b) => v < a ? a : v > b ? b : v;
const signed = v => v > 0 ? '+' + v : String(v);
// ---------- drawing ----------
const ax = (c, r, a) => c + idiv(r * SIN[a & 63] + (SIN[a & 63] < 0 ? -128 : 128), 256);
const ay = (c, r, a) => c - idiv(r * COS[a & 63] + (COS[a & 63] < 0 ? -128 : 128), 256);
const labelRow = (fb, x, y, str, sel) => { if (sel) rect(fb, x, y - 1, 24, 6, 1); ctext(fb, x + 12, y, str, sel ? 0 : 1); };
const slotXY = s => [20 + (s & 3) * 27, s < 4 ? 11 : 39];

/** Dial tile (24x19 at x,y). */
export function drawParam(fb, spec, x, y, v) {
  switch (spec.k) {
    case 'num': draw_dial(fb, x, y, K.REGULAR, v); break;
    case 'bi': draw_dial(fb, x, y, K.BIPOLAR, v); break;
    case 'box': valueBox(fb, x, y, spec.names[spec.idx(v)], false); break;
    case 'preset': presetBox(fb, x, y, v, false); break;
    case 'hits': {   // 16 points on a ring, the euclid hits as 3x3 squares, count in the middle
      const n = hitsOf(v), cx = x + 12, cy = y + 9;
      for (let j = 0; j < 16; j++) { const px = ax(cx, 8, j * 4), py = ay(cy, 8, j * 4);
        if (n && (j * n) % 16 < n) rect(fb, px - 1, py - 1, 3, 3, 1); else pixel(fb, px, py, 1); }
      ctext(fb, cx, cy - 2, String(n)); break; }
    case 'x': { const m = x + 2 + idiv(v * 17, 127); hdots(fb, x + 1, y + 9, 22); rect(fb, m, y + 5, 3, 9, 1); break; }
    case 'y': { const m = y + 16 - idiv(v * 13, 127); vdots(fb, x + 12, y + 1, 18); rect(fb, x + 8, m - 1, 9, 3, 1); break; }
  }
}

const boxWidth = str => Math.min(26, Math.max(24, textPWidth(str) + 4));
/** PRST tile = the LFO DEST section tab: folder band on top, preset name below. */
function presetBox(fb, x, y, d, sel) {
  const P = PRESETS[presetIndex(d)], w = boxWidth(P.n), bx = x + 12 - (w >> 1), ink = sel ? 0 : 1;
  rbox(fb, bx, y, w, 19, sel ? 1 : 0); rect(fb, bx + 1, y + 1, w - 2, 7, sel ? 0 : 1);
  ctext(fb, x + 12, y + 2, P.folder, sel ? 1 : 0); ctext(fb, x + 12, y + 11, P.n, ink);
}
const WIDEST = Math.max(...PRESETS.map(P => textPWidth(P.n, 1)));
/** Two-column preset window (turn PRST, or push the encoder to pick with the arrows). st = {fi, li, col, pick}. */
export function presetListOverlay(fb, st) {
  columnsOverlay(fb, {title: 'PRESET', folders: LIBRARY.map(f => f.n), items: PRESETS.filter(P => P.fi === st.fi).map(P => P.n), widest: WIDEST,
    fi: st.fi, li: st.li, col: st.col, pick: st.pick, count: PRESETS.length, cursor: folderStart[st.fi] + st.li});
}

/** The whole SEQ page over a TRIGGER frame (header/sidebar already drawn). S = {mode, p (values per mode), sel (0..7 or 255), live, listHot, toast}. */
export function drawSeqPage(fb, S) {
  const mode = S.mode, specs = MODE_PARAMS[mode], p = S.p[mode];
  rect(fb, 20, 0, 75, 8, 0); text(fb, 20, 1, 'SEQ', 1, 5);
  if (S.live) text(fb, 45, 1, 'LIVE', 1, 5);
  rect(fb, 20, 8, 108, 56, 0);
  valueBox(fb, 20, 11, MODES[mode], S.sel === 0); labelRow(fb, 20, 31, S.sel === 0 ? MODES[mode] : 'MODE', S.sel === 0);
  specs.forEach(sp => {
    const [x, y] = slotXY(sp.slot), v = p[sp.i], sel = S.sel === sp.slot;
    if (sp.k === 'preset') presetBox(fb, x, y, v, sel); else drawParam(fb, sp, x, y, v);
    labelRow(fb, x, y + 20, sel ? (sp.f ? sp.f(v) : sp.names ? sp.names[sp.idx(v)] : String(v)) : sp.l, sel);
  });
  if (mode === 3 && (S.pick || S.listHot)) presetListOverlay(fb, S.pick ? {...S.pick, pick: true} : {fi: PRESETS[presetIndex(p[0])].fi, li: presetIndex(p[0]) - folderStart[PRESETS[presetIndex(p[0])].fi], col: 1, pick: false});
  if (S.toast && S.toastAge < TOAST_MS) drawToast(fb, S.toast, S.toastAge);
}

/** Toast: a bar sized to its text, right-aligned, that slides up from the bottom edge, holds, slides away. */
export const TOAST_MS = 1500;
export function drawToast(fb, str, age) {
  const a = idiv(age * 45, TOAST_MS), total = 45, lift = a < 5 ? 5 - a : a > total - 5 ? 5 - (total - a) : 0, y = 55 + lift, w = textPWidth(str, 1) + 8, x = 128 - w;
  rect(fb, x - 1, y - 1, w + 1, 10, 0); rect(fb, x, y, w, 9, 1); textP(fb, x + 4, y + 2, str, 0, 1);
}

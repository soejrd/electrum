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

const clamp = (v, a, b) => v < a ? a : v > b ? b : v;
export const MODES = ['EUCL', 'GRID', 'XFRM', 'PRST'];
export const modeIndex = v => v < 4 ? v : Math.min(3, idiv(v * 4, 128));
export const hitsOf = v => idiv(v * 16 + 63, 127);                 // 0..16
export const rotOf = v => idiv(v * 16, 128) - 8;                   // -8..+7
const BITREV = [0, 8, 4, 12, 2, 10, 6, 14, 1, 9, 5, 13, 3, 11, 7, 15];   // downbeats first, 16ths last
const rank = j => BITREV.indexOf(j);
const rotate = (a, r) => a.map((_, j) => a[(((j - r) % 16) + 16) % 16]);
const signed = v => v > 0 ? '+' + v : String(v);

// ---------- generators ----------
export function euclid(p) {   // p = [HITS, ROT]
  const n = hitsOf(p[0]), out = Array(16).fill(0);
  for (let j = 0; j < 16; j++) if (n && (j * n) % 16 < n) out[j] = 100;
  return rotate(out, rotOf(p[1]));
}

// Grids-style map: 4 corner patterns per layer (hex 0..F), bilinear between them with X and Y. Placeholder corners.
const hex = s => Array.from(s.padEnd(16, '0').slice(0, 16), c => parseInt(c, 16));
export const GRID_LAYERS = ['BD', 'SD', 'HH'];
const CORNERS = [
  ['F0008000F0008000', 'F0004040F0008020', 'F0208040F0408000', 'F2204020F0204028'],
  ['0000F0000000F000', '0000F0200000F080', '0020F0400400F020', '2040F0200420F080'],
  ['A0A0A0A0A0A0A0A0', '0A0A0A0A0A0A0A0A', 'A5A5A5A5A5A5A5A5', '8484848484848484'],
].map(l => l.map(hex));
export function gridLevels(layer, x, y) {
  const [c00, c10, c01, c11] = CORNERS[layer];
  return Array.from({length: 16}, (_, j) => idiv(((c00[j] * (127 - x) + c10[j] * x) * (127 - y) + (c01[j] * (127 - x) + c11[j] * x) * y), 127 * 127));
}
export function grid(p) {   // p = [X, Y, DENS, LAYER]
  const lv = gridLevels(idiv(p[3] * 3, 128), p[0], p[1]), thr = 255 - p[2] * 2;
  return lv.map(l => l * 17 > thr ? clamp(50 + l * 5, 0, 127) : 0);
}

export const FLIPS = ['NONE', 'REV', 'INV', 'MIRR'];
export const flipIndex = v => idiv(v * 4, 128);
export function transform(base, p) {   // p = [ROT, FLIP, THIN, FILL], works on the steps as they were before the gesture
  let out = rotate(base, rotOf(p[0]));
  const f = flipIndex(p[1]);
  if (f === 1) out = out.map((_, j) => out[15 - j]);
  else if (f === 2) out = out.map(v => v ? 0 : 80);
  else if (f === 3) out = out.map((v, j) => j < 8 ? v : out[15 - j]);
  const hits = out.map((v, j) => v ? j : -1).filter(j => j >= 0).sort((a, b) => rank(b) - rank(a));   // finest first
  for (let i = 0, d = idiv(hits.length * p[2] + 63, 127); i < d; i++) out[hits[i]] = 0;
  const empty = out.map((v, j) => v ? -1 : j).filter(j => j >= 0).sort((a, b) => rank(a) - rank(b));   // downbeats first
  for (let i = 0, a = idiv(empty.length * p[3] + 63, 127); i < a; i++) out[empty[i]] = 64;
  return out;
}

// One preset library: beat templates and per-instrument loops live in the same column browser (folder, preset).
export const LIBRARY = [
  {n: 'BEATS', items: [['4FLR', 'F000F000F000F000'], ['BACK', '0000F0000000F000'], ['OFFB', '00F000F000F000F0'], ['8THS', 'F0A0F0A0F0A0F0A0'], ['16TH', 'F5A5F5A5F5A5F5A5'], ['SYNC', 'F00F00F00F00F000']]},
  {n: 'KICK', items: [['4FLR', 'F000F000F000F000'], ['BROKN', 'F00000A0F0000080'], ['HALF', 'F0000000F0000000'], ['SYNC', 'F00A00F000A00F00']]},
  {n: 'SNARE', items: [['BACK', '0000F0000000F000'], ['GHOST', '0000F00A0300F0A0'], ['ROLL', '0000F000000AF0AF']]},
  {n: 'HATS', items: [['8THS', '8080808080808080'], ['OFFB', '0080008000800080'], ['16TH', 'A5A5A5A5A5A5A5A5'], ['SWING', '8050805080508050']]},
  {n: 'PERC', items: [['CLAP', '0000F0000000F000'], ['TOMS', '0000000A000A0F00'], ['CLAVE', 'F00A00F000A0F000']]},
];
export const PRESETS = LIBRARY.flatMap((f, fi) => f.items.map(([n, steps]) => ({fi, folder: f.n, n, steps})));
export const presetIndex = v => Math.min(PRESETS.length - 1, idiv(v * PRESETS.length, 128));
export function preset(p) {   // p = [PRST (one flat list over all folders, like LFO DEST), VEL]
  return hex(PRESETS[presetIndex(p[0])].steps).map(d => d ? clamp(idiv((20 + d * 7) * p[1], 64), 1, 127) : 0);
}

/** Mode controls: slot 0..7 = encoder A..H (A is always MODE), i = index into the mode's value array. */
export const MODE_PARAMS = [
  [{l: 'HITS', slot: 1, k: 'hits', i: 0, f: v => String(hitsOf(v))}, {l: 'ROT', slot: 2, k: 'bi', i: 1, f: v => signed(rotOf(v))}],
  [{l: 'X', slot: 1, k: 'x', i: 0}, {l: 'Y', slot: 2, k: 'y', i: 1}, {l: 'DENS', slot: 3, k: 'num', i: 2}, {l: 'LAYER', slot: 4, k: 'box', i: 3, names: GRID_LAYERS, idx: v => idiv(v * 3, 128)}],
  [{l: 'ROT', slot: 1, k: 'bi', i: 0, f: v => signed(rotOf(v))}, {l: 'FLIP', slot: 2, k: 'box', i: 1, names: FLIPS, idx: flipIndex}, {l: 'THIN', slot: 3, k: 'num', i: 2}, {l: 'FILL', slot: 4, k: 'num', i: 3}],
  [{l: 'PRST', slot: 3, k: 'preset', i: 0, f: v => PRESETS[presetIndex(v)].n}, {l: 'VEL', slot: 4, k: 'num', i: 1, f: v => idiv(v * 100, 64) + '%'}],
];
export const MODE_DEFAULTS = [[48, 64], [40, 40, 64, 0], [64, 0, 0, 0], [0, 64]];
export const generate = (mode, p, base) => [euclid, grid, q => transform(base, q), preset][mode](p);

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
export const folderStart = LIBRARY.map((f, fi) => PRESETS.findIndex(P => P.fi === fi));
export const rawOfPreset = idx => idiv(idx * 128 + PRESETS.length - 1, PRESETS.length);   // inverse of presetIndex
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
function drawToast(fb, str, age) {
  const a = idiv(age * 45, TOAST_MS), total = 45, lift = a < 5 ? 5 - a : a > total - 5 ? 5 - (total - a) : 0, y = 55 + lift, w = textPWidth(str, 1) + 8, x = 128 - w;
  rect(fb, x - 1, y - 1, w + 1, 10, 0); rect(fb, x, y, w, 9, 1); textP(fb, x + 4, y + 2, str, 0, 1);
}

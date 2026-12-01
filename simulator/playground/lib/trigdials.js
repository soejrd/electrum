// TRIGGER page dials (thread "Brainstorm sequencer page OLED"). Layout: ROOT VEL LEN COND / RTRG RATE MICR GATE, per track base and per step lock.
// ROOT = piano octave (shared with resonator TUNE). The page draws its own labels, like FX. Each dial has options to pick from;
// same tile contract as pagedials.js: draw(fb, x, y, v, c) paints a 24x19 tile, v = raw 0..127. Integer maths + LUT only.
import {pixel, rect, hdots, vdots, idiv} from './fb.js';
import {variants} from './variants.js';
import {valueBox} from './lfo.js';
import {pianoOctave} from './piano.js';
import {K, draw_dial} from './dials.js';
const centerBar = variants.find(d => d.id === 'center-bar');
const clamp = (v, a, b) => v < a ? a : v > b ? b : v;
const idx = (v, n) => Math.min(n - 1, idiv(v * n, 128));

// ---------- data ----------
// Conditions: probability, loop (a of b passes), fill. Text only uses glyphs the font has (no % sign): P75 = 75 percent.
export const CONDS = [
  {t: 'ALL', p: 100}, {t: 'P75', p: 75}, {t: 'P50', p: 50}, {t: 'P25', p: 25}, {t: 'P12', p: 12},
  {t: '1:2', a: 1, b: 2}, {t: '2:2', a: 2, b: 2}, {t: '1:3', a: 1, b: 3}, {t: '2:3', a: 2, b: 3}, {t: '3:3', a: 3, b: 3},
  {t: '1:4', a: 1, b: 4}, {t: '2:4', a: 2, b: 4}, {t: '3:4', a: 3, b: 4}, {t: '4:4', a: 4, b: 4},
  {t: 'FILL'}, {t: 'NFILL'}, {t: '1ST'}, {t: 'N1ST'},
];
export const RATES = ['1/32', '1/24', '1/16', '1/12', '1/8', '1/6', '1/4', '1/3'];
// LEN: gate length in tenths of a step, 0.5 * 2^(7*v/127) (1/32 note up to 4 bars).
export const LEN_TENTHS = [5,5,5,6,6,6,6,7,7,7,7,8,8,8,9,9,9,10,10,10,11,11,12,12,13,13,14,14,15,15,16,16,17,18,18,19,20,21,21,22,23,24,25,26,27,28,29,30,31,33,34,35,36,38,39,41,42,44,46,48,49,51,53,55,58,60,62,65,67,70,73,75,78,81,84,88,91,95,98,102,106,110,115,119,124,129,134,139,144,150,156,162,168,175,181,188,196,203,211,220,228,237,246,256,266,276,287,298,310,322,334,347,361,375,389,405,420,437,454,471,490,509,529,549,571,593,616,640];
export const lenText = v => { let u = idiv(LEN_TENTHS[clamp(v, 0, 127)] + 2, 5); if (u > 32) u = idiv(u + 2, 4) * 4; else if (u >= 16) u = idiv(u + 1, 2) * 2; let a = u, b = 32; while (b > 1 && a % 2 === 0) { a /= 2; b /= 2; } return a + '/' + b; };
export const GATES = ['NOTE', 'EACH', 'HOLD', 'REST'];
export const pulses = v => 1 + idiv(v * 8, 128);   // RTRG 1..8 pulses per step

// ---------- tiles ----------
function pulseDots(fb, x, y, v) {   // RTRG: dots 4x2, n filled
  const n = pulses(v);
  for (let i = 0; i < 8; i++) { const X = x + 2 + (i & 3) * 5, Y = y + 3 + (i >> 2) * 8; if (i < n) rect(fb, X, Y, 4, 6, 1); else pixel(fb, X + 1, Y + 2, 1), pixel(fb, X + 2, Y + 3, 1); }
}
function gateIcon(fb, x, y, t, dots) {   // pictograms: single pulse / every pulse / one long gate / rest
  if (t === 0) rect(fb, x + 9, y + 3, 6, 7, 1);
  else if (t === 1) for (const dx of [3, 10, 17]) rect(fb, x + dx, y + 3, 4, 7, 1);
  else if (t === 2) { rect(fb, x + 3, y + 3, 18, 7, 1); for (const dx of [4, 11, 19]) pixel(fb, x + dx, y + 1, 1); }
  else { hdots(fb, x + 8, y + 3, 8); hdots(fb, x + 8, y + 9, 8); vdots(fb, x + 8, y + 3, 7); vdots(fb, x + 15, y + 3, 7); }
  if (dots) for (let i = 0; i < 4; i++) { const dx = x + 6 + i * 4; if (i === t) rect(fb, dx - 1, y + 15, 3, 3, 1); else pixel(fb, dx, y + 16, 1); }
}
// ---------- options per dial ----------
export const TRIG = {
  ROOT: [{id: 'piano', name: 'Piano octave', note: 'Resonator TUNE dial, full MIDI range; the note name sits on the bottom edge (C4 = 60)', draw(fb, x, y, v) { pianoOctave(fb, x, y, v, 0, 127); }}],
  VEL: [{id: 'level', name: 'Level bar', note: 'Mixer-style dotted well that fills from the bottom; 7px wide so the dotted line sits exactly in the middle', draw(fb, x, y, v) {
    rect(fb, x + 9, y + 1, 7, 1, 1); vdots(fb, x + 12, y + 3, 14); const h = idiv(v * 15, 127); rect(fb, x + 9, y + 17 - h, 7, h, 1); }}],
  LEN: [{id: 'dial', name: 'Regular dial', note: 'Gate length, a plain dial (exponential, 0.5 to 64 steps); the readout shows steps', draw(fb, x, y, v) { draw_dial(fb, x, y, K.REGULAR, v); }}],
  COND: [{id: 'box', name: 'Value box', note: 'Condition as text in a box: percentage (P75), loop (1:2, 3:4), FILL, 1ST and their NOT versions', draw(fb, x, y, v) { valueBox(fb, x, y, CONDS[idx(v, CONDS.length)].t, false); }}],
  RTRG: [{id: 'blocks', name: 'Pulse blocks', note: '8 slots in two rows, n filled', draw(fb, x, y, v) { pulseDots(fb, x, y, v); }}],
  RATE: [{id: 'box', name: 'Value box', note: 'Note value as text (1/32 to 1/3)', draw(fb, x, y, v) { valueBox(fb, x, y, RATES[idx(v, RATES.length)], false); }}],
  MICR: [{id: 'center', name: 'Center bar', note: 'Existing bipolar center bar', draw(fb, x, y, v) { centerBar.draw(fb, x, y, v); }}],
  GATE: [{id: 'icon', name: 'Pictogram + dots', note: 'NOTE single pulse, EACH every pulse, HOLD one long gate, REST silent', label: v => GATES[idx(v, GATES.length)], draw(fb, x, y, v) { gateIcon(fb, x, y, idx(v, GATES.length), true); }}],
};
export const TRIG_LABELS = {ROOT: 'ROOT', VEL: 'VEL', LEN: 'LEN', COND: 'COND', RTRG: 'RTRG', RATE: 'RATE', MICR: 'MICR', GATE: 'GATE'};
const signed = v => (v > 64 ? '+' : '') + (v - 64);
export const TRIG_VALUE = {ROOT: v => String(clamp(v, 0, 127)), VEL: v => String(v), LEN: lenText, COND: v => CONDS[idx(v, CONDS.length)].t, RTRG: v => String(pulses(v)),
  RATE: v => RATES[idx(v, RATES.length)], MICR: signed, GATE: v => GATES[idx(v, GATES.length)]};

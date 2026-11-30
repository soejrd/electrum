// LFO page (thread "Design LFO page dials"). Chosen design, drawn with the fb API so it ports to source.c call-for-call.
// Integer maths + LUTs only. Grid as screens.js v2: tiles 24x19 at x = 20 + col*27, y = 11 / 39; labels at y+20.
//
//   SPD   half gauge          MULT  value box          FADE  curve box          DEST  section tab (+ pop-up list)
//   WAVE + PHASE: one wide scrolled cycle over E and F  MODE  value box          DEP   bipolar dial (firmware)
import {pixel, rect, line, disc, hdots, idiv, textP, textPWidth} from './fb.js';
import {SIN} from './anim.js';
import {K, draw_dial} from './dials.js';
import {variants} from './variants.js';
const halfGauge = variants.find(d => d.id === 'needle-gauge');

// ---------- chosen sizes ----------
export const LFO = {boxW: 24, boxH: 13, fadeH: 19, waveH: 15, listX: 79, listPitch: 9, holdMs: 1200};

// ---------- data ----------
export const WAVES = ['TRI', 'SINE', 'SQR', 'SAW', 'EXPO', 'RAMP', 'RAND'];
export const MODES = ['FREE', 'TRIG', 'HOLD', 'ONE', 'HALF'];
export const MULTS = ['B1','B2','B4','B8','B16','B32','B64','B128','B256','B512','B1K','B2K','F1','F2','F4','F8','F16','F32','F64','F128','F256','F512','F1K','F2K'];
export const DESTS = ['OFF','SYN A','SYN B','SYN C','SYN D','SYN E','SYN F','SYN G','SYN H','BASE','WIDTH','RES','F.DLY','F.ATK','F.DEC','F.ENV','F.DRV','TYPE','TUNE','R.DEC','R.MIX','TONE','STRCT','POS','EXCT','A.ATK','A.DEC','A.TYP','CURVE','AMF','AMD','PAN','VOL','SRR','DRIVE','D.CRV','DEL','REV','LEVEL'];
// Destination split into section + parameter, so the UI can say FLT / DECAY instead of F.DEC.
const SECTIONS = [
  {short: 'SYN', full: 'SYNTH', from: 1, names: null},  // names come from the current machine's labels
  {short: 'FLT', full: 'FILTER', from: 9, names: ['BASE','WIDTH','RES','DELAY','ATTCK','DECAY','ENV','DRIVE']},
  {short: 'RES', full: 'RESONATOR', from: 17, names: ['TYPE','TUNE','DECAY','MIX','TONE','STRCT','POS','EXCIT']},
  {short: 'AMP', full: 'AMP', from: 25, names: ['ATTCK','DECAY','TYPE','CURVE','AMF','AMD','PAN','VOL']},
  {short: 'FX', full: 'FX', from: 33, names: ['SRR','DRIVE','CURVE','DELAY','REVRB','LEVEL']},
];
/** dest index -> {sec (-1 = OFF), short, full, name} */
export function destInfo(d, machineLabels = []) {
  if (d <= 0) return {sec: -1, short: '', full: '', name: 'OFF'};
  for (let s = SECTIONS.length - 1; s >= 0; s--) if (d >= SECTIONS[s].from) {
    const S = SECTIONS[s], k = d - S.from;
    return {sec: s, short: S.short, full: S.full, name: S.names ? S.names[k] : (machineLabels[k] || DESTS[d])};
  }
}

// One LFO cycle as 64 steps, value -32..32 (up = positive). Port as int8 tables.
const EXPO = Array.from({length: 64}, (_, p) => Math.round(64 * Math.exp(-p / 14)) - 32);
const RAND = [18, -12, 28, -26, 6, -30, 22, -4];
export function waveAt(w, p) {
  p &= 63;
  switch (w) {
    case 0: return p < 16 ? p * 2 : p < 48 ? 32 - (p - 16) * 2 : (p - 64) * 2;   // TRI
    case 1: return SIN[p] >> 3;                                                     // SINE
    case 2: return p < 32 ? 28 : -28;                                               // SQR
    case 3: return 32 - p;                                                          // SAW (falling)
    case 4: return EXPO[p];                                                         // EXPO (decaying)
    case 5: return p - 32;                                                          // RAMP (rising)
    default: return RAND[p >> 3];                                                   // RAND (S&H)
  }
}
const waveY = (wave, p, y, h) => { const half = idiv(h - 1, 2); return y + half - idiv(waveAt(wave, p) * half, 32); };

// ---------- helpers ----------
/** 1px box with the corner pixel cut (corner radius 1). fill: 0 outline, 1 solid. */
export function rbox(fb, x, y, w, h, fill = 0) {
  if (fill) rect(fb, x, y, w, h, 1);
  else { rect(fb, x, y, w, 1, 1); rect(fb, x, y + h - 1, w, 1, 1); rect(fb, x, y, 1, h, 1); rect(fb, x + w - 1, y, 1, h, 1); }
  pixel(fb, x, y, 0); pixel(fb, x + w - 1, y, 0); pixel(fb, x, y + h - 1, 0); pixel(fb, x + w - 1, y + h - 1, 0);
}
export const ctext = (fb, cx, y, s, on = 1) => textP(fb, cx - idiv(textPWidth(s), 2), y, s, on, 1);
const signed = v => v > 0 ? '+' + v : String(v);
/** Box width: 24, or up to 26 (1px into each tile gap) when a 5-letter name needs it. */
const boxWidth = str => Math.min(26, Math.max(LFO.boxW, textPWidth(str) + 4));

// ---------- tiles ----------
/** Digitone-style value box (MULT, MODE). Inverted while selected. */
export function valueBox(fb, x, y, str, sel) {
  const w = boxWidth(str), bx = x + 12 - (w >> 1), by = y + idiv(19 - LFO.boxH, 2);
  rbox(fb, bx, by, w, LFO.boxH, sel ? 1 : 0); ctext(fb, x + 12, by + idiv(LFO.boxH - 5, 2), str, sel ? 0 : 1);
}

/** FADE curve box: negative = fade in (ramp up, then full), positive = fade out (full, then ramp down), 0 = OFF. */
export function fadeBox(fb, x, y, val, sel) {
  const bw = LFO.boxW, bh = LFO.fadeH, bx = x + idiv(24 - bw, 2), by = y + idiv(19 - bh, 2), ink = sel ? 0 : 1;
  rbox(fb, bx, by, bw, bh, sel ? 1 : 0);
  const x0 = bx + 2, iw = bw - 4, yt = by + 2, yb = by + bh - 3, f = val - 64, L = idiv(Math.abs(f) * (iw - 1), 64);
  if (f === 0) { ctext(fb, x + 12, by + idiv(bh - 5, 2), 'OFF', ink); return; }
  for (let i = 0; i < iw; i += 2) pixel(fb, x0 + i, yb, ink);
  if (f < 0) { line(fb, x0, yb, x0 + L, yt, ink); rect(fb, x0 + L, yt, iw - L, 1, ink); }
  else { rect(fb, x0, yt, iw - L, 1, ink); line(fb, x0 + iw - 1 - L, yt, x0 + iw - 1, yb, ink); }
}

/** WAVE + PHASE over slots E and F (51px): E turns the wave, F the start phase; the cycle starts at the phase. */
function waveWide(fb, x, y, c, W = 51) {
  const {wave, sph} = c.v, p0 = sph >> 1, h = LFO.waveH, wy = y + idiv(19 - h, 2);
  hdots(fb, x, wy + idiv(h - 1, 2), W);
  let py = null;
  for (let i = 0; i < W; i++) { const yy = waveY(wave, p0 + idiv(i * 64, W), wy, h);
    if (py === null) pixel(fb, x, yy, 1); else line(fb, x + i - 1, py, x + i, yy, 1); py = yy; }
  if (c.animate) { const play = (p0 + idiv(c.t * Math.max(1, Math.abs(c.v.SPD - 64)), 1600)) & 63;
    disc(fb, x + idiv(((play - p0) & 63) * W, 64), waveY(wave, play, wy, h), 1); }
}

/** DEST "section tab": solid band with the section on top, parameter below. OFF uses the same empty box as FADE = 0. */
function destBox(fb, x, y, c) {
  const info = destInfo(c.v.dest, c.machineLabels), sel = c.sel, ink = sel ? 0 : 1;
  const w = boxWidth(info.name), bx = x + 12 - (w >> 1);
  rbox(fb, bx, y, w, 19, sel ? 1 : 0);
  if (info.sec < 0) { ctext(fb, x + 12, y + 7, 'OFF', ink); return; }
  rect(fb, bx + 1, y + 1, w - 2, 7, sel ? 0 : 1);
  ctext(fb, x + 12, y + 2, info.short, sel ? 1 : 0);
  ctext(fb, x + 12, y + 11, info.name, ink);
}

// ---------- destination pop-up list ----------
const SECTION_NAMES = SECTIONS.map(s => s.full);
/** Picker-style scrollbar, inverted: the track is a checkerboard, the thumb is a hollow outline. 5px wide; thumb 2x tall. */
function listScrollbar(fb, x, y, w, h, count, cursor, visible) {
  for (let j = 0; j < h; j++) for (let i = 1; i < w - 1; i++) if ((i + j) & 1) pixel(fb, x + i, y + j, 1);
  const th = count <= visible ? h : Math.min(h, Math.max(14, idiv(2 * h * visible, count))), t = count <= visible ? 0 : idiv((h - th) * cursor, count - 1);
  rect(fb, x, y + t, w, th, 0);
  rect(fb, x, y + t, w, 1, 1); rect(fb, x, y + t + th - 1, w, 1, 1); rect(fb, x, y + t, 1, th, 1); rect(fb, x + w - 1, y + t, 1, th, 1);
}
/** Shown while DEST is turned: full screen height, one left-aligned column from LFO.listX (further left only if a
 *  name needs it), left edge line only. The section is pinned as the top row; below it that section's parameters.
 *  Background is not dimmed (locked overlay rule). */
export function destListOverlay(fb, d, machineLabels) {
  const pitch = LFO.listPitch, n = DESTS.length, sbW = 5;
  let need = 0; for (let k = 0; k < n; k++) need = Math.max(need, textPWidth(destInfo(k, machineLabels).name));
  for (const nm of SECTION_NAMES) need = Math.max(need, textPWidth(nm));
  const x0 = Math.min(LFO.listX, 128 - (need + 4 + sbW + 3));
  rect(fb, x0 - 1, 0, 129 - x0, 64, 0); rect(fb, x0, 0, 1, 64, 1);
  const tx = x0 + 3, info = destInfo(d, machineLabels), right = 128 - sbW - 2;
  textP(fb, tx, 2, info.sec >= 0 ? SECTION_NAMES[info.sec] : 'DESTINATION', 1, 1);
  for (let i = 0; i < right - tx; i += 2) pixel(fb, tx + i, 8, 1);
  const items = []; for (let k = 0; k < n; k++) if (destInfo(k, machineLabels).sec === info.sec) items.push(k);
  const top = 10, rows = idiv(64 - top, pitch), at = items.indexOf(d), first = Math.max(0, Math.min(at - (rows >> 1), items.length - rows));
  for (let r = 0; r < rows && first + r < items.length; r++) {
    const k = items[first + r], str = destInfo(k, machineLabels).name, ry = top + r * pitch + idiv(pitch - 7, 2);
    if (k === d) { rect(fb, x0 + 1, ry, right - x0 - 1, 7, 1); textP(fb, tx, ry + 1, str, 0, 1); }
    else textP(fb, tx, ry + 1, str, 1, 1);
  }
  listScrollbar(fb, 128 - sbW, 0, sbW, 64, n, d, rows);
}

// ---------- page ----------
const labelRow = (fb, x, y, str, sel) => { if (sel) rect(fb, x, y - 1, 24, 6, 1); ctext(fb, x + 12, y, str, sel ? 0 : 1); };
/** One tile + label row. name: SPD MULT FADE DEST WAVE2 MODE DEP. c = {v, t, animate, machineLabels, sel, phaseHot}. */
export function drawTile(fb, name, x, y, c) {
  const v = c.v, ly = y + 20, sel = c.sel;
  switch (name) {
    case 'SPD':  halfGauge.draw(fb, x, y, v.SPD); labelRow(fb, x, ly, sel ? signed(v.SPD - 64) : 'SPD', sel); break;
    case 'MULT': valueBox(fb, x, y, MULTS[v.MULT], sel); labelRow(fb, x, ly, 'MULT', sel); break;
    case 'MODE': valueBox(fb, x, y, MODES[v.MODE], sel); labelRow(fb, x, ly, 'MODE', sel); break;
    case 'FADE': fadeBox(fb, x, y, v.FADE, sel); labelRow(fb, x, ly, sel ? signed(v.FADE - 64) : 'FADE', sel); break;
    case 'DEST': destBox(fb, x, y, c); labelRow(fb, x, ly, 'DEST', sel); break;
    case 'DEP':  draw_dial(fb, x, y, K.BIPOLAR, v.DEP); labelRow(fb, x, ly, sel ? signed(v.DEP - 64) : 'DEP', sel); break;
    case 'WAVE2':
      waveWide(fb, x, y, c);
      labelRow(fb, x, ly, WAVES[v.wave], sel === 'WAVE');
      labelRow(fb, x + 27, ly, sel === 'SPH' || c.phaseHot ? String(v.sph) : 'PHASE', sel === 'SPH');
  }
}
const PLAN = ['SPD', 'MULT', 'FADE', 'DEST', 'WAVE2', null, 'MODE', 'DEP'];
/** Paint the LFO content (x >= 19, y >= 8) over a base frame. st = {v, t, animate, selected, machineLabels, destHot, phaseHot} */
export function drawLfoPage(fb, st) {
  for (let y = 8; y < 64; y++) for (let x = 19; x < 128; x++) pixel(fb, x, y, 0);
  PLAN.forEach((name, i) => {
    if (!name) return;
    const sel = name === 'WAVE2' ? ((st.selected === 'WAVE' || st.selected === 'SPH') && st.selected) : st.selected === name;
    drawTile(fb, name, 20 + (i % 4) * 27, i < 4 ? 11 : 39, {...st, sel});
  });
  if (st.destHot) destListOverlay(fb, st.v.dest, st.machineLabels);
}

// ---------- glue for the Screens tab and the Dial lab ----------
const idx = (v, n) => Math.min(n - 1, idiv(v * n, 128));   // playground sliders are 0..127; enum params scale to an index
const ORDER = ['SPD', 'MULT', 'FADE', 'DEST', 'WAVE', 'SPH', 'MODE', 'DEP'];   // firmware parameter order (A..H)
/** Screens tab: returns draw(fb, st, t, machineLabels) that paints the LFO page over a v2 frame from the friendly state.
 *  Opens the destination list for LFO.holdMs after DEST changes, and shows the phase value after PHASE changes. */
export function makeLfoScreen() {
  let lastDest = null, lastSph = null, destAt = -1e9, sphAt = -1e9;
  return (fb, st, t, machineLabels) => {
    const e = i => { const x = st.selectedParameter === i ? st.selectedValue : st.effective[i]; return Math.min(127, x ?? 64); };
    const v = {SPD: e(0), MULT: idx(e(1), MULTS.length), FADE: e(2), dest: idx(e(3), DESTS.length), wave: idx(e(4), WAVES.length), sph: e(5), MODE: idx(e(6), MODES.length), DEP: e(7)};
    if (lastDest !== null && v.dest !== lastDest) destAt = t; if (lastSph !== null && v.sph !== lastSph) sphAt = t;
    lastDest = v.dest; lastSph = v.sph;
    drawLfoPage(fb, {v, t, animate: true, selected: ORDER[st.selectedParameter] ?? null, machineLabels, destHot: t - destAt < LFO.holdMs, phaseHot: t - sphAt < LFO.holdMs});
  };
}
/** The LFO page controls as Dial lab entries: draw(fb, x, y, value 0..127, ctx) in a 24x19 tile. */
const base = {SPD: 64, MULT: 0, FADE: 64, dest: 0, wave: 1, sph: 0, MODE: 0, DEP: 64};
export const lfoVariants = [
  {id: 'lfo-box', name: 'Value box', note: 'LFO MULT/MODE: text in a 13px box (Digitone style)', draw(fb, x, y, val) { valueBox(fb, x, y, MULTS[idx(val, MULTS.length)], false); }},
  {id: 'lfo-fade', name: 'Fade curve', note: 'LFO FADE: ramp in (<0) or out (>0), OFF at 0', draw(fb, x, y, val) { fadeBox(fb, x, y, val, false); }},
  {id: 'lfo-dest', name: 'Section tab', note: 'LFO DEST: section band on top, parameter below; opens a list when turned', draw(fb, x, y, val) { destBox(fb, x, y, {v: {...base, dest: idx(val, DESTS.length)}, machineLabels: [], sel: false}); }},
  {id: 'lfo-wave', name: 'Wave + phase', note: 'LFO WAVE/PHASE: cycle drawn from its start phase (value = phase); full page spans two slots', draw(fb, x, y, val, c) { waveWide(fb, x, y, {v: {...base, sph: val}, t: c?.t ?? 0, animate: false}, 24); }},
];

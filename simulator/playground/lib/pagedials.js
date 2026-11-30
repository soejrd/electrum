// FILTER and RESONATOR page dial options (thread "Redesign filter and resonator dials").
// Each dial has a few variants to compare on the real page; once one is chosen per dial, delete the rest.
// draw(fb, x, y, v, c) paints a 24x19 tile at (x,y); v = raw parameter value 0..127; c = {t, sel}.
// Integer maths + the SIN/COS LUT only, so a chosen variant ports to source.c call-for-call.
import {pixel, rect, rrect, line, ring, disc, hdots, vdots, rframe, idiv, textP, textPWidth} from './fb.js';
import {SIN, COS} from './anim.js';
import {K, draw_dial} from './dials.js';
import {variants} from './variants.js';
import {rbox, valueBox} from './lfo.js';
import {FX, FX_LABELS, FX_VALUE, DELAY_SENDS, REVERB_SENDS} from './fxdials.js';
const halfGauge = variants.find(d => d.id === 'needle-gauge'), centerBar = variants.find(d => d.id === 'center-bar');

// ---------- helpers ----------
const ctext = (fb, cx, y, s, on = 1) => textP(fb, cx - idiv(textPWidth(s), 2), y, s, on, 1);
const clamp = (v, a, b) => v < a ? a : v > b ? b : v;
// point on a circle, LUT step a (64 per turn, clockwise from 12 o'clock), rounded
const ax = (c, r, a) => c + idiv(r * SIN[a & 63] + (SIN[a & 63] < 0 ? -128 : 128), 256);
const ay = (c, r, a) => c - idiv(r * COS[a & 63] + (COS[a & 63] < 0 ? -128 : 128), 256);
/** Tile frame used by the filter-style tiles: 22x17 at (x+1,y+1), 1px corner radius. */
const tileBox = (fb, x, y) => rframe(fb, x + 1, y + 1, 22, 17, 1);

/** Digitone-style arc dial: dotted 270° track, solid 2px value arc, short pointer. bipolar: arc grows from 12 o'clock.
 *  pos: -1..1 *1024 for bipolar, 0..1024 unipolar (so callers can map any range). hot: first step of a ticked end zone. */
function arcDial(fb, x, y, pos, {bipolar = false, hot = 0} = {}) {
  const cx = x + 12, cy = y + 10, A0 = 40, A1 = 88, mid = 64;
  for (let a = A0; a <= A1; a += 2) pixel(fb, ax(cx, 8, a), ay(cy, 8, a), 1);
  const at = bipolar ? mid + idiv(pos * 24, 1024) : A0 + idiv(pos * 48, 1024);
  const from = bipolar ? Math.min(mid, at) : A0, to = bipolar ? Math.max(mid, at) : at;
  for (let a = from; a <= to; a++) { pixel(fb, ax(cx, 8, a), ay(cy, 8, a), 1); pixel(fb, ax(cx, 7, a), ay(cy, 7, a), 1); }
  if (bipolar) pixel(fb, cx, cy - 10, 1);
  if (hot) for (let a = hot; a <= A1; a += 2) pixel(fb, ax(cx, 10, a), ay(cy, 10, a), 1);
  line(fb, ax(cx, 1, at), ay(cy, 1, at), ax(cx, 5, at), ay(cy, 5, at), 1);
}

// deterministic noise (for EXCITE / DELAY grain)
const hash = n => { n = ((n + 1) * 2654435761) >>> 0; n ^= n >>> 13; n = Math.imul(n, 0x5bd1e995) >>> 0; return (n ^ (n >>> 15)) & 255; };

/** Integer square root (floor). */
const isqrt = n => { let r = 0; while ((r + 1) * (r + 1) <= n) r++; return r; };
/** Note name for a MIDI note: C4 = 60. Sharps get a small 3x5 '#'. */
const NOTE = ['C', 'C#', 'D', 'D#', 'E', 'F', 'F#', 'G', 'G#', 'A', 'A#', 'B'];
function noteText(fb, cx, y, n, on) {
  const name = NOTE[n % 12], oct = String(idiv(n, 12) - 1), sharp = name.length > 1, letter = name[0];
  const w = textPWidth(letter) + (sharp ? 4 : 0) + 1 + textPWidth(oct); let tx = cx - idiv(w, 2);
  textP(fb, tx, y, letter, on, 1); tx += textPWidth(letter) + 1;
  if (sharp) { rect(fb, tx, y + 1, 3, 1, on); rect(fb, tx, y + 3, 3, 1, on); pixel(fb, tx, y, on); pixel(fb, tx + 2, y + 4, on); pixel(fb, tx + 1, y + 2, on); tx += 4; }
  textP(fb, tx, y, oct, on, 1);
}
/** Piano TUNE (Sjoerd's design): 20x13 frame, 4 white keys, 3 black keys (3x7); note name (C4 = no transpose)
 *  sits on the bottom edge with a 1px black halo so it reads over the key lines. */
function pianoTune(fb, x, y, v) {
  const kx = x + 2, ky = y + 2;
  rect(fb, kx, ky, 20, 1, 1); rect(fb, kx, ky + 12, 20, 1, 1); rect(fb, kx, ky, 1, 13, 1); rect(fb, kx + 19, ky, 1, 13, 1);
  for (const s of [5, 10, 15]) { rect(fb, kx + s, ky, 1, 13, 1); rect(fb, kx + s - 2, ky, 3, 7, 1); }
  const n = clamp(v, 24, 96), cx = x + 12, ty = y + 11;
  for (const [dx, dy] of [[-1, -1], [0, -1], [1, -1], [-1, 0], [1, 0], [-1, 1], [0, 1], [1, 1]]) noteText(fb, cx + dx, ty + dy, n, 0);
  noteText(fb, cx, ty, n, 1);
}

// ---------- RESONATOR ----------
export const RES_TYPES = ['OFF', 'STRNG', 'PIPE', 'CHORD', 'MODAL'];
/** TYPE slider -> 0..4. The firmware value is the index; the playground slider (0..127) is spread over the five. */
export const typeIndex = v => v < 5 ? v : Math.min(4, idiv(v * 5, 128));
/** TUNE note (60 = no transpose) -> semitones -36..+36 */
const semis = v => clamp(v - 60, -36, 36);

/** Resonator type pictograms, drawn in a 22x12 box at (x,y). */
function typeIcon(fb, x, y, type) {
  switch (type) {
    case 0: // OFF: empty dotted slot
      for (let i = 2; i < 21; i += 2) { pixel(fb, x + i, y + 2, 1); pixel(fb, x + i, y + 10, 1); }
      for (let j = 4; j < 10; j += 2) { pixel(fb, x + 1, y + j, 1); pixel(fb, x + 21, y + j, 1); }
      break;
    case 1: { // STRNG: string vibrating (lens of two half-sines), no bridges
            let pu = 6, pd = 6;
      for (let i = 0; i <= 16; i++) { const s = idiv(SIN[idiv(i * 32, 16)] * 4, 256), u = 6 - s, d = 6 + s;
        if (i) { line(fb, x + 3 + i, y + pu, x + 4 + i, y + u); line(fb, x + 3 + i, y + pd, x + 4 + i, y + d); } pu = u; pd = d; }
      break; }
    case 2: // PIPE: tube with an open end and air leaving it
      rect(fb, x + 3, y + 3, 13, 1, 1); rect(fb, x + 3, y + 9, 13, 1, 1);
      rect(fb, x + 1, y + 5, 1, 3, 1); pixel(fb, x + 2, y + 4, 1); pixel(fb, x + 2, y + 8, 1);   // closed end
      rect(fb, x + 15, y + 4, 1, 5, 1); rect(fb, x + 16, y + 3, 1, 7, 0);
      pixel(fb, x + 7, y + 3, 0); pixel(fb, x + 7, y + 2, 1); pixel(fb, x + 8, y + 2, 1);        // finger hole
      hdots(fb, x + 18, y + 4, 4); hdots(fb, x + 19, y + 6, 3); hdots(fb, x + 18, y + 8, 4);   // air
      break;
    case 3: // CHORD: three stacked note heads on a stem, staff lines dotted
      for (let j = 1; j < 12; j += 3) hdots(fb, x + 3, y + j, 17);
      for (let k = 0; k < 3; k++) { const ny = y + 9 - k * 3; rect(fb, x + 8, ny - 1, 4, 3, 1); pixel(fb, x + 8, ny - 1, 0); pixel(fb, x + 11, ny + 1, 0); }
      rect(fb, x + 11, y + 0, 1, 9, 1); rect(fb, x + 12, y + 0, 2, 1, 1); pixel(fb, x + 14, y + 1, 1);
      break;
    case 4: // MODAL: struck bar on two supports with its two nodal points
      rframe(fb, x + 2, y + 2, 19, 5, 1);
      rect(fb, x + 6, y + 7, 1, 3, 1); rect(fb, x + 16, y + 7, 1, 3, 1); rect(fb, x + 4, y + 10, 5, 1, 1); rect(fb, x + 14, y + 10, 5, 1, 1);
      vdots(fb, x + 11, y + 8, 4);
      break;
  }
}

export const RESONATOR = {
  // A: TUNE (note, 60 = 0). Chosen: piano octave.
  TUNE: [
    {id: 'piano', name: 'Piano octave', note: 'Four keys, note name (C4 = no transpose) on the bottom edge', draw(fb, x, y, v) { pianoTune(fb, x, y, v); }},
  ],
  // B: MIX. Chosen: dry/wet bars.
  MIX: [
    {id: 'bars', name: 'Dry / wet bars', note: 'D and W level bars in frames that trade places; 1px gap to the divider, 1px air inside the frame', draw(fb, x, y, v) {
      textP(fb, x + 5, y + 0, 'D', 1, 1); textP(fb, x + 15, y + 0, 'W', 1, 1);
      const wet = idiv(v * 9 + 63, 127), dry = 9 - wet;   // fill rows y+8..y+16: 1px empty inside the frame on all sides
      for (const [bx, h] of [[x + 4, dry], [x + 14, wet]]) { rframe(fb, bx, y + 6, 7, 13, 1); if (h) rect(fb, bx + 2, y + 17 - h, 3, h, 1); }
      for (let j = 0; j < 13; j += 2) pixel(fb, x + 12, y + 6 + j, 1);
    }},
  ],
  // C: EXCITE. Chosen: strike, made louder at low values (square-root amplitude) and with a longer tail as it rises.
  EXCT: [
    {id: 'strike', name: 'Strike', note: 'The hit and the ringing after it; swing and tail grow (sqrt curve, so the low half moves too)', draw(fb, x, y, v) {
      const r = isqrt(v * 127), a = 1 + idiv(r * 7, 127), len = 5 + idiv(r * 15, 127), cy = y + 9;
      hdots(fb, x + 1, cy, 23);
      let prev = cy;
      for (let i = 0; i < 22; i++) { const amp = i < len ? idiv(a * (len - i), len) : 0, yy = cy - idiv(COS[(i * 8) & 63] * amp, 256);   // starts at the peak = the hit
        if (i) line(fb, x + 1 + i, prev, x + 2 + i, yy); prev = yy; }
    }},
  ],
  // D: DECAY stays the firmware dial
  DEC: [{id: 'fw', name: 'Decay (kept)', note: 'Firmware decay tile', draw(fb, x, y, v) { draw_dial(fb, x, y, K.DECAY, v); }}],
  // E: TYPE. Chosen: pictogram + dots.
  TYPE: [
    {id: 'icondots', name: 'Pictogram + dots', note: 'Icon with five position dots underneath', label: v => RES_TYPES[typeIndex(v)], draw(fb, x, y, v) {
      const t = typeIndex(v); typeIcon(fb, x + 1, y + 0, t);
      for (let i = 0; i < 5; i++) { const dx = x + 4 + i * 4; if (i === t) rect(fb, dx - 1, y + 15, 3, 3, 1); else pixel(fb, dx, y + 16, 1); }
    }},
  ],
  // F: TONE (string loop damping / modal Q roll-off: dark .. bright). Chosen: spectrum.
  TONE: [
    {id: 'bars', name: 'Spectrum', note: 'Six bands that tilt from dark to bright', draw(fb, x, y, v) {
      for (let i = 0; i < 6; i++) { const h = clamp(8 + idiv((v - 64) * (i * 2 - 5) * 7, 64 * 5), 1, 16); rect(fb, x + 1 + i * 4, y + 18 - h, 3, h, 1); }
    }},
  ],
  // G: STRUCTURE. Chosen: spring, no end bars.
  STRC: [
    {id: 'spring', name: 'Spring', note: 'Zigzag coil; more and tighter turns with structure', draw(fb, x, y, v) {
      const n = 2 + idiv(v * 3 + 63, 127), span = 22; let px = x + 1, py = y + 9;
      for (let i = 1; i <= n * 2; i++) { const nx = x + 1 + idiv(i * span, n * 2), ny = i === n * 2 ? y + 9 : (i & 1 ? y + 4 : y + 14); line(fb, px, py, nx, ny); px = nx; py = ny; }
    }},
  ],
  // H: POSITION. Chosen: pluck, no end bars.
  POS: [
    {id: 'pluck', name: 'Pluck', note: 'String pulled out at the excitation point', draw(fb, x, y, v) {
      const p = x + 2 + idiv(v * 19 + 63, 127), base = y + 14, top = y + 6;
      hdots(fb, x + 1, base, 23); line(fb, x + 1, base, p, top); line(fb, p, top, x + 22, base);
      rect(fb, p - 1, top - 4, 3, 2, 1); pixel(fb, p, top - 2, 1);
    }},
  ],
};

/** Scrolling drive wave, centre cy, amplitude rail a, width w, thickness th. 0..64: amplitude 0 -> rails;
 *  64..127: gain keeps rising, so it clips into a square, and the clipped tops get 1px fuzz. */
function fuzzWave(fb, x, cy, w, a, v, t, th) {
  const amp = v <= 64 ? idiv(v * a * 256, 64) : a * 256 + idiv((v - 64) * a * 256 * 2, 63);   // x256, gain x1..x3 above 64
  const ph = idiv(t, 40), f = idiv(t, 70);
  let prev = null;
  for (let i = 0; i < w; i++) {
    let s = idiv(SIN[(idiv(i * 64, 14) + ph) & 63] * idiv(amp, 256) + (SIN[(idiv(i * 64, 14) + ph) & 63] < 0 ? -128 : 128), 256);
    const top = s >= a || s <= -a; s = clamp(s, -a, a);
    const fz = v > 64 ? idiv(v - 64, 16) : 0, hh = hash(i * 13 + f);   // fuzz density 0..3 of 4, depth 1..2
    if (top && (hh & 3) < fz) s -= (s > 0 ? 1 : -1) * (v > 110 && (hh & 4) ? 2 : 1);
    const yy = cy - s;
    for (let k = 0; k < th; k++) { if (prev !== null) line(fb, x + i, prev + k, x + 1 + i, yy + k); else pixel(fb, x + 1, yy + k, 1); }
    prev = yy;
  }
}

// ---------- FILTER ----------
export const FILTER = {
  ATK: [{id: 'fw', name: 'Attack (kept)', note: 'Firmware attack tile', draw(fb, x, y, v) { draw_dial(fb, x, y, K.ATTACK, v); }}],
  DEC: [{id: 'fw', name: 'Decay (kept)', note: 'Firmware decay tile', draw(fb, x, y, v) { draw_dial(fb, x, y, K.DECAY, v); }}],
  // C: envelope DELAY
  DLY: [
    {id: 'step', name: 'Gate step', note: 'Flat floor while waiting, then a hard step up that stays open', draw(fb, x, y, v) {
      vdots(fb, x + 5, y + 1, 17); rect(fb, x + 4, y + 15, 3, 3, 1); pixel(fb, x + 5, y + 16, 0);
      const s = x + 5 + idiv(v * 17 + 63, 127);   // 0 = on the axis (no delay), 127 = right edge
      if (s > x + 5) rect(fb, x + 5, y + 17, s - x - 5, 1, 1);
      rect(fb, s, y + 3, 1, 15, 1); rect(fb, s, y + 3, x + 23 - s, 1, 1);
    }},
  ],
  // D: DRIVE
  DRV: [
    {id: 'fuzz-fat', name: 'Fuzz fat', note: 'Scrolling wave that gets thicker (1 to 3px) as drive rises; pixels drop out from 100 up', animated: true, draw(fb, x, y, v, c) {
      const t = c?.t ?? 0; fuzzWave(fb, x, y + 9, 22, 7, v, t, 1 + idiv(v * 2 + 63, 127));
      if (v > 100) { const k = idiv((v - 100) * 14, 27), f = idiv(t, 70);   // deterioration: up to ~1/5 of the pixels drop out
        for (let i = 0; i < 24; i++) for (let j = 0; j < 19; j++) if ((hash(i * 31 + j * 7 + f * 101) & 63) < k) pixel(fb, x + i, y + j, 0); }
    }},
  ],
  // E+F: BASE / WIDTH stay as the firmware pair with a 1px corner radius (applied in screens.js for v2 layouts).
  BASE: [{id: 'fw', name: 'Base/width (rounded)', note: 'Firmware pair, 1px corner radius', pair: true, draw() {}}],
  WDTH: [{id: 'fw', name: '-', note: '', draw() {}}],
  // G: RESONANCE
  RES: [
    {id: 'bell', name: 'Bell', note: 'Flat at 0; a peak that grows taller and narrower', draw(fb, x, y, v) {
      const base = y + 17, w = 7 - idiv(v * 5, 127), h = idiv(v * 16, 127); hdots(fb, x + 1, base, 23);   // flat at 0
      let prev = base; for (let i = 0; i <= 22; i++) { const d = i - 11, yy = base - idiv(h * w * w * (121 - d * d), 121 * (w * w + d * d)); if (i) line(fb, x + i, prev, x + 1 + i, yy); prev = yy; }   // tails pinned to the base
    }},
  ],
  ENV: [{id: 'fw', name: 'Env ± (kept)', note: 'Firmware bipolar dial', draw(fb, x, y, v) { draw_dial(fb, x, y, K.BIPOLAR, v); }}],
};

// ---------- AMP ----------
// What the parameters do (firmware/src/core/amp.h, fx_parameters.h):
//   CURV: exponent 4^((v-64)/64) on both attack and decay; 64 = straight, <64 bows out (fast), >64 bows in (slow start, snappy tail).
//   TYPE: ONE (full attack+decay, gate ignored), GATE (holds while the gate is open), LOOP (re-attacks while the gate is open).
//   AMF:  0..8 = tempo tags 1/2..1/512, 9..127 = 0.25 Hz .. 3 kHz exponential. Slow = tremolo, above ~20 Hz it becomes a tone (sidebands).
//   AMD:  gain = 1 - d + d*sin. 0 = no modulation, 64 = full tremolo (dips to silence), 127 = the sine flips sign = ring modulation.
export const AMP_TYPES = ['ONE', 'GATE', 'LOOP'];
export const ampTypeIndex = v => v < 3 ? v : Math.min(2, idiv(v * 3, 128));
/** AMF raw value -> position on the free log scale 0..127 (tempo tags placed where they land at 120 BPM: 1/2 = 1 Hz). */
const amfPos = v => v < 9 ? 9 + idiv((v + 2) * 871, 100) : v;   // tempo tags sit where they land on the Hz axis (120 BPM): 1/2 = 1 Hz .. 1/512 = 256 Hz
/** AMF label: tempo tags show their division. */
const amfLabel = v => v < 9 ? '1/' + (2 << v) : 'AMF';
/** Phase step per pixel (LUT steps x16) for AMF position p: 0.5 cycle per 22px at the bottom, doubling every 24 steps, capped at a 3px period (2px aliases to a flat line). */
function amfStep(p) { const q = clamp(p - 9, 0, 118), o = idiv(q, 24), f = q % 24; return Math.min(341, idiv(64 * 16 * ((24 + f) << o), 24 * 44)); }
/** Gain x256 for depth d (0..127) at LUT phase a: 1 - d + d*sin. Range -256..256. */
const ampGain = (d, a) => 256 - idiv(d * 256, 127) + idiv(d * SIN[a & 63], 127);
const scrollPx = t => idiv(t, 60);   // animated tiles scroll ~16 px/s; denser waves therefore pulse faster

/** CURV shape: blend of straight and cubic, p and result 0..256. */
function curveAt(p, v) {
  const w = v < 64 ? 64 - v : v - 64, q = 256 - p;
  const cubic = v < 64 ? 256 - idiv(q * q * q, 65536) : idiv(p * p * p, 65536);
  return idiv(p * (64 - w) + cubic * w, 64);
}
function plot(fb, x0, n, fy) { let prev = fy(0); for (let i = 1; i <= n; i++) { const y = fy(i); line(fb, x0 + i - 1, prev, x0 + i, y); prev = y; } }

/** TYPE pictograms in a 22x12 box: envelope shapes. */
function ampTypeIcon(fb, x, y, type) {
  const b = y + 11;
  hdots(fb, x, b, 22);
  if (type === 0) { line(fb, x + 1, b, x + 5, y + 1); line(fb, x + 5, y + 1, x + 20, b); }                                     // ONE: one hump
  else if (type === 1) { line(fb, x + 1, b, x + 4, y + 1); rect(fb, x + 4, y + 1, 11, 1, 1); line(fb, x + 14, y + 1, x + 20, b); }   // GATE: hold plateau
  else for (let k = 0; k < 3; k++) { const s = x + 1 + k * 7; line(fb, s, b, s + 2, y + 1); line(fb, s + 2, y + 1, s + 7, b); }   // LOOP: repeats
}
/** TYPE with the gate drawn underneath (24x19): what the envelope does while the key is held and after release. */
function ampTypeGate(fb, x, y, type) {
  const g0 = x + 2, g1 = x + 15, b = y + 13, top = y + 2;
  rect(fb, g0, y + 16, g1 - g0, 2, 1); hdots(fb, g1 + 1, y + 17, 7);           // gate bar (held), then released
  vdots(fb, g1, y + 1, 13);                                                     // release moment
  hdots(fb, x + 1, b, 23);
  if (type === 0) { line(fb, g0, b, g0 + 3, top); line(fb, g0 + 3, top, g0 + 11, b); }
  else if (type === 1) { line(fb, g0, b, g0 + 3, top); rect(fb, g0 + 3, top, g1 - g0 - 3, 1, 1); line(fb, g1, top, x + 21, b); }
  else { for (let k = 0; k < 3; k++) { const s = g0 + k * 5; line(fb, s, b, s + 1, top); line(fb, s + 1, top, s + 5, b); } }
}

/** AM'd carrier: vertical bars every 2px whose height follows |gain|. w px, centre cy, half-height h. */
function amBars(fb, x, cy, w, h, d, p, t) {
  const st = amfStep(p), off = t === undefined ? 0 : scrollPx(t);
  for (let i = 0; i < w; i += 2) { const g = ampGain(d, (((i + off) * st) >> 4) + 48), a = idiv((g < 0 ? -g : g) * h + 128, 256);
    rect(fb, x + i, cy - a, 1, a * 2 + 1, 1); }
}
/** Gain curve: unity at y+top, zero at the dotted mid line, -1 at the bottom (ring-mod zone). */
function gainCurve(fb, x, y, w, h, d, p, t) {
  const st = amfStep(p), off = t === undefined ? 0 : scrollPx(t), half = idiv(h - 1, 2), mid = y + half;
  hdots(fb, x, mid, w);
  plot(fb, x, w - 1, i => mid - idiv(ampGain(d, (((i + off) * st) >> 4) + 48) * half, 256));
}

/** Symmetric AM wave: amplitude = depth (0 = flat on the centre line), density = AMF, scrolls with time. */
function amWave(fb, x0, w, mid, half, d, p, t) {
  const st = amfStep(p), off = scrollPx(t);
  plot(fb, x0, w - 1, i => mid - idiv(idiv(d * SIN[(((i + off) * st) >> 4) & 63], 127) * half, 256));
}

export const AMP = {
  ATK: [{id: 'fw', name: 'Attack (kept)', note: 'Firmware attack tile', draw(fb, x, y, v) { draw_dial(fb, x, y, K.ATTACK, v); }}],
  DEC: [{id: 'fw', name: 'Decay (kept)', note: 'Firmware decay tile', draw(fb, x, y, v) { draw_dial(fb, x, y, K.DECAY, v); }}],
  // C: CURVE (replaces the firmware curve dial)
  CURV: [
    {id: 'curve', name: 'Curve', note: 'Response line bowing away from a dotted straight reference, no box', draw(fb, x, y, v) {
      const x0 = x + 1, b = y + 17;
      for (let i = 0; i <= 22; i += 3) pixel(fb, x0 + i, b - idiv(i * 16, 22), 1);
      plot(fb, x0, 22, i => b - idiv(curveAt(idiv(i * 256, 22), v) * 16, 256));
    }},
  ],
  // D: TYPE (ONE / GATE / LOOP)
  TYPE: [
    {id: 'icondots', name: 'Pictogram + dots', note: 'Existing style (resonator TYPE): envelope icon with three position dots', label: v => AMP_TYPES[ampTypeIndex(v)], draw(fb, x, y, v) {
      const t = ampTypeIndex(v); ampTypeIcon(fb, x + 1, y + 1, t);
      for (let i = 0; i < 3; i++) { const dx = x + 8 + i * 4; if (i === t) rect(fb, dx - 1, y + 15, 3, 3, 1); else pixel(fb, dx, y + 16, 1); }
    }},
  ],
  // E: AMF singles + combined AMF+AMD (span 2: replaces E and F)
  AMF: [
    {id: 'gauge-wave', name: 'Gauge + wave', span: 2, note: 'Left: log half gauge, the needle gives the exact AMF position (like LFO SPD). Right: AM wave in a box, flat at AMD 0', animated: true, draw(fb, x, y, v, c) {
      const d = c?.vals?.[5] ?? 64, p = amfPos(v); halfGauge.draw(fb, x, y, p);
      rframe(fb, x + 26, y + 1, 25, 17, 1); hdots(fb, x + 28, y + 9, 21); amWave(fb, x + 28, 21, y + 9, 6, d, p, c?.t ?? 0);
    }},
  ],
  // F: AMD is part of the combined AMF+AMD box
  AMD: [{id: 'x', name: '-', note: '', draw() {}}],
  // G: PAN: chosen center bar (existing)
  PAN: [{id: 'center', name: 'Center bar', note: 'Existing center-bar dial', draw(fb, x, y, v) { centerBar.draw(fb, x, y, v); }}],
  VOL: [{id: 'fw', name: 'Volume (kept)', note: 'Firmware knob', draw(fb, x, y, v) { draw_dial(fb, x, y, K.REGULAR, v); }}],
};

/** Dial lists for a page that keeps most firmware dials: `keep` entries are not drawn over. */
const KEEP = [{id: 'keep', name: 'Firmware', note: '', keep: true, draw() {}}];
const keepAll = (keys, own) => ({...Object.fromEntries(keys.map(k => [k, KEEP])), ...own});

export const PAGES = {
  RESONATOR: {title: 'Resonator', order: ['TUNE', 'MIX', 'EXCT', 'DEC', 'TYPE', 'TONE', 'STRC', 'POS'], dials: RESONATOR},
  FILTER: {title: 'Filter', order: ['ATK', 'DEC', 'DLY', 'DRV', 'BASE', 'WDTH', 'RES', 'ENV'], dials: FILTER},
  AMP: {title: 'Amp', order: ['ATK', 'DEC', 'CURV', 'TYPE', 'AMF', 'AMD', 'PAN', 'VOL'], dials: AMP},
  // FX: new layout, not in the firmware yet, so it draws its own labels over the old FX frame.
  // Shared FX setup pages and MASTER (firmware layout and labels kept): only the listed dials change, the rest stay as the firmware draws them.
  // The new delay rings / reverb cloud replace the old rings / cube everywhere they appeared.
  DELAY: {title: 'Delay', order: ['TIME', 'PING', 'WIDTH', 'FDBK', 'HPF', 'LPF', 'REV', 'VOL'], dials: keepAll(['TIME', 'PING', 'WIDTH', 'FDBK', 'HPF', 'LPF', 'VOL'], {REV: REVERB_SENDS})},
  REVERB: {title: 'Reverb', order: ['PRE', 'DEC', 'FREQ', 'GAIN', 'HPF', 'LPF', 'WIDTH', 'VOL'], dials: keepAll(['FREQ', 'GAIN', 'HPF', 'LPF', 'WIDTH', 'VOL'], {
    PRE: FILTER.DLY,   // predelay uses the filter envelope DELAY dial
    DEC: [{id: 'decay', name: 'Decay', note: 'Firmware decay tile', draw(fb, x, y, v) { draw_dial(fb, x, y, K.DECAY, v); }}]})},
  MASTER: {title: 'Master', order: ['VOL', 'DRIVE', 'D.RET', 'R.RET'], dials: keepAll(['VOL', 'DRIVE'], {'D.RET': DELAY_SENDS, 'R.RET': REVERB_SENDS})},
  FX: {title: 'FX', order: ['DRV', 'BIAS', 'TONE', 'TYPE', 'DSND', 'RSND', 'SRR', 'BITS'], dials: {...FX, DRV: FILTER.DRV}, labels: FX_LABELS, value: FX_VALUE},
};
/** Default choice per dial = first variant. choices: {RESONATOR: {TUNE: 'arc', ...}, FILTER: {...}} */
export function defaultChoices() {
  const c = {}; for (const [p, P] of Object.entries(PAGES)) { c[p] = {}; for (const k of P.order) c[p][k] = P.dials[k][0].id; } return c;
}
export const variantOf = (page, key, choices) => { const list = PAGES[page].dials[key]; return list.find(d => d.id === choices?.[page]?.[key]) || list[0]; };

/** Paint the chosen variants over a v2 frame of the FILTER or RESONATOR page. vals = 8 raw values, sel = selected index or 255. */
export function drawPageDials(fb, page, vals, choices, t, sel = 255) {
  const P = PAGES[page];
  if (P.labels) P.order.forEach((key, i) => {   // own labels: clear the whole slot (dial + label row) and write the new label / value
    const x = 20 + (i % 4) * 27, y = i < 4 ? 11 : 39, v = Math.min(127, vals[i]), d = variantOf(page, key, choices);
    rect(fb, x - 1, y, 26, 25, 0);
    if (sel === i) { rrect(fb, x, y + 19, 24, 6, 1); ctext(fb, x + 12, y + 20, P.value?.[key] ? P.value[key](v) : String(v), 0); }
    else ctext(fb, x + 12, y + 20, d.label ? d.label(v) : P.labels[key], 1);
  });
  P.order.forEach((key, i) => {
    const d = variantOf(page, key, choices); if (d.pair || d.keep || key === 'WDTH') return;     // the firmware BASE/WIDTH pair stays as rendered
    if (page === 'FILTER' && key === 'RES' && variantOf(page, 'BASE', choices).span === 3) return;   // folded into a 3-slot BASE graph
    if (i % 4 && P.order.slice(i - (i % 4), i).some((k, j) => (variantOf(page, k, choices).span || 1) > i - (i - (i % 4) + j))) return;   // covered by a wide dial to its left
    const x = 20 + (i % 4) * 27, y = i < 4 ? 11 : 39, w = (d.span || 1) * 27 - 3;
    rect(fb, x - 1, y, w + 2, 19, 0);
    d.draw(fb, x, y, Math.min(127, vals[i]), {t, sel: sel === i, vals: vals.map(q => Math.min(127, q))});
    if (d.label && sel !== i) { rect(fb, x, y + 19, 24, 6, 0); ctext(fb, x + 12, y + 20, d.label(vals[i]), 1); }
  });
}

/** Dial lab entries for the chosen page dials (24x19 tiles; kept firmware tiles are already in the lab). */
export const pageLabVariants = Object.entries(PAGES).flatMap(([page, P]) => P.order.flatMap(k => P.dials[k]
  .filter(d => !d.pair && !d.keep && d.id !== 'fw').map(d => ({id: 'pg-' + page.toLowerCase() + '-' + k.toLowerCase(), name: P.title + ' ' + k + ': ' + d.name, note: d.note, animated: d.animated,
    draw: (fb, x, y, v, c) => d.draw(fb, x, y, v, {...c, sel: false, vals: Array(8).fill(v)})}))));

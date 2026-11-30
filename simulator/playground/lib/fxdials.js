// FX page dials (thread "Ideate FX page OLED design"), chosen. Agreed layout (docs/firmware/signal/fx-mod-mixer.md,
// "Agreed redesign"): DRIVE BIAS TONE TYPE / DEL REV SRR BITS. Not in the firmware yet, so the Page dials tab draws
// the whole page (dials and labels) over the current FX frame. Same tile contract as pagedials.js:
// draw(fb, x, y, v, c) paints a 24x19 tile; v = raw 0..127; c = {t, sel, vals}. Integer maths + LUT only.
import {pixel, rect, line, ring, hdots, rframe, idiv} from './fb.js';
import {SIN} from './anim.js';
import {variants} from './variants.js';
const centerBar = variants.find(d => d.id === 'center-bar');
const clamp = (v, a, b) => v < a ? a : v > b ? b : v;
function plot(fb, x0, n, fy) { let prev = fy(0); for (let i = 1; i <= n; i++) { const y = fy(i); line(fb, x0 + i - 1, prev, x0 + i, y); prev = y; } }

// Six drive types (owner decision), extendable later.
export const DRIVE_TYPES = ['SOFT', 'SCRM', 'DIST', 'FUZZ', 'FOLD', 'HARD'];
export const driveTypeIndex = v => v < 6 ? v : Math.min(5, idiv(v * 6, 128));
const dots = (fb, x, y, n, k) => { for (let i = 0; i < n; i++) { const dx = x + 4 + i * 3; if (i === k) rect(fb, dx - 1, y + 15, 3, 3, 1); else pixel(fb, dx, y + 16, 1); } };

// ---------- lo-fi ----------
const srrHold = v => 1 + idiv(v * v, 127 * 18);              // SRR: hold length in px, 1..8
const bitsOf = v => 16 - idiv(v * 15, 127);                  // BITS 0 = 16 bit (off) .. 127 = 1 bit
const bitStep = v => 1 + idiv(v * 6, 127);                   // vertical quantum in px for the picture, 1..7
/** Sine with sample-and-hold (hold px) and amplitude quantum (q px), in a box. */
function crushBox(fb, x, y, w, h, hold, q, t) {
  rframe(fb, x, y, w, h, 1);
  const cy = y + idiv(h, 2), hh = idiv(h - 4, 2), off = t === undefined ? 0 : idiv(t, 90), per = 20;
  const at = i => { const s = i - (i % hold); const a = idiv(SIN[idiv(((s + off) % per) * 64, per) & 63] * hh, 256); return cy - (q > 1 ? idiv(a + (a < 0 ? -idiv(q, 2) : idiv(q, 2)), q) * q : a); };
  plot(fb, x + 2, w - 5, i => clamp(at(i), y + 2, y + h - 3));
}

/** TYPE pictograms 22x12: one hand-shaped period per type (amplitude 5px), so each reads differently at a glance.
 *  SOFT plain sine; SCRM rounded shoulders; DIST full square; FUZZ square top, small soft bottom, dead gaps at the
 *  zero crossings; FOLD tops folded back (M / W); HARD sine sliced flat at 3/5 with sharp corners. */
function typeY(type, i) {
  const s = SIN[idiv(i * 64, 20) & 63], a = s < 0 ? -s : s, sg = s < 0 ? -1 : 1;   // a 0..256
  switch (type) {
    case 0: return idiv(s * 5 + sg * 128, 256);
    case 1: { const q = 256 - a; return sg * (5 - idiv(5 * q * q, 65537)); }                                 // 5 * (1 - (1-a)^2)
    case 2: return a < 30 ? 0 : sg * 5;
    case 3: return a < 70 ? 0 : s > 0 ? 5 : -2;
    case 4: { const u = idiv(a * 9, 256); return sg * (u <= 5 ? u : 10 - u); }                               // folds at 5
    default: return sg * Math.min(3, idiv(a * 5 + 128, 256));
  }
}
function typeIcon(fb, x, y, type) {
  hdots(fb, x + 1, y + 6, 21);
  plot(fb, x + 1, 20, i => y + 6 - typeY(type, i));
}

// ---------- send dials (DEL / REV; also usable for the master returns and the setup pages) ----------
// v = send amount 0..127. Delay = discrete repeats; reverb = one continuous tail. 0 = empty outline only.
/** Dotted circle from the LUT: every other of 32 points. */
const dotRing = (fb, cx, cy, r) => { for (let a = 0; a < 64; a += 2) pixel(fb, cx + idiv(r * SIN[a] + (SIN[a] < 0 ? -128 : 128), 256), cy - idiv(r * SIN[(a + 16) & 63] + (SIN[(a + 16) & 63] < 0 ? -128 : 128), 256), 1); };
const DELAY_SENDS = [
  {id: 'rings', name: 'Rings from centre', note: 'Your rings (radius 2/4/6/8) growing outward from a centre dot. Each ring fades in dotted before it turns solid, so every step of the knob shows; the dotted outer ring marks the maximum', draw(fb, x, y, v) {
    const cx = x + 12, cy = y + 9;
    pixel(fb, cx, cy, 1);
    for (let k = 0; k < 4; k++) { const r = 2 + k * 2, lo = k * 32, solid = v >= lo + 16 || (k === 3 && v === 127);
      if (solid) ring(fb, cx, cy, r, 1);
      else if (v > lo) dotRing(fb, cx, cy, r);
      else if (k === 3) dotRing(fb, cx, cy, r); } }},
];
const REVERB_SENDS = [
  {id: 'cloud', name: 'Cloud', note: 'Dots appear at random places as the send rises; completely filled at 127', draw(fb, x, y, v) {
    rframe(fb, x + 1, y + 1, 22, 17, 1); const L = idiv(v * 128, 127);   // 0..128; each pixel has a fixed random threshold 0..127
    for (let i = 0; i < 20; i++) for (let j = 0; j < 15; j++) if ((hashp(hashp(j * 20 + i) + j * 20 + i) >> 1) < L) pixel(fb, x + 2 + i, y + 2 + j, 1); }},
];
const hashp = n => { n = ((n + 1) * 2654435761) >>> 0; n ^= n >>> 13; n = Math.imul(n, 0x5bd1e995) >>> 0; return (n ^ (n >>> 15)) & 255; };

// Chosen (owner): DRIVE = the FILTER page drive dial (wired in pagedials.js), BIAS center bar, TONE spectrum,
// TYPE wave + dots, DEL rings from the centre, REV random cloud, SRR stairs, BITS levels.
export const FX = {
  DRV: [],   // filled in pagedials.js with FILTER.DRV (fuzz fat), so both pages share one drive dial
  BIAS: [{id: 'center', name: 'Center bar', note: 'Existing center-bar dial (64 = symmetric)', draw(fb, x, y, v) { centerBar.draw(fb, x, y, v); }}],
  TONE: [{id: 'bars', name: 'Spectrum', note: 'Six bands that tilt from dark to bright (as resonator TONE)', draw(fb, x, y, v) {
    for (let i = 0; i < 6; i++) { const h = clamp(8 + idiv((v - 64) * (i * 2 - 5) * 7, 64 * 5), 1, 16); rect(fb, x + 1 + i * 4, y + 18 - h, 3, h, 1); } }}],
  TYPE: [
    {id: 'wave', name: 'Wave + dots', note: 'Hand-drawn wave per type: SOFT rounded, SCRM soft square, DIST hard square, FUZZ lopsided + gated, FOLD folded tops, HARD sliced tops', label: v => DRIVE_TYPES[driveTypeIndex(v)], draw(fb, x, y, v) {
      const k = driveTypeIndex(v); typeIcon(fb, x + 1, y + 1, k); dots(fb, x, y, 6, k); }},
  ],
  DSND: DELAY_SENDS,
  RSND: REVERB_SENDS,
  SRR: [
    {id: 'stairs', name: 'Stairs', note: 'A sine held in steps that get wider', draw(fb, x, y, v) { crushBox(fb, x + 1, y + 1, 22, 17, srrHold(v), 1); }},
  ],
  BITS: [
    {id: 'levels', name: 'Levels', note: 'A sine snapped to fewer and fewer levels', draw(fb, x, y, v) { crushBox(fb, x + 1, y + 1, 22, 17, 1, bitStep(v)); }},
  ],
};
/** Labels and selected-value text for the FX page (the page draws its own labels: the firmware FX view still has the old layout). */
export const FX_LABELS = {DRV: 'DRIVE', BIAS: 'BIAS', TONE: 'TONE', TYPE: 'TYPE', DSND: 'DEL', RSND: 'REV', SRR: 'SRR', BITS: 'BITS'};
const signed = v => (v > 64 ? '+' : '') + (v - 64);
export const FX_VALUE = {BIAS: signed, TONE: signed, TYPE: v => DRIVE_TYPES[driveTypeIndex(v)], BITS: v => bitsOf(v) + 'B'};

// Locked track header (left column), 18px wide. h = {track,family,role,vol,delay,reverb}; vol/delay/reverb 0..127.
// All numbers below are the chosen design; port to source.c as rect/pixel calls with these constants.
import {rect, rrect, pixel, textP, idiv} from './fb.js';
import {label_font} from './font.js';

export const HEADER = {
  width: 18, trackH: 12, gap: 2, voiceH: 13, left: 1,            // blocks; track number and voice name share the 1px left margin
  vol: {x: 0, w: 8, bottom: 62, rows: 12, rowH: 2, pitch: 3},      // hollow-end segmented bar
  send: {x: 11, pitch: 4, w: 2, rows: 11, bottom: 61, step: 3},    // plain 2px vertical bars, delay then reverb
};
const two = n => String(Math.min(99, n)).padStart(2, '0');
const lit = (v, n) => idiv(v * n + 126, 127);
const big = (fb, x, y, str, on) => { for (let n = 0; n < str.length; n++) for (let r = 0; r < 5; r++) for (let c = 0; c < 3; c++)
  if (label_font[26 + +str[n]][r] & (1 << (2 - c))) rect(fb, x + n * 7 + c * 2, y + r * 2, 2, 2, on); };
/** Two-line machine name flush left, proportional glyphs with a constant 1px gap (trims the font's blank cell columns). */
function machineName(fb, x, y, family, role, on) { textP(fb, x, y, family, on, 1); textP(fb, x, y + 6, role, on, 1); }

export function drawTrackHeader(fb, h) {
  const c = HEADER, vy = c.trackH + c.gap;
  rrect(fb, 0, 0, c.width, c.trackH, 1); big(fb, c.left, 1, two(h.track), 0);
  rrect(fb, 0, vy, c.width, c.voiceH, 1); machineName(fb, c.left, vy + 1, h.family, h.role, 0);
  const v = c.vol, k = lit(h.vol, v.rows);
  for (let i = 0; i < v.rows; i++) { const y = v.bottom - i * v.pitch;
    if (i < k) rect(fb, v.x, y, v.w, v.rowH, 1); else { pixel(fb, v.x, y, 1); pixel(fb, v.x + v.w - 1, y, 1); } }
  [h.delay, h.reverb].forEach((val, col) => { const s = c.send, kk = lit(val, s.rows);
    for (let i = 0; i < kk; i++) rect(fb, s.x + col * s.pitch, s.bottom - i * s.step, s.w, s.step, 1); });
}

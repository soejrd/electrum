// Piano octave dial: four keys with the note name (C4 = 60) on the bottom edge. Shared by resonator TUNE (24..96) and trigger ROOT (0..127).
import {pixel, rect, idiv, textP, textPWidth} from './fb.js';
const clamp = (v, a, b) => v < a ? a : v > b ? b : v;
/** Note name for a MIDI note: C4 = 60. Sharps get a small 3x5 '#'. */
const NOTE = ['C', 'C#', 'D', 'D#', 'E', 'F', 'F#', 'G', 'G#', 'A', 'A#', 'B'];
export function noteName(n) { const name = NOTE[n % 12]; return name + String(idiv(n, 12) - 1); }
function noteText(fb, cx, y, n, on) {
  const name = NOTE[n % 12], oct = String(idiv(n, 12) - 1), sharp = name.length > 1, letter = name[0];
  const w = textPWidth(letter) + (sharp ? 4 : 0) + 1 + textPWidth(oct); let tx = cx - idiv(w, 2);
  textP(fb, tx, y, letter, on, 1); tx += textPWidth(letter) + 1;
  if (sharp) { rect(fb, tx, y + 1, 3, 1, on); rect(fb, tx, y + 3, 3, 1, on); pixel(fb, tx, y, on); pixel(fb, tx + 2, y + 4, on); pixel(fb, tx + 1, y + 2, on); tx += 4; }
  textP(fb, tx, y, oct, on, 1);
}
/** Piano octave (Sjoerd's design; resonator TUNE and trigger ROOT): 20x13 frame, 4 white keys, 3 black keys (3x7); note name (C4 = no transpose)
 *  sits on the bottom edge with a 1px black halo so it reads over the key lines. */
export function pianoOctave(fb, x, y, v, lo = 24, hi = 96) {
  const kx = x + 2, ky = y + 2;
  rect(fb, kx, ky, 20, 1, 1); rect(fb, kx, ky + 12, 20, 1, 1); rect(fb, kx, ky, 1, 13, 1); rect(fb, kx + 19, ky, 1, 13, 1);
  for (const s of [5, 10, 15]) { rect(fb, kx + s, ky, 1, 13, 1); rect(fb, kx + s - 2, ky, 3, 7, 1); }
  const n = clamp(v, lo, hi), cx = x + 12, ty = y + 11;
  for (const [dx, dy] of [[-1, -1], [0, -1], [1, -1], [-1, 0], [1, 0], [-1, 1], [0, 1], [1, 1]]) noteText(fb, cx + dx, ty + dy, n, 0);
  noteText(fb, cx, ty, n, 1);
}


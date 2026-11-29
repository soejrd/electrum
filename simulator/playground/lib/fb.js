// 1-bit 128x64 framebuffer with the exact byte layout of simulator/display/source.c:
// SSD130x vertical pages, byte (y>>3)*128+x, bit y&7. 1024 bytes.
// Function names and argument order mirror the C helpers so a prototype ports
// to source.c line by line: pixel(fb,x,y,on), rect(fb,x,y,w,h,on), line(...), text(...).
// Integer maths only: use idiv() wherever C would divide ints (C truncates toward zero).
import {label_font} from './font.js';

export const W = 128, H = 64, BYTES = 1024;
export const createFb = () => new Uint8Array(BYTES);
export const idiv = (a, b) => (a / b) | 0;

export function clear(fb, on = 0) { fb.fill(on ? 255 : 0); }
export function pixel(fb, x, y, on) {
  if (x < 0 || x >= W || y < 0 || y >= H) return;
  const bit = 1 << (y & 7), i = (y >> 3) * W + x;
  if (on) fb[i] |= bit; else fb[i] &= ~bit;
}
export function get(fb, x, y) {
  if (x < 0 || x >= W || y < 0 || y >= H) return 0;
  return (fb[(y >> 3) * W + x] >> (y & 7)) & 1;
}
export function rect(fb, x, y, w, h, on) {
  for (let j = 0; j < h; j++) for (let i = 0; i < w; i++) pixel(fb, x + i, y + j, on);
}
/** Outline rectangle (1px). */
export function frame(fb, x, y, w, h, on = 1) {
  rect(fb, x, y, w, 1, on); rect(fb, x, y + h - 1, w, 1, on);
  rect(fb, x, y + 1, 1, h - 2, on); rect(fb, x + w - 1, y + 1, 1, h - 2, on);
}
/** XOR a region, as the firmware does for active parameter locks. Clipped. */
export function invert(fb, x, y, w, h) {
  for (let yy = y; yy < y + h; yy++) for (let xx = x; xx < x + w; xx++)
    if (xx >= 0 && xx < W && yy >= 0 && yy < H) fb[(yy >> 3) * W + xx] ^= 1 << (yy & 7);
}
/** Bresenham line; identical to dial_line() in dials.h when on=1. */
export function line(fb, x, y, tx, ty, on = 1) {
  const dx = tx > x ? tx - x : x - tx, sx = x < tx ? 1 : -1;
  const dy = ty > y ? y - ty : ty - y, sy = y < ty ? 1 : -1;
  let error = dx + dy;
  for (;;) {
    pixel(fb, x, y, on);
    if (x === tx && y === ty) break;
    const twice = 2 * error;
    if (twice >= dy) { error += dy; x += sx; }
    if (twice <= dx) { error += dx; y += sy; }
  }
}
/** Midpoint circle; identical to dial_ring() in dials.h when on=1. */
export function ring(fb, cx, cy, radius, on = 1) {
  let dx = radius, dy = 0, error = 1 - radius;
  while (dx >= dy) {
    pixel(fb, cx + dx, cy + dy, on); pixel(fb, cx + dy, cy + dx, on);
    pixel(fb, cx - dy, cy + dx, on); pixel(fb, cx - dx, cy + dy, on);
    pixel(fb, cx - dx, cy - dy, on); pixel(fb, cx - dy, cy - dx, on);
    pixel(fb, cx + dy, cy - dx, on); pixel(fb, cx + dx, cy - dy, on);
    ++dy; if (error < 0) error += 2 * dy + 1; else { --dx; error += 2 * (dy - dx) + 1; }
  }
}
/** Filled disc using the same midpoint walk (spans instead of points). */
export function disc(fb, cx, cy, radius, on = 1) {
  let dx = radius, dy = 0, error = 1 - radius;
  while (dx >= dy) {
    rect(fb, cx - dx, cy + dy, 2 * dx + 1, 1, on); rect(fb, cx - dx, cy - dy, 2 * dx + 1, 1, on);
    rect(fb, cx - dy, cy + dx, 2 * dy + 1, 1, on); rect(fb, cx - dy, cy - dx, 2 * dy + 1, 1, on);
    ++dy; if (error < 0) error += 2 * dy + 1; else { --dx; error += 2 * (dy - dx) + 1; }
  }
}
/** Dotted horizontal/vertical guides as used in dials.h (every 2nd pixel). */
export function hdots(fb, x, y, w, on = 1, step = 2) { for (let i = 0; i < w; i += step) pixel(fb, x + i, y, on); }
export function vdots(fb, x, y, h, on = 1, step = 2) { for (let j = 0; j < h; j += step) pixel(fb, x, y + j, on); }

/** 50% checkerboard dither over a region (for dimming behind windows). */
export function dither(fb, x, y, w, h, phase = 0) {
  for (let yy = y; yy < y + h; yy++) for (let xx = x; xx < x + w; xx++)
    if (((xx + yy + phase) & 1) === 0) pixel(fb, xx, yy, 0);
}

// ---- Text: the firmware's original 4x5 font (font.h) ----
export function glyph(c) {
  if (c >= 'A' && c <= 'Z') return c.charCodeAt(0) - 65;
  if (c >= '0' && c <= '9') return 26 + c.charCodeAt(0) - 48;
  return c === '-' ? 36 : c === ':' ? 37 : c === '/' ? 38 : c === '.' ? 39 : -1;
}
/** text(fb,x,y,s,on,advance): advance 5 for labels, 4 for compact numbers. Unknown chars leave a gap. */
export function text(fb, x, y, s, on = 1, advance = 5) {
  for (let n = 0; n < s.length; n++) {
    const g = glyph(s[n]); if (g < 0) continue;
    for (let r = 0; r < 5; r++) for (let c = 0; c < 4; c++)
      if (label_font[g][r] & (1 << (3 - c))) pixel(fb, x + n * advance + c, y + r, on);
  }
}
export const textWidth = (s, advance = 5) => s.length ? (s.length - 1) * advance + 4 : 0;
/** Scaled glyphs (2x, 3x...) for big readouts; same font, integer scale. */
export function bigText(fb, x, y, s, scale = 2, on = 1, advance = 5) {
  for (let n = 0; n < s.length; n++) {
    const g = glyph(s[n]); if (g < 0) continue;
    for (let r = 0; r < 5; r++) for (let c = 0; c < 4; c++)
      if (label_font[g][r] & (1 << (3 - c))) rect(fb, x + (n * advance + c) * scale, y + r * scale, scale, scale, on);
  }
}

/** Rounded primitives: 1px corner radius = the four outermost corner pixels removed. Use these everywhere in v2 UI. */
export function rrect(fb, x, y, w, h, on = 1) { rect(fb, x, y, w, h, on); if (w > 2 && h > 2) { const c = on ? 0 : 1; pixel(fb, x, y, c); pixel(fb, x + w - 1, y, c); pixel(fb, x, y + h - 1, c); pixel(fb, x + w - 1, y + h - 1, c); } }
export function rframe(fb, x, y, w, h, on = 1) { frame(fb, x, y, w, h, on); if (w > 2 && h > 2) { const c = on ? 0 : 1; pixel(fb, x, y, c); pixel(fb, x + w - 1, y, c); pixel(fb, x, y + h - 1, c); pixel(fb, x + w - 1, y + h - 1, c); } }

/** Firmware scrollbar. The TRACK is a 3px-wide checkerboard; the THUMB is a hollow outlined 5px box (black inside),
 *  so position reads as the outlined part. x,y = top-left; h = track height (53 fits y=8..60). count <= visible: the thumb fills the track. */
export function scrollbar(fb, x, y, h, count, cursor, visible = 5) {
  for (let j = 0; j < h; j++) for (let i = 1; i <= 3; i++) if ((i + j) & 1) pixel(fb, x + i, y + j, 1);
  const th = count <= visible ? h : Math.max(7, idiv(h * visible, count)), t = count <= visible ? 0 : idiv((h - th) * cursor, count - 1);
  rect(fb, x, y + t, 5, th, 0); frame(fb, x, y + t, 5, th, 1);
}

// ---- Proportional text ('P' = proportional). The base font is 4 columns wide but many glyphs (T, I, J, 1, 2, ...)
// only use 3 and sit right-aligned in their cell, which shows up as uneven gaps at a fixed advance. textP trims each
// glyph to its ink columns and puts a constant gap (default 1px) between glyphs. Adds '+' and a 3px space.
const PLUS = [0, 2, 7, 2, 0];
function inkOf(c) {
  if (c === '+') return {rows: PLUS, min: 1, max: 3};
  const g = glyph(c); if (g < 0) return c === ' ' ? {rows: null, min: 0, max: 2} : null;
  const rows = label_font[g]; let min = 3, max = 0;
  for (const r of rows) for (let k = 0; k < 4; k++) if (r & (1 << (3 - k))) { if (k < min) min = k; if (k > max) max = k; }
  return {rows, min, max};
}
export function textPWidth(s, gap = 1) { let w = 0, first = true; for (const c of s) { const i = inkOf(c); if (!i) continue; w += (first ? 0 : gap) + i.max - i.min + 1; first = false; } return w; }
export function textP(fb, x, y, s, on = 1, gap = 1) {
  let cx = x;
  for (const c of s) { const i = inkOf(c); if (!i) continue;
    if (i.rows) for (let r = 0; r < 5; r++) for (let k = i.min; k <= i.max; k++) if (i.rows[r] & (1 << (3 - k))) pixel(fb, cx + k - i.min, y + r, on);
    cx += i.max - i.min + 1 + gap; }
}

/** Convert the framebuffer to the C array literal source.c/test fixtures use. */
export function toCArray(fb, name = 'frame') {
  const rows = [];
  for (let i = 0; i < BYTES; i += 16) rows.push(' ' + Array.from(fb.slice(i, i + 16), b => '0x' + b.toString(16).padStart(2, '0')).join(','));
  return `static const uint8_t ${name}[1024]={\n${rows.join(',\n')}\n};\n`;
}

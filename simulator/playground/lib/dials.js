// Port of simulator/display/dials.h (+ circle/needle/knob from source.c).
// 24x19 tiles, integer value 0..127, bipolar neutral 64. Pixel-identical to C
// (checked by tools/parity.mjs against source.wasm).
import {pixel, rect, line as dial_line, ring as dial_ring, idiv} from './fb.js';

export const MD_DIAL_WIDTH = 24, MD_DIAL_HEIGHT = 19, MD_DIAL_PAIR_WIDTH = 50;
export const K = Object.freeze({REGULAR:0, BIPOLAR:1, ATTACK:2, DECAY:3, HIGHPASS:4, LOWPASS:5, MODEL:6,
  TONE:7, STRUCTURE:8, POSITION:9, EXCITE:10, RESONANCE:11, DRIVE:12, CURVE:13, SWITCH3:14, SWITCH2:15,
  DELAY:16, REVERB:17, PAN:18});
export const KIND_NAMES = Object.keys(K);

export const circle = [0x7c0,0x1830,0x2008,0x4004,0x8002,0x8002,0x10001,
 0x10001,0x10001,0x10001,0x10001,0x8002,0x8002,0x4004,0x2008,0x1830,0x7c0];
export const needle = [[-5,5],[-6,3],[-7,0],[-6,-3],[-5,-5],[-3,-6],
 [-2,-7],[-1,-7],[0,-7],[1,-7],[2,-7],[3,-6],[5,-5],[6,-3],[7,0],[6,3],[5,5]];

/** Legacy SOURCE/TRIGGER knob centred on (cx,cy). */
export function knob(fb, cx, cy, value) {
  for (let y = 0; y < 17; y++) for (let x = 0; x < 17; x++) if (circle[y] & (1 << x)) pixel(fb, cx - 8 + x, cy - 8 + y, 1);
  const n = idiv(value * 16, 127), dx = needle[n][0], dy = needle[n][1];
  const ax = dx < 0 ? -dx : dx, ay = dy < 0 ? -dy : dy, steps = ax > ay ? ax : ay;
  for (let i = 0; i <= steps; i++) pixel(fb, cx + idiv(dx * i, steps), cy + idiv(dy * i, steps), 1);
}

const box = (fb, x, y, w) => { rect(fb,x+1,y+1,w,1,1);rect(fb,x+1,y+17,w,1,1);rect(fb,x+1,y+2,1,15,1);rect(fb,x+w,y+2,1,15,1); };

export function draw_base_width(fb, x, y, base, width) {
  base = Math.max(0, Math.min(127, base)); width = Math.max(0, Math.min(127, width));
  const low = 12 + idiv(base * 26 + 63, 127);
  let high = 12 + idiv((base + width) * 26 + 63, 127); if (high > 38) high = 38;
  box(fb, x, y, 48);
  for (let j = 3; j < 17; j += 2) { pixel(fb, x + low, y + j, 1); pixel(fb, x + high, y + j, 1); }
  const left = low - 10, right = high + 9;
  dial_line(fb, x + left, y + 16, x + low, y + 7);
  dial_line(fb, x + low, y + 7, x + high, y + 7);
  dial_line(fb, x + high, y + 7, x + right, y + 16);
}
export function draw_frequency_pair(fb, x, y, highpass, lowpass) {
  const low = 12 + idiv(highpass * 26 + 63, 127), high = 12 + idiv(lowpass * 26 + 63, 127);
  box(fb, x, y, 48);
  for (let j = 3; j < 17; j += 2) { pixel(fb, x + low, y + j, 1); pixel(fb, x + high, y + j, 1); }
  dial_line(fb, x + low - 10, y + 16, x + low, y + 7);
  if (low <= high) dial_line(fb, x + low, y + 7, x + high, y + 7);
  dial_line(fb, x + high, y + 7, x + high + 9, y + 16);
}
export function draw_shelf(fb, x, y, frequency, gain) {
  const knee = 5 + idiv(frequency * 35 + 63, 127), right = 3 + idiv((127 - gain) * 12 + 63, 127);
  box(fb, x, y, 48);
  for (let j = 3; j < 17; j += 2) pixel(fb, x + knee + 2, y + j, 1);
  dial_line(fb, x + 2, y + 3, x + knee, y + 3);
  dial_line(fb, x + knee, y + 3, x + knee + 4, y + right);
  dial_line(fb, x + knee + 4, y + right, x + 47, y + right);
}

export function draw_dial(fb, x, y, kind, value) {
  if (value < 0) value = 0; if (value > 127) value = 127;
  if (kind === K.DELAY) {
    dial_ring(fb, x + 12, y + 9, 8);
    if (value >= 32) dial_ring(fb, x + 12, y + 9, 6);
    if (value >= 64) dial_ring(fb, x + 12, y + 9, 4);
    if (value >= 96) dial_ring(fb, x + 12, y + 9, 2);
  } else if (kind === K.REVERB) {
    const height = idiv(value * 11, 127), top = 17 - height;
    rect(fb, x + 4, y + top, 11, height, 1);
    for (let column = 16; column < 20; ++column) {
      const bottom = 17 - idiv((column - 15) * 4, 5), ceiling = 5 - idiv((column - 15) * 4, 5);
      let first = bottom - height; if (first < ceiling + 1) first = ceiling + 1;
      rect(fb, x + column, y + first, 1, bottom - first, 1);
    }
    dial_line(fb,x+3,y+5,x+8,y+1);dial_line(fb,x+8,y+1,x+20,y+1);
    dial_line(fb,x+20,y+1,x+15,y+5);dial_line(fb,x+15,y+5,x+3,y+5);
    dial_line(fb,x+3,y+5,x+3,y+17);dial_line(fb,x+3,y+17,x+15,y+17);
    dial_line(fb,x+15,y+5,x+15,y+17);dial_line(fb,x+20,y+1,x+20,y+13);
    dial_line(fb,x+15,y+17,x+20,y+13);
    if (height) { for (let dot = 5; dot < 15; dot += 3) pixel(fb, x + dot, y + 16, 0); }
    else { dial_line(fb,x+8,y+1,x+8,y+13); dial_line(fb,x+8,y+13,x+20,y+13); }
  } else if (kind === K.PAN) {
    const indicator = value <= 64 ? 3 + idiv(value * 9, 64) : 12 + idiv((value - 64) * 9, 63);
    rect(fb, x + 3, y + 9, 19, 1, 1); rect(fb, x + indicator, y + 4, 1, 11, 1);
  } else if (kind === K.SWITCH3 || kind === K.SWITCH2) {
    rect(fb,x+4,y+4,16,1,1);rect(fb,x+4,y+12,16,1,1);
    rect(fb,x+2,y+6,1,5,1);rect(fb,x+21,y+6,1,5,1);
    pixel(fb,x+3,y+5,1);pixel(fb,x+20,y+5,1);
    pixel(fb,x+3,y+11,1);pixel(fb,x+20,y+11,1);
    const offset = (kind === K.SWITCH2 ? (value ? 2 : 0) : (value < 3 ? value : 2)) * 6;
    rect(fb,x+4+offset,y+6,4,5,1);
    rect(fb,x+3+offset,y+7,1,3,1);rect(fb,x+8+offset,y+7,1,3,1);
  } else if (kind === K.CURVE) {
    for (let j = 1; j < 18; j += 2) pixel(fb, x + 5, y + j, 1);
    let previous = 4;
    const weight = value < 64 ? 64 - value : value - 64;
    for (let i = 0; i <= 14; i++) {
      const linear = i * 14 * 14;
      const curved = value < 64 ? i * i * i : 14 * 14 * 14 - (14 - i) * (14 - i) * (14 - i);
      const next = 4 + idiv(13 * (linear * (64 - weight) + curved * weight), 14 * 14 * 14 * 64);
      if (i) dial_line(fb, x + 5 + i, y + previous, x + 6 + i, y + next);
      previous = next;
    }
  } else if (kind === K.EXCITE) {
    const body = [[14,3],[19,3],[22,6],[22,12],[19,15],[14,15],[11,12],[11,6],[14,3]];
    for (let i = 0; i < 8; i++) dial_line(fb, x + body[i][0], y + body[i][1], x + body[i + 1][0], y + body[i + 1][1]);
    if (value) {
      for (let i = 0; i < 3; i++) { const p = 1 + ((idiv(value, 4) + i * 3) % 8); rect(fb, x + p, y + 7 + i * 2, value > 64 ? 2 : 1, 1, 1); }
      const radius = 1 + idiv(value * 3, 127);
      dial_line(fb,x+16,y+9-radius,x+16+radius,y+9);
      dial_line(fb,x+16+radius,y+9,x+16,y+9+radius);
      dial_line(fb,x+16,y+9+radius,x+16-radius,y+9);
      dial_line(fb,x+16-radius,y+9,x+16,y+9-radius);
      pixel(fb, x + 16, y + 9, 1);
    }
  } else if (kind === K.RESONANCE) {
    box(fb, x, y, 21);
    const peak = 9 - idiv(value * 7, 127);
    dial_line(fb,x+2,y+16,x+5,y+peak);dial_line(fb,x+5,y+peak,x+8,y+9);
    dial_line(fb,x+8,y+9,x+15,y+9);
    dial_line(fb,x+15,y+9,x+18,y+peak);dial_line(fb,x+18,y+peak,x+20,y+16);
  } else if (kind === K.DRIVE) {
    for (let i = 2; i < 23; i += 2) { pixel(fb, x + i, y + 3, 1); pixel(fb, x + i, y + 15, 1); }
    let previous = 9;
    for (let i = 0; i < 20; i++) {
      const phase = i % 16, triangle = phase < 4 ? phase : phase < 12 ? 8 - phase : phase - 16;
      let sample = idiv(triangle * (3 + idiv(value * 9, 127)), 4);
      if (sample > 6) sample = 6; if (sample < -6) sample = -6;
      const next = 9 - sample;
      if (i) dial_line(fb, x + 1 + i, y + previous, x + 2 + i, y + next);
      previous = next;
    }
  } else if (kind === K.MODEL) {
    for (let i = 0; i < 4; i++) {
      const cx = x + 7 + (i % 2) * 10, cy = y + 5 + idiv(i, 2) * 9;
      if (value === i + 1) { rect(fb, cx - 1, cy - 2, 3, 5, 1); rect(fb, cx - 2, cy - 1, 5, 3, 1); }
      else pixel(fb, cx, cy, 1);
    }
    if (!value) rect(fb, x + 10, y + 9, 5, 1, 1);
  } else if (kind === K.TONE) {
    const glass = [[9,1],[15,1],[18,4],[18,8],[15,12],[15,14],[9,14],[9,12],[6,8],[6,4],[9,1]];
    for (let i = 0; i < 10; i++) dial_line(fb, x + glass[i][0], y + glass[i][1], x + glass[i + 1][0], y + glass[i + 1][1]);
    rect(fb,x+9,y+16,7,1,1);rect(fb,x+10,y+17,5,1,1);
    rect(fb,x+8,y+4,1,3,1);pixel(fb,x+9,y+3,1);
    const glow = 12 - idiv(value * 7 + 63, 127);
    dial_line(fb,x+10,y+12,x+11,y+glow);
    dial_line(fb,x+11,y+glow,x+13,y+glow);
    dial_line(fb,x+13,y+glow,x+14,y+12);
    if (value >= 32) { rect(fb,x+2,y+7,2,1,1); rect(fb,x+21,y+7,2,1,1); }
    if (value >= 64) { dial_line(fb,x+3,y+2,x+4,y+3); dial_line(fb,x+20,y+3,x+21,y+2); }
    if (value >= 96) { dial_line(fb,x+3,y+12,x+4,y+11); dial_line(fb,x+20,y+11,x+21,y+12); }
  } else if (kind === K.STRUCTURE) {
    const rx = 3 + idiv(value * 5 + 63, 127), ry = 7 - idiv(value * 3 + 63, 127);
    const cx = x + 12, cy = y + 9;
    dial_line(fb,cx,cy-ry,cx+rx,cy);dial_line(fb,cx+rx,cy,cx,cy+ry);
    dial_line(fb,cx,cy+ry,cx-rx,cy);dial_line(fb,cx-rx,cy,cx,cy-ry);
    dial_line(fb,cx,cy-ry,cx,cy+ry);dial_line(fb,cx-rx,cy,cx+rx,cy);
    const brace = idiv(value * 4 + 63, 127);
    if (brace) {
      dial_line(fb,cx-rx,cy,cx+brace,cy-ry); dial_line(fb,cx+brace,cy-ry,cx+rx,cy);
      dial_line(fb,cx+rx,cy,cx-brace,cy+ry); dial_line(fb,cx-brace,cy+ry,cx-rx,cy);
    }
  } else if (kind === K.POSITION) {
    const wave = [0,-1,-2,-3,-2,-1,0,1,2,3,2,1,0,-1,-2,-3,-2,-1,0];
    for (let i = 0; i < 18; i++) dial_line(fb, x + 3 + i, y + 11 + wave[i], x + 4 + i, y + 11 + wave[i + 1]);
    rect(fb,x+2,y+7,1,9,1);rect(fb,x+22,y+7,1,9,1);
    const pickup = 4 + idiv(value * 16 + 63, 127);
    rect(fb, x + pickup - 1, y + 1, 3, 3, 1); pixel(fb, x + pickup, y + 2, 0);
    for (let j = 5; j < 17; j += 2) pixel(fb, x + pickup, y + j, 1);
  } else if (kind === K.REGULAR || kind === K.BIPOLAR) {
    for (let j = 0; j < 17; j++) for (let i = 0; i < 17; i++) if (circle[j] & (1 << i)) pixel(fb, x + 4 + i, y + 1 + j, 1);
    const n = kind === K.BIPOLAR ? (value <= 64 ? idiv(value * 8, 64) : 8 + idiv((value - 64) * 8, 63)) : idiv(value * 16, 127);
    dial_line(fb, x + 12, y + 9, x + 12 + needle[n][0], y + 9 + needle[n][1]);
    if (kind === K.BIPOLAR) { rect(fb,x+1,y+15,3,1,1); rect(fb,x+21,y+15,3,1,1); rect(fb,x+22,y+14,1,3,1); }
  } else if (kind === K.ATTACK || kind === K.DECAY) {
    for (let j = 1; j < 18; j += 2) pixel(fb, x + 5, y + j, 1);
    const marker = kind === K.ATTACK ? 15 : 1;
    rect(fb, x + 4, y + marker, 3, 3, 1); pixel(fb, x + 5, y + marker + 1, 0);
    if (kind === K.ATTACK) {
      const end = 5 + idiv(value * 15 + 63, 127);
      if (value) dial_line(fb, x + 5, y + 17, x + end, y + 1);
      dial_line(fb, x + end, y + 1, x + 20, y + 1);
    } else {
      const end = 6 + idiv(value * 14 + 63, 127);
      dial_line(fb, x + 6, y + 4, x + end, y + 17);
      dial_line(fb, x + end, y + 17, x + 20, y + 17);
    }
    pixel(fb, x + 5, y + marker + 1, 0);
  } else {
    box(fb, x, y, 21);
    let peak = 9 - idiv(value * (kind === K.LOWPASS ? 10 : 8) + 63, 127); if (peak < 2) peak = 2;
    if (kind === K.LOWPASS) {
      dial_line(fb, x + 2, y + 9, x + 6, y + 9);
      const shoulder = 9 - idiv(value * 4 + 63, 127);
      dial_line(fb,x+6,y+9,x+11,y+shoulder); dial_line(fb,x+11,y+shoulder,x+14,y+peak); dial_line(fb,x+14,y+peak,x+20,y+16);
    } else {
      dial_line(fb,x+2,y+16,x+8,y+peak); dial_line(fb,x+8,y+peak,x+13,y+9); dial_line(fb,x+13,y+9,x+20,y+9);
    }
  }
}

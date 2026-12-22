// Firmware UI reference: the designs locked in the lab (halo windows, BURST boot, machine picker, SETTINGS) drawn from the
// display state bytes only (simulator/display/source.h). simulator/display/ui.h ports this call for call, and
// tools/parity.mjs and tests/display_pages.mjs check C == JS byte for byte. Integer maths only.
import {rect, pixel, frame, text, textP, textPWidth, rrect, rframe, hdots, idiv, scrollbar, ring, disc, createFb, invert, bigText} from './fb.js';
import {machines} from './metadata.js';
import {drawTrackHeader} from './sidebar.js';
import {drawToast, TOAST_MS} from './seqpage.js';
import {SIN} from './anim.js';

const clamp = (v, a, b) => Math.max(a, Math.min(b, v));
const centerP = (fb, cx, y, s, on = 1) => textP(fb, cx - idiv(textPWidth(s), 2), y, s, on);
const rightP = (fb, rx, y, s, on = 1) => textP(fb, rx - textPWidth(s) + 1, y, s, on);

// ---------------------------------------------------------------- windows
/** Halo (locked 17 Dec 2026): a 2px black margin that follows the outline of the window and its hard shadow, including the
 *  rounded corners and the stepped corners where the shadow sticks out. = clear every pixel within a rounded 5x5
 *  neighbourhood (corners of the 5x5 left out) of the window/shadow shape. */
export function halo(fb, x, y, w, h) {
  const inR = (px, py, rx, ry) => px >= rx && px < rx + w && py >= ry && py < ry + h &&
    !((px === rx || px === rx + w - 1) && (py === ry || py === ry + h - 1));
  const inShape = (px, py) => inR(px, py, x, y) || inR(px, py, x + 2, y + 2);
  for (let py = y - 2; py < y + h + 4; py++) for (let px = x - 2; px < x + w + 4; px++) {
    if (px > x + 2 && px < x + w - 1 && py > y + 2 && py < y + h - 1) continue;   // deep inside: never near the edge
    if (inShape(px, py)) continue;
    let near = false;
    for (let dy = -2; dy <= 2 && !near; dy++) for (let dx = -2; dx <= 2; dx++) {
      if ((dx === 2 || dx === -2) && (dy === 2 || dy === -2)) continue;
      if (inShape(px + dx, py + dy)) { near = true; break; }
    }
    if (near) pixel(fb, px, py, 0);
  }
}
/** Window chrome: halo, hard shadow, 1px frame, inverted title bar. Returns the inner rect. */
export function windowChrome(fb, x, y, w, h, title) {
  halo(fb, x, y, w, h);
  rrect(fb, x + 2, y + 2, w, h, 1);
  rrect(fb, x, y, w, h, 0); rframe(fb, x, y, w, h, 1);
  if (title) { rect(fb, x, y, w, 8, 1); pixel(fb, x, y, 0); pixel(fb, x + w - 1, y, 0); textP(fb, x + 3, y + 2, title, 0); }
  return {x: x + 2, y: y + (title ? 10 : 2), w: w - 4, h: h - (title ? 12 : 4)};
}
function plus(fb, x, y) { rect(fb, x, y + 2, 5, 1, 1); rect(fb, x + 2, y, 1, 5, 1); }
function cross(fb, x, y) { for (let k = 0; k < 5; k++) { pixel(fb, x + k, y + k, 1); pixel(fb, x + 4 - k, y + k, 1); } }
function number(fb, centre, y, v, on) { const s = String(Math.min(999, v)); text(fb, centre - idiv(s.length * 4 - 1, 2) - 1, y, s, on, 4); }
/** MUTE (window 1): one row of 16 tracks, mode 0 GLOBAL / 1 PATTERN. Audible = ring (with a bar when the other mode mutes it), muted = "-", pending "+" (will unmute) / "X" (will mute). */
export function drawMute(fb, muted, pending, mode = 0, other = 0) {
  windowChrome(fb, 10, 14, 107, 35, mode ? 'PATTERN MUTE' : 'GLOBAL MUTE');
  for (let i = 0; i < 16; i++) {
    const x = 16 + i * 6, y = 28, m = (muted >> i) & 1, p = (pending >> i) & 1;
    if (p) { if (m) plus(fb, x, y); else cross(fb, x, y); } else if (m) rect(fb, x, y + 2, 5, 1, 1); else { frame(fb, x, y, 5, 5, 1); if ((other >> i) & 1) rect(fb, x + 1, y + 2, 3, 1, 1); }
    if (i % 4 === 0) number(fb, x + 2, y + 9, i + 1, 1);
  }
}

// ---------------------------------------------------------------- toasts
export const TOASTS = ['', 'SEQ WRITTEN', 'LIVE ON', 'LIVE OFF', 'UNDONE', 'CLEARED', 'SAVED', 'RELOADED', 'NO SAVED PATTERN', 'STORAGE ERROR',
  '', 'SORT BY SOUND', 'SORT BY ENGINE', 'RENAMED', 'NAME IS EMPTY', 'SETTING SAVED', 'COPIED', 'PASTED', 'NOTHING COPIED',
  'LOADED', 'WRITE PROTECTED', 'EMPTY SLOT', 'SLOT IN USE', 'DELETED', 'PROTECTED', 'UNPROTECTED', 'PROJECT IN USE', 'PRESET LOCKED', 'LOCK REMOVED', 'NO ROOM'];
const two = n => String(Math.min(99, n)).padStart(2, '0');
/** Toast id 10 = ASSIGNED: "TRACK nn  FAM ROLE" of the track's machine. */
export function toastText(s) {
  if (s[99] !== 10) return TOASTS[s[99]] ?? '';
  const m = machines.find(q => q.id === s[3]); return m ? 'TRACK ' + two(s[2]) + '  ' + m.family + ' ' + m.role : '';
}
export function toastOverlay(fb, s) {
  const id = s[99], age = s[100] | (s[101] << 8), str = id >= 1 && id < TOASTS.length ? toastText(s) : '';
  if (str && age < TOAST_MS) drawToast(fb, str, age);
}

/** PATTERN (window 6): one bank. Box = has steps, dot = empty, filled = playing, X = queued; choose = waiting for a bank on steps 9-16. */
export function drawPatternWindow(fb, choose, queued, current, bank, used) {
  windowChrome(fb, 10, 14, 107, 35, choose ? 'BANK' : 'PATTERN ' + String.fromCharCode(65 + bank));
  for (let i = 0; i < 16; i++) {
    const x = 16 + i * 6, y = 28, n = bank * 16 + i;
    if (choose) { if (i >= 8) { text(fb, x, y, String.fromCharCode(57 + i), 1, 5); if (i - 8 === bank) rect(fb, x, y + 7, 4, 1, 1); } continue; }
    if (n === current) rect(fb, x, y, 5, 5, 1); else if (n === queued) cross(fb, x, y);
    else if ((used >> i) & 1) frame(fb, x, y, 5, 5, 1); else pixel(fb, x + 2, y + 2, 1);
    if (i % 4 === 0) number(fb, x + 2, y + 9, i + 1, 1);
  }
}

// ---------------------------------------------------------------- easing tables (Q8)
// OUT[i] = 256 * (1 - exp(-5i/55)), i = ms/5 (0..80); EXPO[i] = 256 * expo ease-in-out(i/64).
export const OUT = [0,22,43,61,78,94,108,121,132,143,153,162,170,177,184,191,196,201,206,210,214,218,221,224,227,230,232,234,236,238,239,241,242,243,244,245,246,247,248,249,249,250,250,251,251,252,252,252,253,253,253,254,254,254,254,254,254,255,255,255,255,255,255,255,255,255,255,255,255,256,256,256,256,256,256,256,256,256,256,256,256];
export const EXPO = [0,0,0,0,0,0,0,1,1,1,1,1,2,2,3,3,4,5,6,8,10,12,15,18,23,28,35,43,54,67,83,103,128,153,173,189,202,213,221,228,233,238,241,244,246,248,250,251,252,253,253,254,254,255,255,255,255,255,256,256,256,256,256,256,256];
/** 1 - exp(-ms/55) in Q8. */
export const outQ8 = ms => OUT[clamp(idiv(ms, 5), 0, 80)];
/** sin/cos for a 256-step angle, Q8, linear between the 64-step LUT entries. */
const sin256 = a => { a &= 255; const i = a >> 2, f = a & 3, s0 = SIN[i], s1 = SIN[(i + 1) & 63]; return s0 + idiv((s1 - s0) * f, 4); };
const cos256 = a => sin256(a + 64);

// ---------------------------------------------------------------- BURST boot (view 16)
const LOGO_GLYPHS = {E: [15, 8, 14, 8, 15], L: [8, 8, 8, 8, 15], C: [7, 8, 8, 8, 7], T: [7, 2, 2, 2, 2], R: [14, 9, 14, 10, 9], U: [9, 9, 9, 9, 6], M: [17, 27, 21, 17, 17]};
const LOGO_W = {E: 4, L: 4, C: 4, T: 3, R: 4, U: 4, M: 5};
/** "ELECTRUM" at 3x from x=5, y=14, own 5-row glyphs with a 1-column gap. */
export function drawLogo(fb) {
  let x = 5;
  for (const c of 'ELECTRUM') { const g = LOGO_GLYPHS[c], w = LOGO_W[c];
    for (let r = 0; r < 5; r++) for (let k = 0; k < w; k++) if (g[r] & (1 << (w - 1 - k))) rect(fb, x + k * 3, 14 + r * 3, 3, 3, 1);
    x += (w + 1) * 3; }
}
export const BURST = {flash: 110, ring0: 50, ringEnd: 360, gather: 420, spread: 300, dur: 560, hold: 450};
export const BOOT_MS = BURST.gather + BURST.spread + BURST.dur + BURST.hold;   // 1730
/** BURST (locked 17 Dec 2026): a hit in the middle flashes and rings, one particle per logo pixel explodes outward with a hard
 *  ease-out, hangs, then snaps into the word with an exponential ease-in-out, staggered per particle. Returns true when done. */
export function drawBoot(fb, ms) {
  const B = BURST;
  if (ms < B.flash) disc(fb, 64, 32, idiv(ms * 10, B.flash), 1);
  if (ms >= B.ring0 && ms < B.ringEnd) { const p = idiv((ms - B.ring0) * 256, B.ringEnd - B.ring0), q = 256 - p; ring(fb, 64, 32, 6 + ((256 - idiv(q * q * q, 65536)) * 64 + 128 >> 8), 1); }
  const logo = createFb(); drawLogo(logo);
  const out = outQ8(ms); let seed = 12345;
  const rnd = () => (seed = (Math.imul(seed, 1664525) + 1013904223) >>> 0) >>> 24;
  for (let y = 0; y < 64; y++) for (let x = 0; x < 128; x++) {
    if (!((logo[(y >> 3) * 128 + x] >> (y & 7)) & 1)) continue;
    const a = rnd(), sp = 26 + idiv(rnd() * 74, 256), delay = idiv(rnd() * B.spread, 256);
    const dist = sp * out;                                                       // Q8
    const ex = (64 << 8) + (cos256(a) * dist >> 8), ey = (32 << 8) + ((sin256(a) * dist >> 8) * 154 >> 8);
    const p = clamp(idiv((ms - B.gather - delay) * 256, B.dur), 0, 256), i = p >> 2, k = i >= 64 ? 256 : EXPO[i] + ((EXPO[i + 1] - EXPO[i]) * (p & 3) >> 2);
    const px = ex + (((x << 8) - ex) * k >> 8), py = ey + (((y << 8) - ey) * k >> 8);
    pixel(fb, (px + 128) >> 8, (py + 128) >> 8, 1);
  }
  return ms > BOOT_MS;
}

// ---------------------------------------------------------------- machine picker (view 2)
const SHORT = {BD: 'KICK', B2: 'KICK 2', SD: 'SNARE', XT: 'TOM', MT: 'TOM', CP: 'CLAP', RS: 'RIM', CB: 'COWBELL', CH: 'CL HAT', OH: 'OP HAT', HH: 'HIHAT',
  CY: 'CYMBAL', RC: 'RIDE', CC: 'CRASH', MA: 'MARACAS', CL: 'CLAVES', XC: 'CONGA', ML: 'METAL',
  STAT: 'STATIC', PAR: 'PARALLEL', DYN: 'DYNAMIC', SIN: 'SINE', NOIS: 'NOISE', PERC: 'PERC', 6581: '6581', SAW: 'SAW', PUL: 'PULSE', ENS: 'ENSEMBLE', WAV: 'WAVE', LT: 'LO TOM', HT: 'HI TOM', LC: 'LO CONGA', MC: 'MD CONGA', HC: 'HI CONGA', 6: 'VOX 6', KICK: 'KICK'};
export const PICK_TABS = [['KICK', 'SNARE', 'TOM', 'HAT', 'CYMBAL', 'PERC', 'SYNTH'], ['TRX', 'EFM', 'PI', '808', 'M2K']];
const FAM_ORDER = ['TRX', 'EFM', 'PI', '808', 'BOHM', 'FM+', 'GND', 'SID', 'SWAV', 'DIGI', 'VOX'];
const isMD = f => f === 'TRX' || f === 'EFM' || f === 'PI' || f === '808';
export function soundOf(family, role) {
  if (family === 'BOHM') return 0; if (!isMD(family)) return 6;
  return ['BD', 'B2', 'KICK'].includes(role) ? 0 : role === 'SD' ? 1 : ['XT', 'MT', 'XC', 'LT', 'HT'].includes(role) ? 2 : ['CH', 'OH', 'HH'].includes(role) ? 3
    : ['CY', 'RC', 'CC'].includes(role) ? 4 : ['CP', 'RS', 'CB', 'MA', 'CL', 'ML', 'LC', 'MC', 'HC'].includes(role) ? 5 : 6;
}
export const engineOf = family => family === 'TRX' ? 0 : family === 'EFM' ? 1 : family === 'PI' ? 2 : family === '808' ? 3 : 4;
export const tabOf = (m, sort) => sort ? engineOf(m.family) : soundOf(m.family, m.role);
/** One continuous strip of machines[] indices, tab by tab; inside a tab by family (FAM_ORDER) then id. */
export function pickerStrip(sort) {
  const order = machines.map((m, i) => i).sort((a, b) => FAM_ORDER.indexOf(machines[a].family) - FAM_ORDER.indexOf(machines[b].family) || machines[a].id - machines[b].id);
  const out = []; for (let t = 0; t < PICK_TABS[sort].length; t++) for (const i of order) if (tabOf(machines[i], sort) === t) out.push(i);
  return out;
}
// 7x7 sound icons, bit 6 = left column (KICK, SNARE, TOM, HAT, CYMBAL, PERC, SYNTH)
export const ICONS = [
  [0x3e, 0x41, 0x49, 0x5d, 0x49, 0x41, 0x3e], [0x41, 0x22, 0x14, 0x7f, 0x55, 0x55, 0x7f], [0x3e, 0x7f, 0x41, 0x41, 0x3e, 0x14, 0x22],
  [0x3e, 0x08, 0x3e, 0x08, 0x08, 0x08, 0x2a], [0x08, 0x3e, 0x7f, 0x08, 0x08, 0x08, 0x1c], [0x0e, 0x1f, 0x1f, 0x0e, 0x10, 0x20, 0x40],
  [0x00, 0x30, 0x48, 0x49, 0x05, 0x02, 0x00]];
export function icon(fb, x, y, cat, on = 1, s = 1) {
  for (let r = 0; r < 7; r++) for (let k = 0; k < 7; k++) if (ICONS[cat][r] & (0x40 >> k)) rect(fb, x + k * s, y + r * s, s, s, on);
}
const X0 = 20;
/** Tab row: lit bar, the active tab is a black tab growing out of the page; the strip scrolls to keep it in view.
 *  The mode chip on the left says how the tabs are sorted (two notes = SOUND, chip = ENGINE). */
function tabRow(fb, sort, active, previous, decay) {
  const tabs = PICK_TABS[sort];
  rect(fb, X0, 0, 108, 8, 1);
  const xs = []; let x = 0; for (const c of tabs) { xs.push(x); x += textPWidth(c) + 7; }
  const want = t => clamp(xs[t] + idiv(textPWidth(tabs[t]) + 6, 2) - 48, 0, Math.max(0, x - 96));
  const tabX = want(active) + idiv((want(previous) - want(active)) * decay, 256), left = X0 + 12;
  for (let i = 0; i < tabs.length; i++) { const c = tabs[i], tx = left + xs[i] - tabX + 3; if (tx - 3 < left || tx > 130) continue;
    if (i === active) { rect(fb, tx - 3, 1, textPWidth(c) + 6, 7, 0); pixel(fb, tx - 3, 1, 1); pixel(fb, tx + textPWidth(c) + 2, 1, 1); }
    textP(fb, tx, 2, c, i === active ? 1 : 0); }
  rect(fb, X0, 0, 12, 8, 1); rect(fb, X0 + 11, 1, 1, 6, 0);
  if (!sort) { rect(fb, X0 + 3, 2, 1, 4, 0); rect(fb, X0 + 1, 5, 2, 2, 0); rect(fb, X0 + 4, 2, 2, 1, 0); rect(fb, X0 + 6, 2, 1, 4, 0); rect(fb, X0 + 4, 5, 2, 2, 0); }
  else { rect(fb, X0 + 2, 2, 7, 4, 0); rect(fb, X0 + 3, 3, 5, 2, 1); pixel(fb, X0 + 3, 1, 0); pixel(fb, X0 + 7, 1, 0); pixel(fb, X0 + 3, 6, 0); pixel(fb, X0 + 7, 6, 0); }
}
const indexOfId = id => machines.findIndex(m => m.id === id);
const shortOf = m => SHORT[m.role] || m.role;
/** Picker state: 3 machine on the track, 41 bit0 style (0 TABS, 1 CAROUSEL) / bit1 sort (0 SOUND, 1 ENGINE), 42 machine ID under the
 *  cursor, 43 machine ID under the cursor before the last move, 44 time since that move in 10 ms (255 settled), 91 time since YES in
 *  10 ms (255 none). Toast 99..101. Returns 0, or -2 for an unknown machine. */
export function drawPicker(fb, s) {
  const assigned = indexOfId(s[3]); if (assigned < 0) { textP(fb, 4, 25, 'UNKNOWN MACHINE', 1); return -2; }
  const am = machines[assigned];
  drawTrackHeader(fb, {track: s[2], family: am.family, role: am.role, vol: s[36] > 127 ? 0 : s[36], delay: s[37] > 127 ? 0 : s[37], reverb: s[38] > 127 ? 0 : s[38]});
  const style = s[41] & 1, sort = (s[41] >> 1) & 1, L = pickerStrip(sort), n = L.length;
  let cur = L.indexOf(indexOfId(s[42])); if (cur < 0) cur = L.indexOf(assigned);
  let prev = L.indexOf(indexOfId(s[43])); if (prev < 0 || s[44] === 255) prev = cur;
  const decay = s[44] === 255 ? 0 : 256 - outQ8(s[44] * 10);
  const cm = machines[L[cur]], tab = tabOf(cm, sort), ptab = tabOf(machines[L[prev]], sort);
  tabRow(fb, sort, tab, ptab, decay);
  const flashMs = s[91] * 10, flashing = s[91] !== 255 && flashMs < 240 && (idiv(flashMs, 60) & 1) === 0;
  if (!style) {
    const inTab = L.filter(i => tabOf(machines[i], sort) === tab), k = inTab.indexOf(L[cur]), first = clamp(k - 2, 0, Math.max(0, inTab.length - 5));
    for (let r = 0; r < 5 && first + r < inTab.length; r++) {
      const i = first + r, m = machines[inTab[i]], y = 10 + r * 11, on = i === k, ink = on ? 0 : 1;
      if (on) rrect(fb, X0, y, 101, 9, 1);
      icon(fb, X0 + 2, y + 1, soundOf(m.family, m.role), ink);
      const a = sort ? shortOf(m) : m.family, b = sort ? '' : shortOf(m);
      textP(fb, X0 + 12, y + 2, a, ink); if (b) textP(fb, X0 + 12 + Math.max(19, textPWidth(a) + 5), y + 2, b, ink);
      if (sort && engineOf(m.family) === 4) textP(fb, X0 + 90 - textPWidth(m.family), y + 2, m.family, ink);
      if (inTab[i] === assigned) rect(fb, X0 + 95, y + 3, 3, 3, ink);
    }
    if (inTab.length > 5) scrollbar(fb, 123, 10, 53, inTab.length, k, 5);
    if (flashing && L[cur] === assigned) invert(fb, X0, 10 + (k - first) * 11, 101, 9);
  } else {
    const P = 44, cx = 74, pos = cur * P + idiv((prev - cur) * P * decay, 256), mid = idiv(pos, P);
    for (let i = Math.max(0, mid - 3); i <= Math.min(n - 1, mid + 3); i++) {
      const x = cx + i * P - pos, d = Math.abs(x - cx), m = machines[L[i]]; if (x < X0 - 12 || x > 140) continue;
      const cat = soundOf(m.family, m.role);
      if (d < 14) {
        icon(fb, x - 7, 11, cat, 1, 2);
        const r = m.role.slice(0, 4), sc = r.length > 2 ? 2 : 3, w = r.length * 5 * sc - sc;
        bigText(fb, x - idiv(w, 2), sc === 3 ? 28 : 30, r, sc, 1);
        if (L[i] === assigned) rframe(fb, x - 23, 9, 46, 36, 1);
      } else {
        icon(fb, x - 3, 22, cat, 1); centerP(fb, x, 32, m.role, 1);
        if (L[i] === assigned) rframe(fb, x - 9, 19, 18, 21, 1);
      }
      if (i + 1 < n && tabOf(machines[L[i + 1]], sort) !== tabOf(m, sort)) { const bx = x + idiv(P, 2); if (bx > X0 && bx < 128) for (let yy = 12; yy < 44; yy += 2) pixel(fb, bx, yy, 1); }
    }
    rect(fb, 18, 9, 2, 40, 0);
    centerP(fb, cx, 48, cm.family + ' ' + shortOf(cm), 1);
    const inTab = L.filter(i => tabOf(machines[i], sort) === tab), k = inTab.indexOf(L[cur]), cnt = inTab.length, dx = Math.min(6, idiv(96, Math.max(1, cnt))), x0 = cx - idiv((cnt - 1) * dx, 2);
    for (let i = 0; i < cnt; i++) { if (i === k) rect(fb, x0 + i * dx - 1, 56, 3, 3, 1); else pixel(fb, x0 + i * dx, 57, 1);
      if (inTab[i] === assigned && i !== k) { pixel(fb, x0 + i * dx, 55, 1); pixel(fb, x0 + i * dx, 59, 1); } }
    if (flashing) invert(fb, cx - 23, 9, 46, 36);
  }
  toastOverlay(fb, s);
  return 0;
}

// ---------------------------------------------------------------- SETTINGS (view 17)
function chevR(fb, x, y, on) { for (let i = 0; i < 3; i++) { pixel(fb, x + i, y + i, on); pixel(fb, x + i, y + 4 - i, on); } }
function chevL(fb, x, y, on) { for (let i = 0; i < 3; i++) { pixel(fb, x + 2 - i, y + i, on); pixel(fb, x + 2 - i, y + 4 - i, on); } }
function triR(fb, x, y, on) { rect(fb, x, y, 1, 5, on); rect(fb, x + 1, y + 1, 1, 3, on); pixel(fb, x + 2, y + 2, on); }
function triL(fb, x, y, on) { rect(fb, x + 2, y, 1, 5, on); rect(fb, x + 1, y + 1, 1, 3, on); pixel(fb, x, y + 2, on); }
function titleBar(fb, title, right, back) {
  rect(fb, 0, 0, 128, 8, 1); let x = 3;
  if (back) { chevL(fb, 2, 1, 0); x = 8; }
  textP(fb, x, 2, title, 0); if (right) rightP(fb, 125, 2, right, 0);
}
const ROW0 = 10, PITCH = 11, ROWS = 5, ROWW = 121;
export const SET_SCREENS = ['SETTINGS', 'PATTERN', 'SYSTEM', 'RENAME', 'PROJECT', 'PROJECT SLOTS'];
export const ROOT_ITEMS = ['PROJECT', 'PATTERN', 'RENAME', 'SYSTEM'];   // PROJECT only when byte 132 bit 0 says there are projects
const PROJECT_ITEMS = ['SAVE', 'SAVE AS', 'LOAD', 'NEW', 'RENAME', 'PROTECT', 'DELETE'];
const BROWSE_TITLES = ['SAVE AS', 'LOAD PROJECT', 'NEW PROJECT', 'DELETE PROJECT'], BROWSE_OK = ['SAVE', 'LOAD', 'NEW', 'DELETE'];
const NAME_TITLES = ['RENAME', 'SAVE AS', 'NEW PROJECT', 'RENAME PROJECT', 'SAVE PRESET', 'SAVE KIT'];
export const SYSTEM_ITEMS = ['DISPLAY', 'SCREEN SAVER', 'LEDS', 'COLOURS', 'PICKER', 'BOOT ANIM', 'VERSION'];
export const SAVER_NAMES = ['OFF', '1 MIN', '5 MIN', '15 MIN'];
export const COLOUR_NAMES = ['CITRUS', 'EMBER', 'AMBER', 'LAGOON', 'ICE', 'DUSK', 'MINT', 'RAINBOW'];
export const PICKER_STYLES = ['TABS', 'CAROUSEL'], BOOT_STYLES = ['OFF', 'BURST'];
export const VERSION = '0.1.0';
export const NAME_CHARS = ' ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789-./:', NAMELEN = 12;
const PROWS = ['ALL', 'KIT', 'SEQ'], PCOLS = ['SAVE', 'RELOAD'], PWHAT = ['WHOLE PATTERN', 'KIT DATA', 'SEQUENCE DATA'];
function list(fb, title, items, sel, first, back, row) {
  titleBar(fb, title, (sel + 1) + '/' + items.length, back);
  for (let r = 0; r < ROWS; r++) { const i = first + r; if (i >= items.length) break; const y = ROW0 + r * PITCH, on = i === sel;
    if (on) rrect(fb, 0, y, ROWW, 9, 1); textP(fb, 4, y + 2, items[i], on ? 0 : 1); row(i, y, on); }
  if (items.length > ROWS) scrollbar(fb, 123, ROW0, 53, items.length, sel, ROWS);
}
function confirmBox(fb, title, line, chip, ok, sel) {
  const y0 = 4; windowChrome(fb, 12, y0, 100, 52, title);
  centerP(fb, 62, y0 + 14, line, 1);
  const cy = y0 + 23, cw = textPWidth(chip) + 10; rrect(fb, 62 - idiv(cw, 2), cy, cw, 9, 1); centerP(fb, 62, cy + 2, chip, 0);
  for (let i = 0; i < 2; i++) { const x = 20 + i * 44, on = sel === i, y = y0 + 37;
    if (on) { rframe(fb, x - 2, y - 2, 48, 13, 1); rrect(fb, x, y, 44, 9, 1); } else rframe(fb, x, y, 44, 9, 1);
    centerP(fb, x + 22, y + 2, i ? ok : 'CANCEL', on ? 0 : 1); }
}
const trimmed = codes => codes.map(c => String.fromCharCode(c)).join('').replace(/ +$/, '');
const rowText = (s, r) => trimmed(Array.from({length: NAMELEN}, (_, k) => { const i = r * NAMELEN + k, c = s[i < 24 ? 12 + i : 26 + i]; return c >= 32 && c < 127 ? c : 32; }));
const nameText = s => trimmed(Array.from({length: NAMELEN}, (_, k) => { const c = s[107 + k]; return c > 32 && c < 127 ? c : 32; }));
function lockIcon(fb, x, y, on) { rect(fb, x + 1, y, 3, 1, on); pixel(fb, x + 1, y + 1, on); pixel(fb, x + 3, y + 1, on); rect(fb, x, y + 2, 5, 3, on); }
/** Long lists send only their five visible rows (display/source.h): text in 12..35 and 50..85, flags in 102..106. */
function longList(fb, s, title, count, sel, first) {
  titleBar(fb, title, (count ? sel + 1 : 0) + '/' + count, true);
  for (let r = 0; r < ROWS; r++) {
    const i = first + r, y = ROW0 + r * PITCH, on = i === sel, ink = on ? 0 : 1, flags = s[102 + r]; if (i >= count) break;
    if (on) rrect(fb, 0, y, ROWW, 9, 1);
    textP(fb, 4, y + 2, String(i + 1).padStart(3, '0'), ink);
    if (flags & 1) textP(fb, 24, y + 2, rowText(s, r), ink); else hdots(fb, 24, y + 4, 31, ink);
    if (flags & 2) lockIcon(fb, 104, y + 2, ink);
    if (flags & 4) rect(fb, 113, y + 3, 3, 3, ink);
  }
  if (count > ROWS) scrollbar(fb, 123, ROW0, 53, count, sel, ROWS);
}
/** PRESETS or KITS (view 18). */
export function drawPresets(fb, s) {
  if (s[95]) { titleBar(fb, s[98] ? 'KITS' : 'PRESETS', '', true); confirmBox(fb, s[98] ? 'DELETE KIT' : 'DELETE PRESET', 'CANNOT BE UNDONE', nameText(s), 'DELETE', s[96] & 1); }
  else {
    const count = Math.min(2048, s[108] | (s[109] << 8)), sel = Math.min(s[92] | (s[93] << 8), count ? count - 1 : 0), first = Math.min(s[94] | (s[97] << 8), 2047);
    longList(fb, s, s[98] ? 'KITS' : s[7] < 16 ? 'LOCK STEP ' + (s[7] + 1) : 'PRESETS', count, sel, first);
    if (!count) { centerP(fb, 64, 26, 'NO PRESETS YET', 1); centerP(fb, 64, 37, 'SHIFT+YES SAVES THIS SOUND', 1); }
  }
  toastOverlay(fb, s); return 0;
}
const nameOf = s => { let n = ''; for (let i = 54; i < 87 && s[i]; i++) n += String.fromCharCode(s[i]); return n; };
/** SETTINGS state (view 17): 92 screen (0 SETTINGS, 1 PATTERN, 2 SYSTEM, 3 RENAME), 93 cursor (list row, PATTERN cell row*2+column,
 *  RENAME character), 94 first visible row, 95 confirm open, 96 confirm on OK, 97 picker style, 98 boot animation,
 *  107..118 RENAME characters, 119 wheel direction (1 up, 2 down), 120 time since the wheel turned and 121 time since SHIFT+YES
 *  (10 ms, 255 none), panel look 122 display (0..9) 123 screen saver 124 LEDs (0..9) 125 LED colours, slide 126 direction
 *  (1 deeper, 2 back) 127 age (10 ms, done at 14) 128..130 screen, cursor, first row it left.
 *  Pattern name 54..86, frame time 87..89, toast 99..101. */
function systemValue(fb, s, i, y, ink) {
  if (i === 0 || i === 2) { const v = Math.min(9, s[i ? 124 : 122]), x = 113 - 39 + 1;
    for (let k = 0; k < 10; k++) { if (k <= v) rect(fb, x + k * 4, y + 2, 3, 5, ink); else rect(fb, x + k * 4, y + 6, 3, 1, ink); }
    return x; }
  const v = i === 1 ? SAVER_NAMES[s[123] & 3] : i === 3 ? COLOUR_NAMES[s[125] & 7] : i === 4 ? PICKER_STYLES[s[97] & 1] : BOOT_STYLES[s[98] & 1];
  const x = 113 - textPWidth(v) + 1; textP(fb, x, y + 2, v, ink); return x;
}
export function drawSettings(fb, s) {
  const result = drawSettingsScreen(fb, s, s[92], s[93], s[94]);
  if (!result && (s[126] === 1 || s[126] === 2) && s[127] < 14 && s[128] <= 5) {
    const now = fb.slice(), left = createFb(); drawSettingsScreen(left, s, s[128], s[129], s[130]);
    const d = s[126] === 1 ? 1 : -1, off = d * (128 - idiv(128 * s[127] * 10, 140));
    for (let p = 0; p < 8; p++) for (let x = 0; x < 128; x++) { const nx = x - off, ox = nx + d * 128;
      fb[p * 128 + x] = nx >= 0 && nx < 128 ? now[p * 128 + nx] : ox >= 0 && ox < 128 ? left[p * 128 + ox] : 0; }
  }
  toastOverlay(fb, s);
  return result;
}
function drawSettingsScreen(fb, s, screen, sel, first) {
  const rootItems = ROOT_ITEMS.slice(s[132] & 1 ? 0 : 1), last = rootItems.length - 1;
  if (screen === 0) list(fb, 'SETTINGS', rootItems, Math.min(sel, last), Math.min(first, last), false, (i, y, on) => chevR(fb, 114, y + 2, on ? 0 : 1));
  else if (screen === 2) list(fb, 'SYSTEM', SYSTEM_ITEMS, Math.min(sel, 6), Math.min(first, 2), true, (i, y, on) => {
    const ink = on ? 0 : 1;
    if (i === 6) { rightP(fb, 116, y + 2, VERSION, ink); return; }
    const x = systemValue(fb, s, i, y, ink); if (on) { triL(fb, x - 5, y + 2, 0); triR(fb, 116, y + 2, 0); }
  });
  else if (screen === 1) {
    const r0 = Math.min(2, sel >> 1), c0 = sel & 1;
    titleBar(fb, 'PATTERN', '', true);
    for (let c = 0; c < 2; c++) for (let r = 0; r < 3; r++) {
      const x = 26 + c * 50, y = 11 + r * 13, on = r === r0 && c === c0;
      if (on) rrect(fb, x, y, 48, 11, 1); else rframe(fb, x, y, 48, 11, 1);
      centerP(fb, x + 24, y + 3, PCOLS[c], on ? 0 : 1);
    }
    for (let r = 0; r < 3; r++) { const y = 11 + r * 13; textP(fb, 2, y + 3, PROWS[r], 1); if (r === r0) rect(fb, 2, y + 9, textPWidth(PROWS[r]), 1, 1); }
    rect(fb, 0, 52, 128, 1, 1);
    centerP(fb, 64, 56, PCOLS[c0] + ' ' + PWHAT[r0], 1);
    if (s[95]) confirmBox(fb, PCOLS[c0] + ' PATTERN', c0 ? 'REVERT TO SAVED COPY' : 'WRITE THE SAVED COPY', PWHAT[r0], PCOLS[c0], s[96] & 1);
  } else if (screen === 3) {
    const cur = Math.min(NAMELEN - 1, sel), t = s[87] | (s[88] << 8) | (s[89] << 16), scr = s[121] * 10;
    titleBar(fb, NAME_TITLES[Math.min(first, 5)], (cur + 1) + '/' + NAMELEN, true);
    const ch = i => { const c = s[107 + i]; return c >= 32 && c < 127 && NAME_CHARS.includes(String.fromCharCode(c)) ? String.fromCharCode(c) : ' '; };
    const shown = i => s[121] !== 255 && scr < 100 + i * 20 && ch(i) !== ' ' ? NAME_CHARS[1 + ((i * 7 + idiv(t, 40) * 13) % 36)] : ch(i);
    const X = i => 5 + i * 10, Y = 25;
    for (let i = 0; i < NAMELEN; i++) {
      const c = shown(i), on = i === cur;
      if (on) rrect(fb, X(i) - 1, Y - 2, 10, 14, 1);
      if (c !== ' ') bigText(fb, X(i), Y, c, 2, on ? 0 : 1);
      if (!on) hdots(fb, X(i), Y + 12, 8, 1);
    }
    const ci = NAME_CHARS.indexOf(ch(cur)), nx = NAME_CHARS[(ci + 1) % NAME_CHARS.length], pv = NAME_CHARS[(ci + NAME_CHARS.length - 1) % NAME_CHARS.length];
    const lift = s[120] !== 255 && s[120] < 9 ? (s[119] === 1 ? 1 : s[119] === 2 ? -1 : 0) : 0, cx = X(cur) + 2;
    const sym = (c, y) => c === ' ' ? hdots(fb, cx, y + 4, 4, 1) : text(fb, cx, y, c, 1, 5);
    sym(nx, 15 - lift); sym(pv, 42 - lift);
    rect(fb, 0, 52, 128, 1, 1);
    textP(fb, 3, 56, 'SHIFT+YES RANDOM', 1);
    rightP(fb, 124, 56, 'YES DONE', 1);
  } else if (screen === 4) list(fb, 'PROJECT', PROJECT_ITEMS, Math.min(sel, 6), Math.min(first, 2), true, (i, y, on) => {
    const ink = on ? 0 : 1;
    if (i === 0) rightP(fb, 116, y + 2, s[132] & 2 ? 'CHANGED' : 'SAVED', ink); else if (i === 5) rightP(fb, 116, y + 2, s[132] & 4 ? 'ON' : 'OFF', ink); else chevR(fb, 114, y + 2, ink);
  });
  else if (screen === 5) {
    const mode = s[131] & 3;
    longList(fb, s, BROWSE_TITLES[mode], 128, Math.min(sel, 127), Math.min(first, 123));
    if (s[95]) confirmBox(fb, BROWSE_TITLES[mode], mode === 0 ? 'REPLACE PROJECT' : mode === 3 ? 'CANNOT BE UNDONE' : 'DISCARD CHANGES TO', nameText(s), BROWSE_OK[mode], s[96] & 1);
  } else { textP(fb, 4, 25, 'UNKNOWN VIEW', 1); return -3; }
  return 0;
}
export {nameOf};

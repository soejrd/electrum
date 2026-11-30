// SEQ page logic without any drawing: generators, preset library, mode parameter specs and a dummy editing model for the emulator.
// Shared by the OLED playground (lib/seqpage.js draws it) and the emulator panel (simulator/app.js feeds the state bytes of the C renderer).
// Dependency free on purpose. Steps are velocities 0..127 (0 = no trig).
const idiv = (a, b) => (a / b) | 0;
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

export const folderStart = LIBRARY.map((f, fi) => PRESETS.findIndex(P => P.fi === fi));
export const rawOfPreset = idx => idiv(idx * 128 + PRESETS.length - 1, PRESETS.length);   // inverse of presetIndex

// ---------- dummy editing model (emulator) ----------
// Mirrors the playground bench (playground/seq-tab.js): moving a control changes nothing until YES writes it; a double YES switches LIVE on
// (every move writes, one undo point per gesture) and off again; NO undoes the last write; encoder push on PRST opens the pick mode
// (arrows move, YES confirms, NO leaves). It only holds 16 step velocities for the selected track; the firmware does not read them yet.
const START = Array.from({length: 16}, (_, j) => j % 4 === 0 ? 110 : 0);
const GESTURE_MS = 2000, SELECT_MS = 2000, LIST_MS = 1200, TOAST_MS = 1500, DOUBLE_MS = 450;
export const TOAST = {WRITTEN: 1, LIVE_ON: 2, LIVE_OFF: 3, UNDONE: 4, CLEARED: 5};
const firstRaw = (n, f, target) => { for (let v = 0; v < 128; v++) if (f(v) === target) return v; return target < 0 ? 0 : 127; };

export class SeqModel {
  constructor() {
    this.mode = 0; this.p = MODE_DEFAULTS.map(a => [...a]); this.cur = [...START]; this.anchor = [...START]; this.undo = null;
    this.divider = 1; this.acc = {};   // divider: detents per step of an enumeration (mode, boxes, presets), so a trackpad does not fly through them
    this.sel = 255; this.selAt = -1e9; this.lastEdit = -1e9; this.live = false; this.listAt = -1e9; this.lastYes = -1e9; this.pick = null; this.toast = 0; this.toastAt = -1e9;
  }
  say(id, now) { this.toast = id; this.toastAt = now; }
  write() { this.cur = generate(this.mode, this.p[this.mode], this.anchor); }
  gesture(keepIdx, now) {   // start of a new gesture: undo point + the steps XFRM transforms; the other XFRM controls restart from neutral
    if (now - this.lastEdit > GESTURE_MS) {
      this.anchor = [...this.cur]; this.undo = [...this.cur];
      if (this.mode === 2) MODE_DEFAULTS[2].forEach((d, i) => { if (i !== keepIdx) this.p[2][i] = d; });
    }
    this.lastEdit = now;
  }
  touch(slot, now) { this.sel = slot; this.selAt = now; }
  /** One encoder detent (delta -1 / +1) on slot 0..7 (A..H). */
  encoder(slot, delta, now) {
    const sp0 = slot === 0 ? null : MODE_PARAMS[this.mode].find(q => q.slot === slot), enumerated = slot === 0 || sp0?.k === 'box' || sp0?.k === 'preset';
    if (enumerated && this.divider > 1) { const a = (this.acc[slot] = (this.acc[slot] ?? 0) + delta); if (Math.abs(a) < this.divider) { this.touch(slot, now); return; } this.acc[slot] = 0; delta = a > 0 ? 1 : -1; }
    if (slot === 0) { const m = Math.max(0, Math.min(3, this.mode + delta)); if (m !== this.mode) { this.pick = null; this.mode = m; this.anchor = [...this.cur]; } this.touch(0, now); return; }
    const sp = MODE_PARAMS[this.mode].find(q => q.slot === slot); if (!sp) return;
    const v = this.p[this.mode][sp.i];
    let nv;
    switch (sp.k) {
      case 'hits': nv = firstRaw(0, hitsOf, Math.max(0, Math.min(16, hitsOf(v) + delta))); break;
      case 'bi': nv = Math.max(0, Math.min(127, (Math.max(-8, Math.min(7, rotOf(v) + delta)) + 8) * 8)); break;
      case 'box': { const n = sp.names.length, k = Math.max(0, Math.min(n - 1, sp.idx(v) + delta)); nv = firstRaw(0, sp.idx, k); break; }
      case 'preset': nv = rawOfPreset(Math.max(0, Math.min(PRESETS.length - 1, presetIndex(v) + delta))); break;
      default: nv = Math.max(0, Math.min(127, v + delta * 3));
    }
    this.p[this.mode][sp.i] = nv; this.touch(slot, now);
    if (sp.k === 'preset') this.listAt = now;
    if (this.live) { this.gesture(sp.i, now); this.write(); }
  }
  /** Encoder push: PRST opens the pick mode. */
  push(slot, now) {
    if (this.mode !== 3 || slot !== 3) return;
    const k = presetIndex(this.p[3][0]), fi = PRESETS[k].fi; this.pick = {fi, li: k - folderStart[fi], col: 1}; this.touch(3, now);
  }
  arrow(dir) {
    const k = this.pick; if (!k) return false;
    if (dir === 'left') k.col = 0; else if (dir === 'right') k.col = 1;
    else { const n = LIBRARY[k.fi].items.length, step = dir === 'up' ? -1 : 1;
      if (k.col === 0) { k.fi = Math.max(0, Math.min(LIBRARY.length - 1, k.fi + step)); k.li = 0; } else k.li = Math.max(0, Math.min(n - 1, k.li + step)); }
    return true;
  }
  yes(now) {
    if (this.pick) { const k = this.pick; this.pick = null; this.p[3][0] = rawOfPreset(folderStart[k.fi] + k.li); if (this.live) { this.gesture(0, now); this.write(); } return; }
    const dbl = now - this.lastYes < DOUBLE_MS; this.lastYes = dbl ? -1e9 : now;
    if (dbl) { this.live = !this.live; this.say(this.live ? TOAST.LIVE_ON : TOAST.LIVE_OFF, now); if (!this.live) return; }
    this.anchor = [...this.cur]; this.undo = [...this.cur]; this.lastEdit = now; this.write();
    if (!dbl) { if (this.mode === 2) MODE_DEFAULTS[2].forEach((d, i) => { this.p[2][i] = d; }); this.say(TOAST.WRITTEN, now); }
  }
  no(now) {
    if (this.pick) { this.pick = null; return; }
    if (this.undo) { this.cur = [...this.undo]; this.anchor = [...this.cur]; this.undo = null; this.say(TOAST.UNDONE, now); }
  }
  /** The SEQ fields of the display state (display/source.h bytes 92..105) at time `now` ms. */
  display(now) {
    const sel = this.sel !== 255 && now - this.selAt > SELECT_MS ? 255 : this.sel, age = Math.round(now - this.toastAt);
    const toast = this.toast && age < TOAST_MS ? this.toast : 0;
    const vals = [0, 1, 2, 3].map(i => this.p[this.mode][i] ?? 0);
    return {seqMode: this.mode, seqSel: sel, seqLive: +this.live, seqPick: this.pick ? 1 : (now - this.listAt < LIST_MS && this.mode === 3 ? 2 : 0),
      seqPickFolder: this.pick?.fi ?? 0, seqPickItem: this.pick?.li ?? 0, seqPickColumn: this.pick?.col ?? 0, seqValues: vals, toast, toastAge: toast ? Math.min(65535, age) : 0};
  }
}

// ---------- ACCENT / SLIDE windows (dummy, like the SEQ model) ----------
// Mirrors playground/lib/patterns.js: an ALL pattern plus an optional own pattern per track. Step buttons toggle steps, LEFT/RIGHT switch the ALL / TRACK tab,
// UP/DOWN pick the track, the DATA encoder sets the accent level or the slide value of the cursor step, NO makes a track follow ALL again (then closes).
const lcg = n => { let s = n * 2654435761 >>> 0; return () => (s = (s * 1664525 + 1013904223) >>> 0) / 4294967296; };
export class StepWindow {
  constructor(kind) {
    this.kind = kind;
    const all = kind === 'accent' ? [1,0,0,0,1,0,0,1,1,0,0,0,1,0,1,0] : [0,0,0,1,0,1,0,0,1,0,1,0,1,1,0,0];
    this.all = all; this.T = []; this.own = [];
    for (let t = 0; t < 16; t++) { const r = lcg(t + 7); this.own[t] = t === 4 || t === 5 || t === 9 ? 1 : 0; this.T[t] = this.own[t] ? all.map(v => (r() < 0.35 ? 1 - v : v)) : all.slice(); }
    this.cur = 2; this.scope = 0; this.trk = 4; this.amt = 9; this.flashAt = -1e9;
    this.val = [20,-1,90,40,-1,70,-1,10,64,-1,110,-1,30,80,-1,50];
  }
  steps() { return this.scope ? this.T[this.trk] : this.all; }
  toggle(i, now) { this.cur = i; if (this.scope && !this.own[this.trk]) { this.own[this.trk] = 1; this.T[this.trk] = this.all.slice(); } this.steps()[i] ^= 1; }
  arrow(dir) { if (dir === 'left') this.scope = 0; else if (dir === 'right') this.scope = 1; else if (this.scope) this.trk = (this.trk + (dir === 'up' ? 1 : 15)) % 16; }
  data(delta, now) {
    if (this.kind === 'accent') { this.amt = Math.max(0, Math.min(15, this.amt + delta)); this.flashAt = now; }
    else if (this.val[this.cur] >= 0) this.val[this.cur] = Math.max(0, Math.min(127, this.val[this.cur] + delta * 4));
  }
  /** NO: a track with its own pattern follows ALL again; otherwise returns true (close). */
  no() { if (this.scope && this.own[this.trk]) { this.own[this.trk] = 0; return false; } return true; }
  display(now) {
    const mask = a => a.reduce((m, v, i) => m | (v ? 1 << i : 0), 0), st = mask(this.steps()), own = mask(this.own), age = Math.min(65535, Math.round(now - this.flashAt));
    return {windowId: this.kind === 'accent' ? 4 : 5, winScope: this.scope, winTrack: this.trk, winCursor: this.cur, winLevel: this.amt, winSteps: st, winOwn: own, winAge: age, winValues: this.val.map(v => v < 0 ? 255 : v)};
  }
}

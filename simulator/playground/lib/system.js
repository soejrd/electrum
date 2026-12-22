// SETTINGS menu, project/pattern storage flows and boot animations (prototype, Menus & overlays tab).
// Behaviour follows firmware/requirements.md "Projects, presets and save/reload" (Digitone II model):
// SHIFT+SETTINGS saves the active project, SETTINGS opens this menu (load/save-as/rename/clear/protect, purge pool),
// pattern management clears/saves/reloads WHOLE / KIT / SEQUENCE with confirmation.
// Same {init, draw(fb, st, t, bg), input(st, ev, t)} contract as lib/patterns.js. Events: up/down/left/right,
// push|yes = YES, back = NO, enc+/enc- = data encoder.
import {rect, frame, pixel, text, textP, textPWidth, bigText, textWidth, rrect, rframe, hdots, idiv, scrollbar, line, ring, disc, createFb} from './fb.js';
import {window_} from './patterns.js';
import {prefs, setPicker, PICKER_STYLES} from './picker.js';
import {drawBoot as drawBurst} from './ui.js';

const clamp = (v, a, b) => Math.max(a, Math.min(b, v));
const YES = ev => ev === 'push' || ev === 'yes';
const centerP = (fb, cx, y, s, on = 1) => textP(fb, cx - idiv(textPWidth(s), 2), y, s, on);
const rightP = (fb, rx, y, s, on = 1) => textP(fb, rx - textPWidth(s) + 1, y, s, on);
const pad3 = n => String(n).padStart(3, '0');

// ---- tiny icons (all 1-bit, port as pixel/rect calls) ----
function chevR(fb, x, y, on) { for (let i = 0; i < 3; i++) { pixel(fb, x + i, y + i, on); pixel(fb, x + i, y + 4 - i, on); } }
function chevL(fb, x, y, on) { for (let i = 0; i < 3; i++) { pixel(fb, x + 2 - i, y + i, on); pixel(fb, x + 2 - i, y + 4 - i, on); } }
function triR(fb, x, y, on) { rect(fb, x, y, 1, 5, on); rect(fb, x + 1, y + 1, 1, 3, on); pixel(fb, x + 2, y + 2, on); }
function triL(fb, x, y, on) { rect(fb, x + 2, y, 1, 5, on); rect(fb, x + 1, y + 1, 1, 3, on); pixel(fb, x, y + 2, on); }
function lock(fb, x, y, on) { rect(fb, x + 1, y, 3, 1, on); pixel(fb, x, y + 1, on); pixel(fb, x + 4, y + 1, on); rect(fb, x, y + 2, 5, 3, on); pixel(fb, x + 2, y + 3, !on); }
/** Draw text then knock out every other pixel: a "dimmed" label for empty/disabled entries. */
function dimP(fb, x, y, s, on) { textP(fb, x, y, s, on); for (let j = 0; j < 5; j++) for (let i = 0; i < textPWidth(s); i++) if ((i + j) & 1) pixel(fb, x + i, y + j, !on); }

// ---- shared screen chrome ----
const ROW0 = 10, PITCH = 11, ROWS = 5, ROWW = 121;
function titleBar(fb, title, right, back) {
  rect(fb, 0, 0, 128, 8, 1); let x = 3;
  if (back) { chevL(fb, 2, 1, 0); x = 8; }
  textP(fb, x, 2, title, 0); if (right) rightP(fb, 125, 2, right, 0);
}
/** Generic list body: rows of 9px at an 11px pitch, inverted selection, scrollbar only when it scrolls. */
function listBody(fb, count, sel, first, drawRow) {
  for (let r = 0; r < ROWS; r++) { const i = first + r; if (i >= count) break; const y = ROW0 + r * PITCH, on = i === sel;
    if (on) rrect(fb, 0, y, ROWW, 9, 1); drawRow(i, y, on); }
  if (count > ROWS) scrollbar(fb, 123, ROW0, 53, count, sel, ROWS);
}
const follow = (s, count) => { s.first = clamp(s.first, s.sel - ROWS + 1, s.sel); s.first = clamp(s.first, 0, Math.max(0, count - ROWS)); };

// ---- value renderers for option rows ----
function drawValue(fb, it, v, y, on) {
  const rx = 113;
  if (it.kind === 'level') { const n = it.max; let x = rx - (n * 4 - 1) + 1; for (let k = 0; k < n; k++) { if (k < v) rect(fb, x + k * 4, y + 2, 3, 5, !on); else { rect(fb, x + k * 4, y + 6, 3, 1, !on); } } return x; }
  if (it.kind === 'toggle') { const x = rx - 6; frame(fb, x, y + 1, 7, 7, !on); if (v) rect(fb, x + 2, y + 3, 3, 3, !on); return x; }
  const s = it.kind === 'enum' ? it.opts[v] : it.fmt ? it.fmt(v) : String(v);
  const w = textPWidth(s); textP(fb, rx - w + 1, y + 2, s, !on); return rx - w + 1;
}

// ---- demo data ----
const NAMES = {0: 'DEMO', 1: 'TECHNO 01', 2: 'BROKEN BEAT', 4: 'LIVE SET DEC', 5: 'JAM 14', 9: 'KICK STUDY', 16: 'GIG BACKUP'};
const CHARS = ' ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789-./:';
const NAMELEN = 12;
// Random names (SHIFT+YES in a naming screen, like Elektron's random name): two words that fit 12 characters,
// or a made-up word from syllables, sometimes with a number.
const ADJ = ['DUSTY', 'NEON', 'WARM', 'COLD', 'HAZY', 'DEEP', 'ACID', 'IRON', 'VELVET', 'BROKEN', 'GHOST', 'RUSTY', 'SOLAR', 'LUNAR', 'STATIC', 'HOLLOW', 'GLASS', 'LOOSE', 'HEAVY', 'TINY', 'WILD', 'SLOW', 'NIGHT', 'CHROME'];
const NOUN = ['KICK', 'SNARE', 'TAPE', 'VOLT', 'PULSE', 'GROOVE', 'CIRCUIT', 'ENGINE', 'DRIFT', 'SIGNAL', 'MOTOR', 'TRAIN', 'ECHO', 'FIELD', 'METAL', 'RITUAL', 'ORBIT', 'WAVE', 'DRUMS', 'SPARK', 'FUNK', 'STEPS', 'DUST', 'BLOOM'];
const SYL = ['KA', 'LO', 'MI', 'ZU', 'TRA', 'VEX', 'BO', 'RIN', 'DA', 'FLO', 'GRU', 'NO', 'PEL', 'SKI', 'TOM', 'XA', 'WUB', 'ZEN', 'KRO', 'BLI'];
const pick = a => a[Math.floor(Math.random() * a.length)];
export function randomName() {
  for (;;) {
    if (Math.random() < 0.6) { const n = pick(ADJ) + ' ' + pick(NOUN); if (n.length <= NAMELEN) return n; continue; }
    let n = ''; const k = 2 + (Math.random() < 0.4); for (let i = 0; i < k; i++) n += pick(SYL);
    if (Math.random() < 0.35) n += ' ' + (1 + Math.floor(Math.random() * 99));
    if (n.length <= NAMELEN) return n;
  }
}

function makeSys() {
  const slots = Array.from({length: 128}, (_, i) => NAMES[i] ? {name: NAMES[i], prot: i === 16} : null);
  const s = {slots, active: 0, dirty: true, stack: [], modal: null, toast: null, slide: null, last: null,
    pattern: {name: 'A01', saved: true},
    opts: {midiCh: 9, clkIn: 1, clkOut: 0, trIn: 1, trOut: 1, pcIn: 0, pcOut: 0, encOut: 0,
      bright: 6, saver: 2, led: 4, encSpeed: 1, boot: 1, lefty: 0, picker: prefs.picker}};
  s.stack.push({screen: ROOT, sel: 0, first: 0});
  return s;
}

// ---- modal helpers: confirm, action popup, progress, toast ----
function toast(s, msg, t) { s.toast = {msg, t0: t}; }
function confirm(s, title, lines, chip, okLabel, onOk) { s.modal = {kind: 'confirm', title, lines, chip, ok: okLabel, sel: 0, open: 0, onOk}; }
function progress(s, title, t, then) { s.modal = {kind: 'progress', title, t0: t, then}; }
function popup(s, title, items) { s.modal = {kind: 'popup', title, items, sel: 0}; }
function push(s, screen, extra = {}, t) { s.slide = {dir: 1, t0: t, from: s.last}; s.stack.push({screen, sel: 0, first: 0, ...extra}); }
function pop(s, t) { if (s.stack.length > 1) { s.slide = {dir: -1, t0: t, from: s.last}; s.stack.pop(); } }

function saveProject(s, idx, t, name) {
  progress(s, 'SAVING', t, () => {
    const nm = name ?? (s.slots[s.active]?.name || 'UNTITLED');
    s.slots[idx] = {name: nm, prot: false}; s.active = idx; s.dirty = false; toast(s, 'PROJECT SAVED', t + 700);
  });
}
function loadProject(s, idx, t) {
  const go = t2 => progress(s, 'LOADING', t2, () => { s.active = idx; s.dirty = false; toast(s, 'LOADED ' + s.slots[idx].name, t2 + 700); });
  if (s.dirty) confirm(s, 'LOAD PROJECT', ['DISCARD CHANGES TO'], s.slots[s.active].name, 'LOAD', go);
  else go(t);
}

// ---- screens ----
const list = (title, items) => ({title, items, kind: 'list'});
const sub = (label, screen) => ({label, sub: screen});
const opt = (label, key, kind, extra) => ({label, key, kind, ...extra});
const act = (label, run, extra) => ({label, run, ...extra});

const MIDI = list('MIDI', [
  opt('CHANNEL', 'midiCh', 'num', {min: 0, max: 16, fmt: v => v ? String(v) : 'OFF'}),
  opt('CLOCK IN', 'clkIn', 'toggle'), opt('CLOCK OUT', 'clkOut', 'toggle'),
  opt('TRANSPORT IN', 'trIn', 'toggle'), opt('TRANSPORT OUT', 'trOut', 'toggle'),
  opt('PROG CH IN', 'pcIn', 'toggle'), opt('PROG CH OUT', 'pcOut', 'toggle'),
  opt('ENCODERS OUT', 'encOut', 'enum', {opts: ['OFF', 'CC', 'NRPN']}),
]);
const BOOTS = ['OFF', 'BURST'];
const SYSTEM = list('SYSTEM', [
  opt('DISPLAY', 'bright', 'level', {min: 1, max: 8}),
  opt('SCREEN SAVER', 'saver', 'enum', {opts: ['OFF', '1 MIN', '5 MIN', '15 MIN']}),
  opt('LEDS', 'led', 'level', {min: 1, max: 8}),
  opt('ENC SPEED', 'encSpeed', 'enum', {opts: ['SLOW', 'MED', 'FAST']}),
  opt('PICKER', 'picker', 'enum', {opts: PICKER_STYLES, set: setPicker}),
  opt('BOOT ANIM', 'boot', 'enum', {opts: BOOTS, onYes: (s, t) => { if (s.opts.boot) s.modal = {kind: 'boot', style: s.opts.boot, t0: t}; }}),
  opt('LEFT HANDED', 'lefty', 'toggle'),
  act('VERSION', null, {info: '0.1.0'}),
  act('FACTORY RESET', (s, t) => confirm(s, 'FACTORY RESET', ['ERASE ALL SETTINGS', 'PROJECTS ARE KEPT'], 'SYSTEM ONLY', 'RESET', t2 => progress(s, 'RESETTING', t2, () => toast(s, 'SETTINGS RESET', t2 + 700)))),
]);

// Project slot browser. mode: 'load' | 'save' | 'manage'
const BROWSER = {kind: 'browser',
  title: e => ({load: 'LOAD PROJECT', save: 'SAVE AS', manage: 'PROJECTS'})[e.mode],
  count: () => 128,
  yes(s, e, t) {
    const i = e.sel, sl = s.slots[i];
    if (e.mode === 'load') { if (!sl) return toast(s, 'EMPTY SLOT', t); if (i === s.active) return toast(s, 'ALREADY ACTIVE', t); return loadProject(s, i, t); }
    if (e.mode === 'save') {
      if (sl?.prot) return toast(s, 'WRITE PROTECTED', t);
      if (!sl) return push(s, NAMER, {name: (s.slots[s.active]?.name || '').padEnd(NAMELEN), cur: 0, title: 'NAME ' + pad3(i + 1), done: (nm, t2) => { pop(s, t2); saveProject(s, i, t2, nm); }}, t);
      if (i === s.active) return saveProject(s, i, t);
      return confirm(s, 'OVERWRITE', ['REPLACE PROJECT ' + pad3(i + 1)], sl.name, 'SAVE', t2 => saveProject(s, i, t2, s.slots[s.active].name));
    }
    // manage: action popup per slot
    if (!sl) return popup(s, pad3(i + 1) + ' EMPTY', [
      ['NEW PROJECT', t2 => push(s, NAMER, {name: 'UNTITLED'.padEnd(NAMELEN), cur: 0, title: 'NEW ' + pad3(i + 1), done: (nm, t3) => { pop(s, t3); progress(s, 'CREATING', t3, () => { s.slots[i] = {name: nm, prot: false}; s.active = i; s.dirty = false; toast(s, 'NEW PROJECT', t3 + 700); }); }}, t2)],
      ['SAVE HERE', t2 => saveProject(s, i, t2)]]);
    const items = [];
    if (i !== s.active) items.push(['LOAD', t2 => loadProject(s, i, t2)]);
    items.push(['SAVE HERE', t2 => sl.prot ? toast(s, 'WRITE PROTECTED', t2) : i === s.active ? saveProject(s, i, t2) : confirm(s, 'OVERWRITE', ['REPLACE PROJECT ' + pad3(i + 1)], sl.name, 'SAVE', t3 => saveProject(s, i, t3, s.slots[s.active].name))]);
    items.push(['RENAME', t2 => push(s, NAMER, {name: sl.name.padEnd(NAMELEN), cur: 0, title: 'RENAME', done: (nm, t3) => { sl.name = nm; pop(s, t3); toast(s, 'RENAMED', t3); }}, t2)]);
    items.push([sl.prot ? 'UNPROTECT' : 'PROTECT', t2 => { sl.prot = !sl.prot; toast(s, sl.prot ? 'WRITE PROTECTED' : 'UNPROTECTED', t2); }]);
    if (i !== s.active) items.push(['DELETE', t2 => sl.prot ? toast(s, 'WRITE PROTECTED', t2) : confirm(s, 'DELETE PROJECT', ['CANNOT BE UNDONE'], sl.name, 'DELETE', t3 => { s.slots[i] = null; toast(s, 'DELETED', t3); })]);
    popup(s, sl.name, items);
  },
  draw(fb, s, e) {
    titleBar(fb, this.title(e), (e.sel + 1) + '/128', true);
    listBody(fb, 128, e.sel, e.first, (i, y, on) => {
      const sl = s.slots[i]; text(fb, 3, y + 2, pad3(i + 1), !on, 4);
      if (sl) textP(fb, 19, y + 2, sl.name, !on); else hdots(fb, 19, y + 4, 31, !on);
      if (sl?.prot) lock(fb, 106, y + 2, !on);
      if (i === s.active) { rect(fb, 114, y + 3, 3, 3, !on); if (s.dirty) { /* hollow = unsaved changes */ pixel(fb, 115, y + 4, on); } }
    });
  }};

// Name editor: 12 characters at 2x, character wheel above/below the cursor.
const NAMER = {kind: 'namer',
  input(s, e, ev, t) {
    const ch = [...e.name], ci = CHARS.indexOf(ch[e.cur]);
    if (ev === 'left') e.cur = clamp(e.cur - 1, 0, NAMELEN - 1);
    else if (ev === 'right') e.cur = clamp(e.cur + 1, 0, NAMELEN - 1);
    else if (ev === 'up' || ev === 'enc+') { ch[e.cur] = CHARS[(ci + 1) % CHARS.length]; e.name = ch.join(''); e.spin = {d: 1, t0: t}; }
    else if (ev === 'down' || ev === 'enc-') { ch[e.cur] = CHARS[(ci + CHARS.length - 1) % CHARS.length]; e.name = ch.join(''); e.spin = {d: -1, t0: t}; }
    else if (YES(ev)) { const nm = e.name.trimEnd(); if (!nm) return toast(s, 'NAME IS EMPTY', t); e.done(nm, t); }
    else if (ev === 'back') pop(s, t);
    else if (ev === 'rand') { e.name = randomName().padEnd(NAMELEN); e.scr = t; e.cur = 0; }
  },
  draw(fb, s, e, t) {
    titleBar(fb, e.title, (e.cur + 1) + '/' + NAMELEN, true);
    // SHIFT+YES: random name; the characters scramble and land left to right (~350 ms)
    const scr = i => e.scr !== undefined && t - e.scr < 100 + i * 20 && e.name[i] !== ' ' ? CHARS[1 + ((i * 7 + idiv(t, 40) * 13) % 36)] : e.name[i];
    const X = i => 5 + i * 10, Y = 25;
    for (let i = 0; i < NAMELEN; i++) {
      const c = scr(i), on = i === e.cur;
      if (on) rrect(fb, X(i) - 1, Y - 2, 10, 14, 1);
      if (c !== ' ') bigText(fb, X(i), Y, c, 2, on ? 0 : 1);
      if (!on) hdots(fb, X(i), Y + 12, 8, 1);
    }
    // character wheel: next above, previous below (up/encoder right = next)
    const ci = CHARS.indexOf(e.name[e.cur]), nx = CHARS[(ci + 1) % CHARS.length], pv = CHARS[(ci + CHARS.length - 1) % CHARS.length];
    const lift = e.spin && t - e.spin.t0 < 90 ? e.spin.d : 0, cx = X(e.cur) + 2;
    const sym = (ch, y) => ch === ' ' ? hdots(fb, cx, y + 4, 4, 1) : text(fb, cx, y, ch, 1);
    sym(nx, 15 - lift); sym(pv, 42 - lift);
    rect(fb, 0, 52, 128, 1, 1);
    textP(fb, 3, 56, 'SHIFT+YES RANDOM', 1);
    rightP(fb, 124, 56, 'YES DONE', 1);
  }};

// Pattern management grid: rows WHOLE / KIT / SEQ x columns CLEAR / SAVE / RELOAD.
const PROWS = ['ALL', 'KIT', 'SEQ'], PCOLS = ['CLEAR', 'SAVE', 'RELOAD'], PWHAT = ['WHOLE PATTERN', 'KIT DATA', 'SEQUENCE DATA'];
const PATTERN = {kind: 'pattern',
  input(s, e, ev, t) {
    if (ev === 'up') e.r = clamp((e.r ?? 0) - 1, 0, 2); else if (ev === 'down') e.r = clamp((e.r ?? 0) + 1, 0, 2);
    else if (ev === 'left') e.c = clamp((e.c ?? 1) - 1, 0, 2); else if (ev === 'right') e.c = clamp((e.c ?? 1) + 1, 0, 2);
    else if (ev === 'back') pop(s, t);
    else if (YES(ev)) {
      const r = e.r ?? 0, c = e.c ?? 1, what = PWHAT[r], p = s.pattern;
      if (c === 2 && !p.saved) return toast(s, 'NO SAVED PATTERN', t);
      if (c === 1 && !s.slots[s.active]) return toast(s, 'SAVE PROJECT FIRST', t);
      const title = PCOLS[c] + ' ' + p.name;
      const msg = c === 0 ? ['CLEAR IN WORKING STATE'] : c === 1 ? ['WRITE TO PROJECT'] : ['REVERT TO SAVED COPY'];
      confirm(s, title, msg, what, PCOLS[c], t2 => {
        if (c === 1) progress(s, 'SAVING', t2, () => { p.saved = true; toast(s, 'PATTERN SAVED', t2 + 700); });
        else { s.dirty = true; toast(s, c ? 'RELOADED' : 'CLEARED', t2); }
      });
    }
  },
  draw(fb, s, e) {
    const r0 = e.r ?? 0, c0 = e.c ?? 1;
    titleBar(fb, 'PATTERN ' + s.pattern.name, s.pattern.saved ? 'SAVED' : 'NOT SAVED', true);
    for (let c = 0; c < 3; c++) for (let r = 0; r < 3; r++) {
      const x = 24 + c * 35, y = 11 + r * 13, on = r === r0 && c === c0, disabled = c === 2 && !s.pattern.saved;
      if (on) rrect(fb, x, y, 33, 11, 1); else rframe(fb, x, y, 33, 11, 1);
      (disabled ? dimP : textP)(fb, x + 17 - idiv(textPWidth(PCOLS[c]), 2), y + 3, PCOLS[c], on ? 0 : 1);
    }
    for (let r = 0; r < 3; r++) { const y = 11 + r * 13; textP(fb, 2, y + 3, PROWS[r], 1); if (r === r0) rect(fb, 2, y + 9, textPWidth(PROWS[r]), 1, 1); }
    rect(fb, 0, 52, 128, 1, 1);
    centerP(fb, 64, 56, PCOLS[c0] + ' ' + PWHAT[r0], 1);
  }};

const PROJECT = list('PROJECT', [
  act('SAVE', (s, t) => s.slots[s.active]?.prot ? toast(s, 'WRITE PROTECTED', t) : saveProject(s, s.active, t), {info: s => (s.dirty ? 'CHANGED' : 'SAVED')}),
  act('SAVE AS', (s, t) => push(s, BROWSER, {mode: 'save', sel: s.active, first: s.active}, t), {chev: true}),
  act('LOAD', (s, t) => push(s, BROWSER, {mode: 'load', sel: s.active, first: s.active}, t), {chev: true}),
  act('RENAME', (s, t) => push(s, NAMER, {name: s.slots[s.active].name.padEnd(NAMELEN), cur: 0, title: 'RENAME', done: (nm, t2) => { s.slots[s.active].name = nm; pop(s, t2); toast(s, 'RENAMED', t2); }}, t), {chev: true}),
  act('MANAGE', (s, t) => push(s, BROWSER, {mode: 'manage', sel: s.active, first: s.active}, t), {chev: true}),
  act('PURGE POOL', (s, t) => confirm(s, 'PURGE POOL', ['DROP UNUSED PRESETS', 'LIBRARY IS KEPT'], '23 PRESETS', 'PURGE', t2 => toast(s, 'POOL PURGED', t2))),
]);
const ROOT = list('SETTINGS', [
  sub('PROJECT', PROJECT), act('PATTERN', (s, t) => push(s, PATTERN, {r: 0, c: 1}, t), {chev: true}), sub('MIDI', MIDI), sub('SYSTEM', SYSTEM),
]);

function listInput(s, e, ev, t) {
  const L = e.screen, it = L.items[e.sel];
  if (ev === 'up') e.sel = clamp(e.sel - 1, 0, L.items.length - 1);
  else if (ev === 'down') e.sel = clamp(e.sel + 1, 0, L.items.length - 1);
  else if (ev === 'back' || (ev === 'left' && !it.kind)) pop(s, t);
  else if (it.kind && (ev === 'left' || ev === 'right' || ev === 'enc+' || ev === 'enc-')) {
    const d = ev === 'right' || ev === 'enc+' ? 1 : -1, v = s.opts[it.key];
    const lo = it.kind === 'enum' ? 0 : it.kind === 'toggle' ? 0 : it.min, hi = it.kind === 'enum' ? it.opts.length - 1 : it.kind === 'toggle' ? 1 : it.max;
    s.opts[it.key] = clamp(v + d, lo, hi); e.flash = t; it.set?.(s.opts[it.key]);
  }
  else if (YES(ev) || ev === 'right') {
    if (it.sub) push(s, it.sub, {}, t);
    else if (it.kind === 'toggle' && YES(ev)) { s.opts[it.key] ^= 1; e.flash = t; }
    else if (it.onYes && YES(ev)) it.onYes(s, t);
    else if (it.run && (YES(ev) || it.chev)) it.run(s, t);
  }
  follow(e, L.items.length);
}
function listDraw(fb, s, e, t) {
  const L = e.screen, depth = s.stack.length > 1;
  titleBar(fb, L.title, (e.sel + 1) + '/' + L.items.length, depth);
  listBody(fb, L.items.length, e.sel, e.first, (i, y, on) => {
    const it = L.items[i]; textP(fb, 4, y + 2, it.label, !on);
    if (it.sub || it.chev) chevR(fb, 114, y + 2, !on);
    else if (it.kind) { const x = drawValue(fb, it, s.opts[it.key], y, on); if (on) { triL(fb, x - 5, y + 2, 0); triR(fb, 116, y + 2, 0); } }
    else if (it.info) { const v = typeof it.info === 'function' ? it.info(s) : it.info; rightP(fb, 116, y + 2, v, !on); }
  });
}

// ---- modal drawing ----
function drawModal(fb, s, t) {
  const m = s.modal; if (!m) return;
  if (m.kind === 'confirm') {
    m.open = Math.min(3, m.open + 1);
    const w = window_(fb, 12, 4 + (3 - m.open) * 2, 100, 52, m.title), y0 = 4 + (3 - m.open) * 2;
    const two = m.lines.length > 1;
    m.lines.forEach((l, k) => centerP(fb, 62, y0 + (two ? 11 : 14) + k * 7, l, 1));
    const cy = y0 + (two ? 25 : 23);
    if (m.chip) { const cw = textPWidth(m.chip) + 10; rrect(fb, 62 - idiv(cw, 2), cy, cw, 9, 1); centerP(fb, 62, cy + 2, m.chip, 0); }
    for (let i = 0; i < 2; i++) { const x = 20 + i * 44, on = m.sel === i, y = y0 + 37;
      if (on) { rframe(fb, x - 2, y - 2, 48, 13, 1); rrect(fb, x, y, 44, 9, 1); } else rframe(fb, x, y, 44, 9, 1);
      centerP(fb, x + 22, y + 2, i ? m.ok : 'CANCEL', on ? 0 : 1); }
  } else if (m.kind === 'popup') {
    const h = 12 + m.items.length * 9 + 2, y = clamp(32 - idiv(h, 2), 2, 62 - h), w = window_(fb, 34, y, 70, h, m.title.length > 12 ? m.title.slice(0, 12) : m.title);
    m.items.forEach(([l], k) => { const yy = w.y + k * 9, on = k === m.sel; if (on) rrect(fb, w.x, yy, w.w, 9, 1); textP(fb, w.x + 3, yy + 2, l, on ? 0 : 1); });
  } else if (m.kind === 'progress') {
    const p = clamp(idiv((t - m.t0) * 60, 700), 0, 60);
    const w = window_(fb, 24, 18, 80, 26, m.title);
    rframe(fb, w.x + 6, w.y + 3, 64, 7, 1); rect(fb, w.x + 8, w.y + 5, p, 3, 1);
    if (t - m.t0 > 760) { s.modal = null; m.then(); }
  } else if (m.kind === 'boot') {
    rect(fb, 0, 0, 128, 64, 0); if (drawBoot(fb, m.style, t - m.t0)) s.modal = null;
  }
}
function modalInput(s, ev, t) {
  const m = s.modal;
  if (m.kind === 'confirm') { if (ev === 'left') m.sel = 0; else if (ev === 'right') m.sel = 1; else if (ev === 'back') s.modal = null; else if (YES(ev)) { s.modal = null; if (m.sel) m.onOk(t); } }
  else if (m.kind === 'popup') { if (ev === 'up') m.sel = clamp(m.sel - 1, 0, m.items.length - 1); else if (ev === 'down') m.sel = clamp(m.sel + 1, 0, m.items.length - 1); else if (ev === 'back' || ev === 'left') s.modal = null; else if (YES(ev)) { s.modal = null; m.items[m.sel][1](t); } }
  else if (m.kind === 'boot') s.modal = null;
}
function drawToast(fb, s, t) {
  const o = s.toast; if (!o || t < o.t0) return; const a = idiv(t - o.t0, 33), total = 45; if (a > total) { s.toast = null; return; }
  const lift = a < 5 ? 5 - a : a > total - 5 ? 5 - (total - a) : 0, y = 55 + lift, w = textPWidth(o.msg) + 8, x = 128 - w;
  rect(fb, x - 1, y - 1, w + 1, 10, 0); rect(fb, x, y, w, 9, 1); textP(fb, x + 4, y + 2, o.msg, 0);
}

// ---- boot animation: the firmware's BURST (lib/ui.js drawBoot, ported to display/ui.h). Returns true when finished. ----
export function drawBoot(fb, style, ms) {
  return BOOTS[style] === 'BURST' ? drawBurst(fb, ms) : true;
}

// ---- exported prototypes for the Menus & overlays tab ----
export const settingsMenu = {id: 'settings', name: 'SETTINGS menu',
  note: 'Full SETTINGS flow from requirements.md (Digitone II model): PROJECT save / save as / load / rename / manage slots (protect, delete, new) / purge pool, PATTERN clear-save-reload grid for whole/kit/sequence, MIDI and SYSTEM options. Option rows change with left/right or the data encoder; YES on a toggle flips it, YES on BOOT ANIM previews it. Saving shows progress then a toast.',
  hint: 'Up/down = move, right/YES = enter, left/NO = back, left/right/enc on an option = change value, mouse wheel = data encoder',
  init: () => makeSys(),
  input(s, ev, t) {
    if (s.modal) return modalInput(s, ev, t);
    const e = s.stack[s.stack.length - 1];
    if (e.screen.kind === 'list') return listInput(s, e, ev, t);
    if (e.screen.kind === 'browser') {
      if (ev === 'up' || ev === 'enc-') e.sel = clamp(e.sel - 1, 0, 127); else if (ev === 'down' || ev === 'enc+') e.sel = clamp(e.sel + 1, 0, 127);
      else if (ev === 'back' || ev === 'left') pop(s, t); else if (YES(ev)) e.screen.yes(s, e, t);
      follow(e, 128); return;
    }
    e.screen.input(s, e, ev, t);
  },
  draw(fb, s, t) {
    const e = s.stack[s.stack.length - 1], f = createFb();
    if (e.screen.kind === 'list') listDraw(f, s, e, t); else e.screen.draw(f, s, e, t);
    // horizontal slide between menu levels (4 frames, ease-out)
    const sl = s.slide;
    if (sl && sl.from && t - sl.t0 < 140) {
      const k = 128 - idiv(128 * (t - sl.t0), 140), off = sl.dir * k;
      for (let y = 0; y < 64; y++) for (let x = 0; x < 128; x++) {
        const nx = x - off, ox = x - off + sl.dir * 128, src = nx >= 0 && nx < 128 ? [f, nx] : ox >= 0 && ox < 128 ? [sl.from, ox] : null;
        if (src && (src[0][(y >> 3) * 128 + src[1]] >> (y & 7)) & 1) pixel(fb, x, y, 1); }
    } else { fb.set(f); s.slide = null; }
    s.last = f;
    drawModal(fb, s, t); drawToast(fb, s, t);
  }};

export const bootAnim = {id: 'boot', name: 'Boot animation',
  note: 'ELECTRUM power-on: a hit in the middle flashes and rings, one particle per logo pixel explodes outward, hangs, then snaps into the word with an exponential ease. Loading ends when the word is complete; no separate loading bar. Timings live in BURST in lib/ui.js (the firmware renderer, display/ui.h, is a port of it).',
  hint: 'Any key = replay',
  init: () => ({t0: 0, started: false}),
  input(st, ev, t) { st.t0 = t; },
  draw(fb, st, t) { if (!st.started) { st.t0 = t; st.started = true; } drawBoot(fb, 1, t - st.t0); }};

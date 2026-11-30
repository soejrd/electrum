// UI pattern prototypes: menus, windows, overlays, transitions. Each demo is
// {id,name,note,hint,init(),draw(fb,st,t,bg),input(st,ev)} where ev is
// 'left'|'right'|'up'|'down'|'push'|'back'. bg() returns a firmware screen frame to draw on top of.
import {clear, pixel, rect, frame, text, textP, textPWidth, textWidth, bigText, invert, dither, hdots, vdots, idiv, line, scrollbar as fwScrollbar, rrect, rframe} from './fb.js';
import {number, renderState, packState, V} from './screens.js';
import {machines, md_picker_names, m2k_picker_names} from './metadata.js';

const clamp = (v, a, b) => Math.max(a, Math.min(b, v));
const centered = (fb, cx, y, s, on = 1) => text(fb, cx - idiv(textWidth(s), 2), y, s, on, 5);
/** Window chrome: shadow, 1px frame, inverted title bar. Returns the inner rect. */
export function window_(fb, x, y, w, h, title) {
  rrect(fb, x + 2, y + 2, w, h, 1);                    // hard shadow
  rrect(fb, x, y, w, h, 0); rframe(fb, x, y, w, h, 1);
  if (title) { rect(fb, x, y, w, 8, 1); pixel(fb, x, y, 0); pixel(fb, x + w - 1, y, 0); textP(fb, x + 3, y + 2, title, 0, 1); }
  return {x: x + 2, y: y + (title ? 10 : 2), w: w - 4, h: h - (title ? 12 : 4)};
}
function scrollbar(fb, x, y, h, count, first, visible) {
  rect(fb, x, y, 3, h, 1); rect(fb, x + 1, y + 1, 1, h - 2, 0);
  if (count > visible) { const th = Math.max(5, idiv((h - 2) * visible, count)); rect(fb, x + 1, y + 1 + idiv((h - 2 - th) * first, count - visible), 1, th, 1); }
}

const SETTINGS = [['MIDI CH',1,16],['CLOCK',0,2],['BRIGHT',8,15],['SWING',50,75],['TRIG LEN',12,64],['CLICK',0,1],['KEYS',1,2],['SCREEN',60,300],['LEFTY',0,1],['RESET',0,0]];
const CLOCK = ['INT','MIDI','USB'];

// ---- Machine picker: real PICKER view (v2 layout) driven interactively ----
const labelOf = m => m.family + (m.family.endsWith('+') ? '' : '-') + m.role;
const idByLabel = Object.fromEntries(machines.map(m => [labelOf(m), m.id]));
const FAMS = ['T', 'E', 'P'];
const picker = {id:'picker', name:'Machine picker', note:'macOS-style columns: MD / M2K, then families, then voices. The chosen item in each earlier column stays boxed with a chevron; the active column has the filled cursor. Locked header stays on the left.', hint:'Up/down = move, right/push = go into, left/back = go up, push on a voice = assign',
  init:() => ({folder:0, family:1, cursor:0, col:2, assigned:32}),
  list(st) { return st.folder === 1 ? m2k_picker_names : md_picker_names.filter(n => n[0] === FAMS[st.family]); },
  voiceCol(st) { return st.folder === 1 ? 1 : 2; },
  input(st, ev) {
    const vc = this.voiceCol(st), list = this.list(st);
    if (ev === 'up' || ev === 'down') { const d = ev === 'down' ? 1 : -1;
      if (st.col === 0) { st.folder = clamp(st.folder + d, 0, 1); st.cursor = 0; }
      else if (st.col === 1 && st.folder === 0) { st.family = clamp(st.family + d, 0, 2); st.cursor = 0; }
      else st.cursor = clamp(st.cursor + d, 0, list.length - 1); }
    if (ev === 'right' || ev === 'push') { if (st.col < vc) { st.col++; st.cursor = 0; } else if (ev === 'push') st.assigned = idByLabel[list[st.cursor]] ?? st.assigned; }
    if (ev === 'left' || ev === 'back') st.col = Math.max(0, st.col - 1);
  },
  draw(fb, st) {
    fb.set(renderState(packState({v: 6, connected: true, track: 3, machineId: st.assigned, playing: true, viewId: V.PICKER, levels: [100, 40, 90], loopBar: 3,
      pickerFolder: st.folder, pickerFamily: st.family, pickerCursor: st.cursor, pickerColumn: st.col}), undefined, 'v2long'));
  }};

// ---- Overlays: MUTE, ACCENT, SLIDE (shared window chrome, drawn over the dimmed page) ----
const OW = {x: 6, y: 6, w: 116, h: 51};
function overlay(fb, bg, title, right, g = OW) {
  fb.set(bg());
  const w = window_(fb, g.x, g.y, g.w, g.h, title);
  if (right) textP(fb, g.x + g.w - 3 - textPWidth(right), g.y + 2, right, 0, 1);
  return w;
}
// Machinedrum model (SPS-1 UW MKII manual, MUTE p.44, ACCENT p.45, SLIDE p.49): the 16 TRIG keys are one row, so each
// overlay is ONE row of 16 cells. Cells sit at x = 9 + 7i, 5px wide, centred in the window.
const CX = i => 9 + i * 7;
const bitOf = (m, i) => (m >> i) & 1;
function plus(fb, x, y) { rect(fb, x, y + 2, 5, 1, 1); rect(fb, x + 2, y, 1, 5, 1); }
function cross(fb, x, y) { for (let k = 0; k < 5; k++) { pixel(fb, x + k, y + k, 1); pixel(fb, x + 4 - k, y + k, 1); } }
function cursorMark(fb, i, y) { rect(fb, CX(i) + 1, y, 3, 1, 1); pixel(fb, CX(i) + 2, y + 1, 1); }
const MW = {x: 10, y: 14, w: 107, h: 35};
const mute = {id:'mute', name:'Mute overlay', note:'Machinedrum mute window: one row of 16 tracks. Audible = ring, muted = "-", prepared changes show "+" (will unmute) and "X" (will mute) until applied. On hardware the 16 step keys toggle directly; the triangle is only the playground cursor.', hint:'Left/right = cursor, push = prepare toggle, yes = apply (release FUNCTION), back = cancel',
  init:() => ({cur:4, muted:0b0000000000100010, pending:0}),
  input(st, ev) { if (ev === 'left') st.cur = (st.cur + 15) % 16; if (ev === 'right') st.cur = (st.cur + 1) % 16;
    if (ev === 'push') st.pending ^= 1 << st.cur; if (ev === 'yes') { st.muted ^= st.pending; st.pending = 0; } if (ev === 'back') st.pending = 0; },
  draw(fb, st, t, bg) {
    overlay(fb, bg, 'MUTE', '', MW);
    const MX = i => MW.x + 6 + i * 6;     // 5x5 cells, 1px gap
    for (let i = 0; i < 16; i++) { const x = MX(i), y = MW.y + 14, m = bitOf(st.muted, i), p = bitOf(st.pending, i);
      if (p) { if (m) plus(fb, x, y); else cross(fb, x, y); } else if (m) rect(fb, x, y + 2, 5, 1, 1); else frame(fb, x, y, 5, 5, 1);
      if (i % 4 === 0) number(fb, x + 2, y + 9, i + 1, 1);
      if (i === st.cur) { rect(fb, x + 1, y + 6, 3, 1, 1); pixel(fb, x + 2, y + 7, 1); } }
  }};
// ---- ACCENT / SLIDE with scope: ALL pattern vs one track ----
// MD model: a global ALL pattern (16 steps) plus an optional own pattern per track. The title bar carries a two-tab bar [ALL | TRK nn].
// Arrows: left/right switch between the ALL tab and the TRACK tab, up/down on the TRACK tab change the track. The 16 TRIG keys toggle steps
// (playground: click a step or move the cursor and push). Accent level = the DATA encoder (playground: enc +/- buttons, [ ] keys or mouse wheel).
// BACK switches the current track's own pattern off again (it then follows ALL).
const rnd = n => { let s = n * 2654435761 >>> 0; return () => (s = (s * 1664525 + 1013904223) >>> 0) / 4294967296; };
function scopedInit(kind) {
  const all = kind === 'accent' ? [1,0,0,0,1,0,0,1,1,0,0,0,1,0,1,0] : [0,0,0,1,0,1,0,0,1,0,1,0,1,1,0,0], T = [], own = [];
  for (let t = 0; t < 16; t++) { const r = rnd(t + 7); own[t] = t === 4 || t === 5 || t === 9 ? 1 : 0; T[t] = own[t] ? all.map((v, i) => (r() < 0.35 ? 1 - v : v)) : all.slice(); }
  return {kind, cur:2, scope:0, trk:4, amt:9, all, T, own, val:[20,-1,90,40,-1,70,-1,10,64,-1,110,-1,30,80,-1,50]};
}
const stepsOf = st => st.scope ? st.T[st.trk] : st.all;
function toggleStep(st, i) { if (st.scope && !st.own[st.trk]) { st.own[st.trk] = 1; st.T[st.trk] = st.all.slice(); } stepsOf(st)[i] ^= 1; }
function scopedInput(st, ev) {
  if (ev === 'left') st.scope = 0; if (ev === 'right') st.scope = 1;
  if (st.scope && ev === 'up') st.trk = (st.trk + 1) % 16; if (st.scope && ev === 'down') st.trk = (st.trk + 15) % 16;
  if (ev === 'push') toggleStep(st, st.cur);
  if (ev === 'back' && st.scope) st.own[st.trk] = 0;           // track follows ALL again
  if (st.kind === 'accent' && ev === 'enc+') st.amt = Math.min(15, st.amt + 1); if (st.kind === 'accent' && ev === 'enc-') st.amt = Math.max(0, st.amt - 1);
  if (st.kind === 'slide' && (ev === 'enc+' || ev === 'enc-') && st.val[st.cur] >= 0) st.val[st.cur] = clamp(st.val[st.cur] + (ev === 'enc+' ? 4 : -4), 0, 127);
}
// click = pressing a TRIG key: the step toggles; clicking a track-strip cell (accent) selects that track
function scopedClick(st, x, y, stripY) {
  const i = Math.round((x - 9 - 2) / 7); if (i < 0 || i > 15) return;
  if (stripY !== undefined && y >= stripY - 2 && y < stripY + 8) { st.scope = 1; st.trk = i; return; }
  st.cur = i; toggleStep(st, i);
}
const tnum = t => (t < 9 ? '0' : '') + (t + 1);
function accentBody(fb, st, base) {
  const a = stepsOf(st);
  for (let i = 0; i < 16; i++) { const x = CX(i), on = a[i], h = on ? 4 + idiv(st.amt * 10, 15) : 3;
    rect(fb, x, base - h, 5, h, 1); if (on) rect(fb, x + 1, base - h - 3, 3, 1, 1);
    if (i === st.cur) cursorMark(fb, i, base + 2); }
}
function slideBody(fb, st, y, gy0, gy1) {
  const a = stepsOf(st);
  for (let i = 0; i < 16; i++) { const x = CX(i), lock = st.val[i] >= 0, on = a[i];
    if (lock) { if (on) rect(fb, x, y, 5, 5, 1); else frame(fb, x, y, 5, 5, 1); }
    else if (on) rect(fb, x + 1, y + 1, 3, 3, 1); else pixel(fb, x + 2, y + 2, 1);
    if (i === st.cur) cursorMark(fb, i, y + 7); }
  const Y = v => gy1 - idiv(v * (gy1 - gy0), 127), nodes = []; for (let i = 0; i < 16; i++) if (st.val[i] >= 0) nodes.push(i);
  nodes.forEach((i, k) => { const x0 = CX(i) + 2, x1 = k + 1 < nodes.length ? CX(nodes[k + 1]) + 2 : CX(15) + 2, y0 = Y(st.val[i]);
    if (a[i] && k + 1 < nodes.length) line(fb, x0, y0, x1, Y(st.val[nodes[k + 1]])); else hdots(fb, x0, y0, x1 - x0, 1, 2); });
  nodes.forEach(i => { const x = CX(i) + 2, y = Y(st.val[i]); rrect(fb, x - 1, y - 1, 3, 3, 1); if (i === st.cur) rframe(fb, x - 3, y - 3, 7, 7, 1); });
}
// tab bar in the title bar: the active tab is a black tab that grows out of the window body (square bottom, top corners rounded by 1px)
function tabBar(fb, st) {
  const T = 'TRK ' + tnum(st.trk), wA = textPWidth('ALL'), wT = textPWidth(T), xT = OW.x + OW.w - 5 - wT, xA = xT - 10 - wA;
  [[xA, wA, 'ALL', !st.scope], [xT, wT, T, st.scope]].forEach(([x, w, s, on]) => {
    if (on) { rect(fb, x - 3, OW.y + 1, w + 6, 8, 0); pixel(fb, x - 3, OW.y + 1, 1); pixel(fb, x + w + 2, OW.y + 1, 1); }
    textP(fb, x, OW.y + 2, s, on ? 1 : 0, 1); });
}
function trackStrip(fb, st, y) {                              // ring = track follows ALL, filled = own pattern, box = edited track (only in TRACK tab)
  for (let t = 0; t < 16; t++) { const x = CX(t); if (st.own[t]) rect(fb, x, y, 5, 5, 1); else frame(fb, x, y, 5, 5, 1);
    if (st.scope && t === st.trk) rframe(fb, x - 1, y - 1, 7, 7, 1); }
}
// Accent level readout (chosen variant): no permanent readout; when the DATA encoder moves, a chip with a 15-segment meter and the number
// appears above the bars for ~1s. Bar heights always reflect the level.
const accentP = {id:'accent', name:'Accent', note:'Tab bar [ALL | TRK nn] in the title bar. Track strip above the steps: ring = track follows ALL, filled = track has its own accent pattern, box = track being edited. Turning the DATA encoder shows a level chip (meter + number) for about a second.',
  hint:'Left/right = ALL tab / TRACK tab, up/down (on TRACK tab) = track, click or push = toggle step, enc +/- ([ ] or wheel) = level, back = track follows ALL again',
  init: () => ({...scopedInit('accent'), flash: 0}), input(st, ev) { scopedInput(st, ev); if (ev === 'enc+' || ev === 'enc-') st.flash = 75; }, click: (st, x, y) => scopedClick(st, x, y, 18),
  draw(fb, st, t, bg) {
    overlay(fb, bg, 'ACCENT', ''); tabBar(fb, st); trackStrip(fb, st, 18); accentBody(fb, st, 51);
    if (st.flash > 0) { st.flash--; rrect(fb, 30, 26, 68, 11, 0); rframe(fb, 30, 26, 68, 11, 1);
      for (let i = 0; i < 15; i++) { if (i < st.amt) rect(fb, 34 + i * 3, 29, 2, 5, 1); else pixel(fb, 35 + i * 3, 31, 1); } number(fb, 90, 29, st.amt, 1); }
  }};
const slideP = {id:'slide', name:'Slide', note:'Tab bar [ALL | TRK nn] in the title bar. A slide trig only does something on a step with a parameter lock: it glides to the next locked value and arrives at the next drum trig. Filled = slide on a locked step, ring = locked but no slide, dot = no lock.',
  hint:'Left/right = ALL tab / TRACK tab, up/down (on TRACK tab) = track, click or push = toggle slide trig, enc +/- = edit lock value, back = track follows ALL again',
  init: () => scopedInit('slide'), input: scopedInput, click: (st, x, y) => scopedClick(st, x, y),
  draw(fb, st, t, bg) { overlay(fb, bg, 'SLIDE', ''); tabBar(fb, st); slideBody(fb, st, 18, 29, 46);
    textP(fb, 10, 50, 'STEP ' + (st.cur + 1) + (!st.scope ? (stepsOf(st)[st.cur] ? '  SLIDE' : '') : st.val[st.cur] >= 0 ? (stepsOf(st)[st.cur] ? '  SLIDE' : '  HOLD') : '  NO LOCK'), 1, 1); if (st.scope && st.val[st.cur] >= 0) number(fb, 113, 50, st.val[st.cur], 1); }};

export const patterns = [
 picker, mute, accentP, slideP,
 {id:'list', name:'Settings list', note:'Scrolling list, inverted selection row, scrollbar, value column.', hint:'Turn = move, push = edit value, back = leave edit',
  init:() => ({sel:0, first:0, edit:false, vals:SETTINGS.map(s => s[1])}),
  input(st, ev) {
    if (!st.edit) { if (ev === 'right' || ev === 'down') st.sel = Math.min(9, st.sel + 1); if (ev === 'left' || ev === 'up') st.sel = Math.max(0, st.sel - 1); if (ev === 'push') st.edit = true; }
    else { const [, , mx] = SETTINGS[st.sel]; if (ev === 'right') st.vals[st.sel] = Math.min(mx, st.vals[st.sel] + 1); if (ev === 'left') st.vals[st.sel] = Math.max(0, st.vals[st.sel] - 1); if (ev === 'back' || ev === 'push') st.edit = false; }
  },
  draw(fb, st) {
    st.first = clamp(st.first, st.sel - 4, st.sel); if (st.first < 0) st.first = 0;
    rect(fb, 0, 0, 128, 7, 1); text(fb, 3, 1, 'SETTINGS', 0, 5); text(fb, 100, 1, (st.sel + 1) + '/10', 0, 4);
    for (let r = 0; r < 5; r++) { const i = st.first + r, y = 9 + r * 11, on = i === st.sel;
      if (on) rrect(fb, 0, y - 1, 120, 10, 1);
      text(fb, 4, y + 1, SETTINGS[i][0], !on, 5);
      const v = i === 1 ? CLOCK[st.vals[i]] : i === 9 ? 'GO' : String(st.vals[i]);
      const vx = 116 - textWidth(v, 5); if (on && st.edit) { rect(fb, vx - 3, y, textWidth(v, 5) + 6, 8, 0); frame(fb, vx - 3, y, textWidth(v, 5) + 6, 8, 1); text(fb, vx, y + 1, v, 1, 5); } else text(fb, vx, y + 1, v, !on, 5); }
    fwScrollbar(fb, 122, 8, 53, 10, st.sel, 5);
  }},
 {id:'value-popup', name:'Value popup', note:'Window that opens over the page for a precise edit with a bar and big number.', hint:'Turn = change value, push = open/close',
  init:() => ({open:true, v:72, anim:0}),
  input(st, ev) { if (ev === 'push' || ev === 'back') st.open = !st.open; if (ev === 'right') st.v = Math.min(127, st.v + (st.fast ? 8 : 1)); if (ev === 'left') st.v = Math.max(0, st.v - 1); },
  draw(fb, st, t, bg) {
    fb.set(bg()); st.anim = clamp(st.anim + (st.open ? 1 : -1), 0, 4);
    if (!st.anim) return; const h = 6 + st.anim * 8;
    const w = window_(fb, 20, 32 - idiv(h, 2) - 2, 88, h + 2, st.anim > 2 ? 'FILTER  BASE' : '');
    if (st.anim === 4) { bigText(fb, 26, 28, String(st.v), 3, 1, 5); rect(fb, 66, 32, 38, 5, 1); rect(fb, 67, 33, 36, 3, 0); rect(fb, 67, 33, idiv(st.v * 36, 127), 3, 1); text(fb, 66, 42, '0', 1, 5); text(fb, 94, 42, '127', 1, 4); }
  }},
 {id:'confirm', name:'Confirm dialog', note:'Same chrome as the value popup: titled window with cascading shadow, the subject in an inverted chip, side-by-side buttons. Safe option focused first.', hint:'Left/right = choose, push = confirm, back = cancel',
  init:() => ({sel:0, result:'', timer:0, open:0}),
  input(st, ev) { if (st.timer) return; if (ev === 'left') st.sel = 0; if (ev === 'right') st.sel = 1; if (ev === 'push') { st.result = st.sel ? 'SAVED' : 'CANCELLED'; st.timer = 36; } if (ev === 'back') { st.result = 'CANCELLED'; st.timer = 36; } },
  draw(fb, st, t, bg) {
    fb.set(bg()); st.open = Math.min(3, st.open + 1);
    if (st.timer > 0) { st.timer--; if (!st.timer) { st.open = 0; } const w = window_(fb, 30, 22, 66, 18, ''); centered(fb, 63, 28, st.result); return; }
    const w = window_(fb, 12, 4 + (3 - st.open) * 2, 100, 52, 'OVERWRITE PATTERN');
    centered(fb, 62, 20, 'REPLACE SLOT 3 WITH');
    rrect(fb, 22, 28, 80, 9, 1); centered(fb, 62, 30, 'KICK LOOP 01', 0);
    for (let i = 0; i < 2; i++) { const x = 20 + i * 44, on = st.sel === i;
      if (on) { rframe(fb, x - 2, 39, 48, 13, 1); rrect(fb, x, 41, 44, 9, 1); } else rframe(fb, x, 41, 44, 9, 1);
      centered(fb, x + 22, 43, i ? 'SAVE' : 'CANCEL', on ? 0 : 1); }
  }},
 {id:'toast', name:'Toast / notice', note:'Slides up from the bottom edge, holds, slides away. Non-blocking.', hint:'Push = show again',
  init:() => ({t0:-9999}),
  input(st, ev, t) { if (ev === 'push' || ev === 'right' || ev === 'left') st.t0 = t; },
  draw(fb, st, t, bg) {
    fb.set(bg()); const a = (t - st.t0) / 33 | 0, total = 45; if (st.t0 < 0 || a > total) return;
    // final toast design: a bar sized to its text, right-aligned, slides up from the bottom edge, holds, slides away
    const lift = a < 5 ? 5 - a : a > total - 5 ? 5 - (total - a) : 0, y = 55 + lift, w = textPWidth('PATTERN SAVED', 1) + 8, x = 128 - w;
    rect(fb, x - 1, y - 1, w + 1, 10, 0); rect(fb, x, y, w, 9, 1); textP(fb, x + 4, y + 2, 'PATTERN SAVED', 0, 1);
  }},
 {id:'hud', name:'Edit HUD', note:'Slim parameter readout on the bottom edge while the page stays visible.', hint:'Turn = change, fades after 1.5 s',
  init:() => ({v:64, last:-9999}),
  input(st, ev, t) { if (ev === 'right') { st.v = Math.min(127, st.v + 1); st.last = t; } if (ev === 'left') { st.v = Math.max(0, st.v - 1); st.last = t; } },
  draw(fb, st, t, bg) {
    fb.set(bg()); if (t - st.last > 1500) return;
    rect(fb, 25, 52, 103, 12, 0); rect(fb, 25, 52, 103, 1, 1);
    text(fb, 28, 56, 'BASE', 1, 5); rect(fb, 52, 55, 56, 5, 1); rect(fb, 53, 56, 54, 3, 0); rect(fb, 53, 56, idiv(st.v * 54, 127), 3, 1); number(fb, 118, 56, st.v, 1);
  }},
 {id:'tabs', name:'Page slide', note:'Horizontal page transition with a dot indicator; pages slide 4px per frame.', hint:'Left/right = change page',
  init:() => ({page:0, x:0}),
  input(st, ev) { if (ev === 'right') st.page = Math.min(2, st.page + 1); if (ev === 'left') st.page = Math.max(0, st.page - 1); },
  draw(fb, st) {
    const target = st.page * 128; st.x += clamp(target - st.x, -16, 16) >> 1 || Math.sign(target - st.x);
    const names = ['SOURCE','FILTER','AMP']; rect(fb, 0, 0, 128, 7, 1);
    for (let p = 0; p < 3; p++) { const ox = p * 128 - st.x; if (ox <= -128 || ox >= 128) continue;
      centered(fb, ox + 64, 24, names[p], 1); for (let i = 0; i < 4; i++) for (let j = 0; j < 2; j++) { const X = ox + 14 + i * 26, Y = 38 + j * 10; if (X >= 0 && X < 120) rect(fb, X, Y, 18 + p * 2, 6, 1); } }
    for (let p = 0; p < 3; p++) { const x = 55 + p * 8; if (p === st.page) rect(fb, x, 2, 4, 3, 0); else pixel(fb, x + 1, 3, 0); }
  }},
 {id:'wipe', name:'Screen transition', note:'Dissolve / wipe / blinds between two real firmware screens.', hint:'Push = play, left/right = style',
  init:() => ({style:0, t0:-9999, from:false}),
  input(st, ev, t) { if (ev === 'push') { st.t0 = t; st.from = !st.from; } if (ev === 'right') st.style = (st.style + 1) % 4; if (ev === 'left') st.style = (st.style + 3) % 4; },
  draw(fb, st, t, bg, bg2) {
    const A = st.from ? bg2() : bg(), B = st.from ? bg() : bg2(), p = clamp(idiv(t - st.t0, 12), 0, 32);
    for (let y = 0; y < 64; y++) for (let x = 0; x < 128; x++) {
      const useB = st.style === 0 ? x < p * 4 : st.style === 1 ? y < p * 2 : st.style === 2 ? ((y & 7) < idiv(p, 4)) : ((x * 7 + y * 13) & 31) < p;
      const src = useB ? B : A; if ((src[(y >> 3) * 128 + x] >> (y & 7)) & 1) pixel(fb, x, y, 1); }
    rect(fb, 0, 61, 128, 3, 0); text(fb, 2, 58, ['WIPE','DROP','BLINDS','DISSOLVE'][st.style], 1, 5);
  }},
 {id:'steps', name:'Step grid', note:'16-step row with playhead, accent and p-lock marker; used for pattern overlays.', hint:'Push = toggle step, left/right = move cursor',
  init:() => ({cur:0, on:[1,0,0,0,1,0,0,1,1,0,1,0,1,0,0,0], lock:[0,0,1,0,0,0,0,0,0,0,0,1,0,0,0,0]}),
  input(st, ev) { if (ev === 'right') st.cur = (st.cur + 1) % 16; if (ev === 'left') st.cur = (st.cur + 15) % 16; if (ev === 'push') st.on[st.cur] ^= 1; if (ev === 'up') st.lock[st.cur] ^= 1; },
  draw(fb, st, t) {
    rect(fb, 0, 0, 128, 7, 1); text(fb, 3, 1, 'TRACK 01 STEPS', 0, 5);
    const play = (t / 125 | 0) % 16;
    for (let i = 0; i < 16; i++) { const x = 4 + i * 7.5 | 0, y = 24;
      if (st.on[i]) rect(fb, x, y, 6, 12, 1); else { frame(fb, x, y, 6, 12, 1); }
      if (st.lock[i]) { pixel(fb, x + 2, y + 4, st.on[i] ? 0 : 1); pixel(fb, x + 3, y + 4, st.on[i] ? 0 : 1); }
      if (i === play) rect(fb, x, 18, 6, 3, 1); if (i === st.cur) { rect(fb, x, 40, 6, 1, 1); rect(fb, x + 2, 41, 2, 1, 1); } if (i % 4 === 0) number(fb, x + 3, 12, i + 1, 1); }
    text(fb, 3, 50, 'PUSH TOGGLE  UP LOCK', 1, 5);
  }},
];

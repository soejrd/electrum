// Machine picker iterations (Menus & overlays tab). Same interaction rules as the SETTINGS menu:
// moving the cursor auditions the voice on the track after a short rest (the track header shows it), YES assigns
// (flash + toast), NO reverts to the voice the track had.
// SORT: SHIFT+YES switches between sorting by SOUND (KICK, SNARE, ...) and by ENGINE (TRX, EFM, PI, M2K).
// Events: up/down/left/right, push|yes = YES, back = NO, enc+/enc- = data encoder, rand = SHIFT+YES.
import {rect, pixel, textP, textPWidth, bigText, rrect, rframe, idiv, scrollbar} from './fb.js';
import {machines} from './metadata.js';
import {drawTrackHeader} from './sidebar.js';
import {drawPicker} from './ui.js';

const clamp = (v, a, b) => Math.max(a, Math.min(b, v));
const YES = ev => ev === 'push' || ev === 'yes';
const centerP = (fb, cx, y, s, on = 1) => textP(fb, cx - idiv(textPWidth(s), 2), y, s, on);

// ---- catalogue ----
const SHORT = {BD: 'KICK', B2: 'KICK 2', SD: 'SNARE', XT: 'TOM', MT: 'TOM', CP: 'CLAP', RS: 'RIM', CB: 'COWBELL', CH: 'CL HAT', OH: 'OP HAT', HH: 'HIHAT',
  CY: 'CYMBAL', RC: 'RIDE', CC: 'CRASH', MA: 'MARACAS', CL: 'CLAVES', XC: 'CONGA', ML: 'METAL',
  STAT: 'STATIC', PAR: 'PARALLEL', DYN: 'DYNAMIC', SIN: 'SINE', NOIS: 'NOISE', PERC: 'PERC', 6581: '6581', SAW: 'SAW', PUL: 'PULSE', ENS: 'ENSEMBLE', WAV: 'WAVE', LT: 'LO TOM', HT: 'HI TOM', LC: 'LO CONGA', MC: 'MD CONGA', HC: 'HI CONGA', 6: 'VOX 6', KICK: 'KICK'};
const CAT_OF = r => ['BD', 'B2', 'KICK'].includes(r) ? 'KICK' : r === 'SD' ? 'SNARE' : ['XT', 'MT', 'XC', 'LT', 'HT'].includes(r) ? 'TOM' : ['CH', 'OH', 'HH'].includes(r) ? 'HAT'
  : ['CY', 'RC', 'CC'].includes(r) ? 'CYMBAL' : ['CP', 'RS', 'CB', 'MA', 'CL', 'ML', 'LC', 'MC', 'HC'].includes(r) ? 'PERC' : 'SYNTH';
const FAM_ORDER = ['TRX', 'EFM', 'PI', '808', 'BOHM', 'FM+', 'GND', 'SID', 'SWAV', 'DIGI', 'VOX'];
const isMD = f => ['TRX', 'EFM', 'PI', '808'].includes(f);
const M = machines.map(m => ({id: m.id, fam: m.family, role: m.role, short: SHORT[m.role] || m.role,
  cat: m.family === 'BOHM' ? 'KICK' : isMD(m.family) ? CAT_OF(m.role) : 'SYNTH', eng: isMD(m.family) ? m.family : 'M2K'}))
  .sort((a, b) => FAM_ORDER.indexOf(a.fam) - FAM_ORDER.indexOf(b.fam) || a.id - b.id);
const byId = id => M.find(m => m.id === id);
export const SORTS = {
  SOUND: {tabs: ['KICK', 'SNARE', 'TOM', 'HAT', 'CYMBAL', 'PERC', 'SYNTH'], key: m => m.cat},
  ENGINE: {tabs: ['TRX', 'EFM', 'PI', '808', 'M2K'], key: m => m.eng},
};
// one continuous strip, ordered tab by tab
const strip = sort => SORTS[sort].tabs.flatMap(tab => M.filter(m => SORTS[sort].key(m) === tab));

// ---- 7x7 sound icons (port as a const uint8_t[7] bitmap table; drawn at 1x in lists and 2x in the carousel) ----
const ICONS = {
  KICK:   ['.#####.', '#.....#', '#..#..#', '#.###.#', '#..#..#', '#.....#', '.#####.'],
  SNARE:  ['#.....#', '.#...#.', '..#.#..', '#######', '#.#.#.#', '#.#.#.#', '#######'],
  TOM:    ['.#####.', '#######', '#.....#', '#.....#', '.#####.', '..#.#..', '.#...#.'],
  HAT:    ['.#####.', '...#...', '.#####.', '...#...', '...#...', '...#...', '.#.#.#.'],
  CYMBAL: ['...#...', '.#####.', '#######', '...#...', '...#...', '...#...', '..###..'],
  PERC:   ['...###.', '..#####', '..#####', '...###.', '..#....', '.#.....', '#......'],
  SYNTH:  ['.......', '.##....', '#..#...', '#..#..#', '....#.#', '.....#.', '.......'],
};
export function icon(fb, x, y, cat, on = 1, s = 1) {
  ICONS[cat].forEach((row, r) => [...row].forEach((c, k) => { if (c === '#') rect(fb, x + k * s, y + r * s, s, s, on); }));
}

// ---- shared behaviour ----
const AUDITION_MS = 220;
function header(fb, st) { const m = byId(st.preview ?? st.assigned); drawTrackHeader(fb, {track: 3, family: m.fam, role: m.role, vol: 100, delay: 40, reverb: 90}); }
function audition(st, t, cur) { if (cur && t - st.moved >= AUDITION_MS) st.preview = cur.id; }
function toastDraw(fb, st, t) {
  const o = st.toast; if (!o) return; const a = idiv(t - o.t0, 33), total = 36; if (a > total) { st.toast = null; return; }
  const lift = a < 5 ? 5 - a : a > total - 5 ? 5 - (total - a) : 0, y = 55 + lift, w = textPWidth(o.msg) + 8, x = 128 - w;
  rect(fb, x - 1, y - 1, w + 1, 10, 0); rect(fb, x, y, w, 9, 1); textP(fb, x + 4, y + 2, o.msg, 0);
}
function commit(st, t, id) { const m = byId(id); st.assigned = id; st.preview = id; st.flash = t; st.toast = {msg: 'TRACK 03  ' + m.fam + ' ' + m.role, t0: t}; }
function revert(st, t) { st.preview = st.assigned; st.toast = {msg: 'NO CHANGE', t0: t}; }
const flashing = (st, t) => t - st.flash < 240 && (idiv(t - st.flash, 60) & 1) === 0;
function invertBox(fb, x, y, w, h) { for (let yy = y; yy < y + h; yy++) for (let xx = x; xx < x + w; xx++) if (xx >= 0 && xx < 128 && yy >= 0 && yy < 64) fb[(yy >> 3) * 128 + xx] ^= 1 << (yy & 7); }
const X0 = 20;

/** Tab row in the title bar (shared): lit bar, active tab is a black tab growing out of the page, strip scrolls to keep it in view.
 *  A small mode chip on the left says how the tabs are sorted (two notes = SOUND, chip = ENGINE). */
function tabRow(fb, st, tabs, active) {
  rect(fb, X0, 0, 108, 8, 1);
  const xs = []; let x = 0; tabs.forEach(c => { xs.push(x); x += textPWidth(c) + 7; });
  const view = 96, want = clamp(xs[active] + idiv(textPWidth(tabs[active]) + 6, 2) - idiv(view, 2), 0, Math.max(0, x - view));
  st.tabX = st.tabX ?? want; st.tabX += idiv(want - st.tabX, 3) || Math.sign(want - st.tabX);
  const left = X0 + 12;
  tabs.forEach((c, i) => { const tx = left + xs[i] - st.tabX + 3; if (tx - 3 < left || tx > 130) return;
    if (i === active) { rect(fb, tx - 3, 1, textPWidth(c) + 6, 7, 0); pixel(fb, tx - 3, 1, 1); pixel(fb, tx + textPWidth(c) + 2, 1, 1); }
    textP(fb, tx, 2, c, i === active ? 1 : 0); });
  // mode chip at the left edge (drawn last so the strip slides under it)
  rect(fb, X0, 0, 12, 8, 1); rect(fb, X0 + 11, 1, 1, 6, 0);
  if (st.sort === 'SOUND') { rect(fb, X0 + 3, 2, 1, 4, 0); rect(fb, X0 + 1, 5, 2, 2, 0); rect(fb, X0 + 4, 2, 2, 1, 0); rect(fb, X0 + 6, 2, 1, 4, 0); rect(fb, X0 + 4, 5, 2, 2, 0); }   // two beamed notes
  else { rect(fb, X0 + 2, 2, 7, 4, 0); rect(fb, X0 + 3, 3, 5, 2, 1); pixel(fb, X0 + 3, 1, 0); pixel(fb, X0 + 7, 1, 0); pixel(fb, X0 + 3, 6, 0); pixel(fb, X0 + 7, 6, 0); }  // chip with legs
}
function toggleSort(st, t, keep) {
  st.sort = st.sort === 'SOUND' ? 'ENGINE' : 'SOUND'; st.tabX = undefined;
  st.toast = {msg: 'SORT BY ' + st.sort, t0: t}; keep(st);
}

// ===== A: tabs + list =====
const tabsA = {id: 'pickA', name: 'Picker A: tabs',
  note: 'Tabs in the title row, one list below. SHIFT+YES switches the tabs between SOUND (KICK / SNARE / TOM / HAT / CYMBAL / PERC / SYNTH, so all kicks of every engine sit together) and ENGINE (TRX / EFM / PI / M2K). The chip at the left of the tab row shows the mode. Each row has its sound icon. Resting on a row auditions it (header follows), YES assigns, NO reverts.',
  hint: 'Left/right = tab, up/down or encoder = voice, SHIFT+YES (R) = sort by sound / engine, YES = assign, NO = revert',
  init() { return this.place({sort: 'SOUND', assigned: 16, preview: 16, moved: 0, flash: -9999, first: 0}); },
  list(st) { const S = SORTS[st.sort]; return M.filter(m => S.key(m) === S.tabs[st.tab]); },
  place(st) { const S = SORTS[st.sort], a = byId(st.assigned); st.tab = S.tabs.indexOf(S.key(a)); st.cur = this.list(st).findIndex(m => m.id === a.id); st.first = 0; return st; },
  input(st, ev, t) {
    const L = this.list(st), n = SORTS[st.sort].tabs.length;
    if (ev === 'left' || ev === 'right') { st.tab = (st.tab + (ev === 'right' ? 1 : n - 1)) % n; const L2 = this.list(st); st.cur = Math.max(0, L2.findIndex(m => m.id === st.assigned)); st.first = 0; st.moved = t; }
    else if (ev === 'up' || ev === 'enc-') { st.cur = clamp(st.cur - 1, 0, L.length - 1); st.moved = t; }
    else if (ev === 'down' || ev === 'enc+') { st.cur = clamp(st.cur + 1, 0, L.length - 1); st.moved = t; }
    else if (ev === 'rand') toggleSort(st, t, s => this.place(s));
    else if (YES(ev)) commit(st, t, L[st.cur].id); else if (ev === 'back') revert(st, t);
  },
  draw(fb, st, t) {
    const L = this.list(st), cur = L[st.cur]; audition(st, t, cur); header(fb, st);
    tabRow(fb, st, SORTS[st.sort].tabs, st.tab);
    st.first = clamp(st.first, st.cur - 4, st.cur); st.first = clamp(st.first, 0, Math.max(0, L.length - 5));
    for (let r = 0; r < 5; r++) { const i = st.first + r; if (i >= L.length) break; const m = L[i], y = 10 + r * 11, on = i === st.cur, ink = on ? 0 : 1;
      if (on) rrect(fb, X0, y, 101, 9, 1);
      icon(fb, X0 + 2, y + 1, m.cat, ink);
      // SOUND mode: engine first (that is what differs between rows); ENGINE mode: the voice name
      const a = st.sort === 'SOUND' ? m.fam : m.short, b = st.sort === 'SOUND' ? m.short : '';
      textP(fb, X0 + 12, y + 2, a, ink); if (b) textP(fb, X0 + 12 + Math.max(19, textPWidth(a) + 5), y + 2, b, ink);
      if (st.sort === 'ENGINE' && m.eng === 'M2K') { const f = m.fam; textP(fb, X0 + 90 - textPWidth(f), y + 2, f, ink); }
      if (m.id === st.assigned) rect(fb, X0 + 95, y + 3, 3, 3, ink);
    }
    if (L.length > 5) scrollbar(fb, 123, 10, 53, L.length, st.cur, 5);
    if (flashing(st, t) && cur.id === st.assigned) invertBox(fb, X0, 10 + (st.cur - st.first) * 11, 101, 9);
  }};

// ===== C: carousel =====
const carC = {id: 'pickC', name: 'Picker C: carousel',
  note: 'One machine big in the middle (sound icon, name), neighbours small at the sides; the strip slides. The encoder runs through every voice in one continuous strip and the active tab follows when you cross into the next group (a dotted line marks the border). Left/right jumps a whole tab. SHIFT+YES switches the tabs between SOUND and ENGINE. A frame marks the voice on the track.',
  hint: 'Encoder (wheel or [ ]) or up/down = voice, left/right = jump tab, SHIFT+YES (R) = sort by sound / engine, YES = assign, NO = revert',
  init() { return this.place({sort: 'SOUND', assigned: 16, preview: 16, moved: 0, flash: -9999}); },
  place(st) { st.cur = strip(st.sort).findIndex(m => m.id === st.assigned); st.pos = st.cur * 44; return st; },
  input(st, ev, t) {
    const L = strip(st.sort), S = SORTS[st.sort];
    if (ev === 'enc-' || ev === 'up') { st.cur = clamp(st.cur - 1, 0, L.length - 1); st.moved = t; }
    else if (ev === 'enc+' || ev === 'down') { st.cur = clamp(st.cur + 1, 0, L.length - 1); st.moved = t; }
    else if (ev === 'left' || ev === 'right') {
      const tab = S.tabs.indexOf(S.key(L[st.cur])), nt = clamp(tab + (ev === 'right' ? 1 : -1), 0, S.tabs.length - 1);
      const inTab = L.map((m, i) => [m, i]).filter(([m]) => S.key(m) === S.tabs[nt]), hit = inTab.find(([m]) => m.id === st.assigned);
      st.cur = (hit || inTab[0])[1]; st.moved = t;
    }
    else if (ev === 'rand') toggleSort(st, t, s => this.place(s));
    else if (YES(ev)) commit(st, t, L[st.cur].id); else if (ev === 'back') revert(st, t);
  },
  draw(fb, st, t) {
    const L = strip(st.sort), S = SORTS[st.sort], cur = L[st.cur]; audition(st, t, cur); header(fb, st);
    const tab = S.tabs.indexOf(S.key(cur)); tabRow(fb, st, S.tabs, tab);
    const P = 44, want = st.cur * P; st.pos += idiv(want - st.pos, 3) || Math.sign(want - st.pos);
    const cx = 74;
    for (let i = Math.max(0, st.cur - 2); i < Math.min(L.length, st.cur + 3); i++) {
      const x = cx + i * P - st.pos, d = Math.abs(x - cx), m = L[i]; if (x < X0 - 12 || x > 140) continue;
      if (d < 14) {          // centre: 2x icon, then the role big
        icon(fb, x - 7, 11, m.cat, 1, 2);
        const s = m.role.slice(0, 4), sc = s.length > 2 ? 2 : 3, w = s.length * 5 * sc - sc;
        bigText(fb, x - idiv(w, 2), sc === 3 ? 28 : 30, s, sc, 1);
        if (m.id === st.assigned) rframe(fb, x - 23, 9, 46, 36, 1);
      } else {               // neighbours: 1x icon + role
        icon(fb, x - 3, 22, m.cat, 1); centerP(fb, x, 32, m.role, 1);
        if (m.id === st.assigned) rframe(fb, x - 9, 19, 18, 21, 1);
      }
      // dotted divider where the strip crosses into the next tab
      if (i + 1 < L.length && S.key(L[i + 1]) !== S.key(m)) { const bx = x + idiv(P, 2); if (bx > X0 && bx < 128) for (let yy = 12; yy < 44; yy += 2) pixel(fb, bx, yy, 1); }
    }
    rect(fb, 18, 9, 2, 40, 0);   // keep the header column clean
    const name = cur.fam + ' ' + cur.short;
    centerP(fb, cx, 48, name, 1);
    // dots: position inside the current tab
    const inTab = L.filter(m => S.key(m) === S.tabs[tab]), k = inTab.indexOf(cur), n = inTab.length, dx = Math.min(6, idiv(96, Math.max(1, n))), x0 = cx - idiv((n - 1) * dx, 2);
    for (let i = 0; i < n; i++) { if (i === k) rect(fb, x0 + i * dx - 1, 56, 3, 3, 1); else pixel(fb, x0 + i * dx, 57, 1); if (inTab[i].id === st.assigned && i !== k) { pixel(fb, x0 + i * dx, 55, 1); pixel(fb, x0 + i * dx, 59, 1); } }
    if (flashing(st, t)) invertBox(fb, cx - 23, 9, 46, 36);
  }};

// Which picker the instrument uses: SETTINGS > SYSTEM > PICKER (TABS / CAROUSEL). Remembered in this browser.
export const PICKER_STYLES = ['TABS', 'CAROUSEL'];
export const prefs = {picker: 0};
try { prefs.picker = clamp(+(localStorage.getItem('oled.picker') ?? 0), 0, 1); } catch {}
export function setPicker(v) { prefs.picker = v; try { localStorage.setItem('oled.picker', v); } catch {} }
const styles = [tabsA, carC];
/** The picker as the instrument shows it: the interaction runs on the prototypes above, the pixels come from the firmware's
 *  state-driven renderer (lib/ui.js drawPicker = display/ui.h picker_view), so what you see here is what the panel draws.
 *  Like the firmware there is no audition: the header shows the track's machine until YES assigns. */
const curId = st => (st.style ? strip(st.inner.sort)[st.inner.cur] : tabsA.list(st.inner)[st.inner.cur])?.id ?? st.inner.assigned;
export const machinePicker = {id: 'machinePicker', name: 'Machine picker',
  note: 'The machine picker as the firmware draws it (same renderer as the emulator). Its style (TABS or CAROUSEL) is set in SETTINGS > SYSTEM > PICKER. TABS: tabs in the title row, one list below. CAROUSEL: one machine big in the middle, the encoder runs through every voice and the tab follows. Both: SHIFT+YES sorts the tabs by SOUND or ENGINE, YES assigns (flash + toast), NO leaves.',
  hint: 'TABS: left/right = tab, up/down/encoder = voice. CAROUSEL: encoder or up/down = voice, left/right = jump tab. SHIFT+YES (R) = sort, YES = assign, NO = leave',
  init() { const p = styles[prefs.picker]; return {style: prefs.picker, inner: p.init.call(p), prevId: 16, movedAt: -1e9, flashAt: -1e9, toastId: 0, toastAt: -1e9}; },
  input(st, ev, t) {
    const p = styles[st.style], before = curId(st), sort = st.inner.sort;
    p.input.call(p, st.inner, ev, t);
    const after = curId(st);
    if (after !== before && sort === st.inner.sort) { st.prevId = before; st.movedAt = t; }
    if (sort !== st.inner.sort) { st.toastId = st.inner.sort === 'SOUND' ? 11 : 12; st.toastAt = t; st.movedAt = -1e9; }
    if (ev === 'push' || ev === 'yes') { st.flashAt = t; st.toastId = 10; st.toastAt = t; }
  },
  draw(fb, st, t) {
    if (st.style !== prefs.picker) { const old = st.inner, p = styles[prefs.picker]; st.style = prefs.picker; st.inner = p.init.call(p); st.inner.assigned = st.inner.preview = old.assigned; st.inner.sort = old.sort; p === carC ? carC.place(st.inner) : tabsA.place.call(tabsA, st.inner); }
    const age10 = at => { const a = idiv(t - at, 10); return a < 0 || a >= 255 ? 255 : a; }, toastAge = Math.min(65535, Math.max(0, t - st.toastAt));
    const s = new Uint8Array(133);
    s.set([6, 1, 3, st.inner.assigned, 1]); s[36] = 100; s[37] = 40; s[38] = 90; s[39] = 3; s[40] = 2;
    s[41] = st.style | (st.inner.sort === 'ENGINE' ? 2 : 0); s[42] = curId(st); s[43] = st.prevId; s[44] = age10(st.movedAt); s[91] = age10(st.flashAt);
    s[99] = st.toastId; s[100] = toastAge & 255; s[101] = toastAge >> 8;
    fb.fill(0); drawPicker(fb, s);
  }};
export const pickers = [machinePicker];

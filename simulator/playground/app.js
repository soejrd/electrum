import {createFb, toCArray} from './lib/fb.js';
import {paint} from './lib/oled.js';
import {renderState, packState, V, LAYOUTS} from './lib/screens.js';
import {machines} from './lib/metadata.js';
import {allVariants, variants} from './lib/variants.js';
import {TWEENS, TWEEN_NAMES, DRIVERS} from './lib/anim.js';
import {patterns as basePatterns} from './lib/patterns.js';
import {settingsMenu, bootAnim} from './lib/system.js';
import {pickers} from './lib/picker.js';
const patterns = [...pickers, settingsMenu, bootAnim, ...basePatterns];
import {makeLfoScreen, lfoVariants} from './lib/lfo.js';
import {mountPages, overlayPage} from './pages-tab.js';
import {pageLabVariants} from './lib/pagedials.js';
{
const $ = (h) => { const t = document.createElement('template'); t.innerHTML = h.trim(); return t.content.firstChild; };
const root = document.getElementById('root');
const look = {scale: 5, grid: true, tint: 'amber', glow: false};
const VIEWS = ['SOURCE','TRIGGER','PICKER','FILTER','RESONATOR','AMP','FX','LFO 1','LFO 2','MIXER 1','MIXER 2','MASTER','COMPRESSOR','DELAY','REVERB'];
const fit = () => Math.max(2, Math.min(look.scale, Math.floor((Math.min(innerWidth, 900) - 90) / 128)));
const copyC = (fb, btn) => { navigator.clipboard?.writeText(toCArray(fb)).then(() => { btn.textContent = 'Copied'; setTimeout(() => btn.textContent = 'Copy frame as C array', 1200); }, () => btn.textContent = 'Clipboard blocked'); };
function lookCard() {
  const c = $(`<div class="card"><h2>Display look (cosmetic only)</h2><div class="row">
    <select id="tint"><option>white</option><option>blue</option><option>amber</option><option>green</option></select>
    <select id="scale"><option>3</option><option>4</option><option selected>5</option><option>6</option><option>7</option></select>
    <button id="grid" class="on">Pixel grid</button><button id="glow">Glow</button></div></div>`);
  c.querySelector('#tint').value = look.tint; c.querySelector('#tint').onchange = e => look.tint = e.target.value; c.querySelector('#scale').onchange = e => look.scale = +e.target.value;
  c.querySelector('#grid').onclick = e => e.target.classList.toggle('on', look.grid = !look.grid);
  c.querySelector('#glow').onclick = e => e.target.classList.toggle('on', look.glow = !look.glow); return c;
}
const sl = (label, min, max, val, on) => { const l = $(`<label><span>${label}</span><input type="range" min="${min}" max="${max}" value="${val}"><b class="val">${val}</b></label>`);
  const i = l.querySelector('input'), o = l.querySelector('b'); i.oninput = () => { o.textContent = i.value; on(+i.value); }; l.set = v => { i.value = v; o.textContent = v; }; return l; };

// ---------- Screens: existing firmware screens, live ----------
function mountScreens() {
  const st = {v: 6, connected: true, track: 3, machineId: 32, playing: true, selectedParameter: 255, selectedValue: 64, editStep: 255, locksEnabled: true, lockMask: 0, bpmTenths: 1200,
    effective: [64, 92, 40, 100, 20, 127, 64, 10], levels: [100, 60, 30], loopBar: 3, viewId: V.FILTER, patternName: 'DEMO', filterHz: [200, 8000], pickerFolder: 0, pickerFamily: 1, pickerCursor: 2, pickerColumn: 2, windowId: 0, muteMask: 0x0a0a, pendingMuteMask: 0};
  const canvas = document.createElement('canvas'), copy = $('<button class="copy">Copy frame as C array</button>');
  root.append($('<div class="stage"></div>'), $('<div class="col"></div>')); const stage = root.children[0], col = root.children[1]; stage.append(canvas, copy);
  const view = $(`<select>${VIEWS.map((n, i) => `<option value="${i}">${n}</option>`).join('')}</select>`); view.value = st.viewId; view.onchange = () => st.viewId = +view.value;
  const mach = $(`<select>${machines.map(m => `<option value="${m.id}">${m.family}-${m.role}</option>`).join('')}</select>`); mach.onchange = () => st.machineId = +mach.value;
  const sel = $(`<select><option value="255">none</option>${[...Array(8)].map((_, i) => `<option>${i}</option>`).join('')}</select>`); sel.onchange = () => st.selectedParameter = +sel.value;
  const layout = 'v2long', lfoScreen = makeLfoScreen();   // locked: header v2 + 5-letter labels
  const win = $('<select><option value="0">no window</option><option value="1">MUTE</option><option value="2">STORAGE menu</option><option value="3">NOTICE</option></select>'); win.onchange = () => { st.windowId = +win.value; st.pendingMuteMask = st.windowId === 2 ? 0 : st.windowId === 3 ? 1 : 3; };
  col.append($('<div class="card"><h2>Screen</h2></div>')); const c1 = col.lastChild; const r = $('<div class="row"></div>'); r.append(view, mach, sel, win); c1.append(r);
  const play = $('<button class="on">Playing</button>'); play.onclick = () => play.classList.toggle('on', st.playing = !st.playing);
  const lock = $('<button>Locks on</button>'); lock.onclick = () => { st.lockMask = st.lockMask ? 0 : 255; lock.classList.toggle('on', !!st.lockMask); };
  const sweep = $('<button>Sweep all</button>'); let sweeping = false; sweep.onclick = () => sweep.classList.toggle('on', sweeping = !sweeping);
  r.append(play, lock, sweep);
  const vals = $('<div class="card"><h2>Effective values A–H (selected parameter shows the edit value)</h2><div class="sliders"></div></div>'); const sg = vals.querySelector('.sliders'), sls = [];
  for (let i = 0; i < 8; i++) { const s = sl('ABCDEFGH'[i], 0, 127, st.effective[i], v => { st.effective[i] = v; if (st.selectedParameter === i) st.selectedValue = v; }); sls.push(s); sg.append(s); }
  col.append(vals, lookCard());
  return {frame(t) {
    if (sweeping) { const p = (t / 25 | 0) % 254, v = p < 128 ? p : 254 - p; st.effective = st.effective.map(() => v); sls.forEach(s => s.set(v)); if (st.selectedParameter !== 255) st.selectedValue = v; }
    else if (st.selectedParameter !== 255) st.selectedValue = st.effective[st.selectedParameter];
    const fb = renderState(packState(st), undefined, layout);
    overlayPage(fb, st, t);
    if (st.viewId === V.LFO1 || st.viewId === V.LFO2) lfoScreen(fb, st, t, (machines.find(m => m.id === st.machineId) || machines[0]).labels);
    paint(canvas, fb, {...look, scale: fit()}); copy.onclick = () => copyC(fb, copy); }};
}

// ---------- Dial lab ----------
// One tile per distinct look: later variants that draw exactly like an earlier one (same pixels at several values) are dropped.
const lookOf = v => [0, 30, 64, 100, 127].map(val => { const f = createFb(); v.draw(f, 0, 0, val, {t: 0, vals: Array(8).fill(val)}); return f.slice(0, 200).join(','); }).join('|');
const labVariants = (() => { const seen = new Set(); return [...allVariants, ...lfoVariants, ...pageLabVariants].filter(v => { const k = lookOf(v); return seen.has(k) ? false : (seen.add(k), true); }); })();
function mountDials() {
  const s = {value: 64, driver: 'manual', tween: 'ease', slot: 0, assigned: [], editing: false};
  for (let i = 0; i < 8; i++) s.assigned[i] = variants[i % variants.length];
  const bg = {v: 6, connected: true, track: 1, machineId: 32, viewId: V.SOURCE, levels: [255, 255, 255], playing: false};
  root.append($('<div class="stage"></div>'), $('<div class="col"></div>')); const stage = root.children[0], col = root.children[1];
  const canvas = document.createElement('canvas'); stage.append(canvas, $('<p class="hint">Eight slots on a real SOURCE page. Click a tile below to put that control in the chosen slot.</p>'));
  const slots = $(`<select>${[...Array(8)].map((_, i) => `<option value="${i}">slot ${'ABCDEFGH'[i]}</option>`).join('')}</select>`); slots.onchange = () => s.slot = +slots.value;
  const tw = $(`<select>${TWEEN_NAMES.map(n => `<option>${n}</option>`).join('')}</select>`); tw.value = s.tween; tw.onchange = () => { s.tween = tw.value; tweens = mk(); };
  const dr = $(`<select><option>manual</option>${Object.keys(DRIVERS).map(n => `<option>${n}</option>`).join('')}</select>`); dr.onchange = () => s.driver = dr.value;
  const ed = $('<button>Editing flash</button>'); ed.onclick = () => ed.classList.toggle('on', s.editing = !s.editing);
  const val = sl('value', 0, 127, 64, v => s.value = v);
  const ctl = $('<div class="card"><h2>Drive</h2></div>'); const r = $('<div class="row"></div>'); r.append(slots, dr, tw, ed); ctl.append(r, val);
  col.append(ctl, lookCard(), $('<div class="card"><h2>Notes</h2><p class="hint">Tweens are integer-only (snap / linear / ease / spring) so the same smoothing can run in the firmware frame loop. Animated variants use the frame time <code>t</code> in ms; in firmware pass a frame counter.</p></div>'));
  const cat = $('<div class="catalog"></div>'); root.append(cat); const mini = [];
  const mk = () => labVariants.map(() => TWEENS[s.tween]()); let tweens = mk(), slotTw = [...Array(8)].map(() => TWEENS[s.tween]()); const prev = new Map();
  labVariants.forEach((v, i) => { const t = $(`<div class="tile ${v.firmware ? 'fw' : ''}"><canvas width="144" height="114"></canvas><b>${v.name}</b></div>`);
    t.onclick = () => { s.assigned[s.slot] = v; }; cat.append(t); mini.push(t); });
  return {frame(t) {
    if (s.driver !== 'manual') { s.value = DRIVERS[s.driver](t); val.set(s.value); }
    const fb = renderState(packState({...bg, selectedParameter: 255, effective: Array(8).fill(s.value)}), undefined, 'v2long');
    // overwrite the 8 knob tiles with the chosen variants
    const sc = createFb();
    slotTw.forEach((tw2, i) => { const cx = LAYOUTS.v2.x0 + 12 + (i % 4) * LAYOUTS.v2.pitch, cy = i < 4 ? 20 : 48; for (let y = cy - 10; y <= cy + 10; y++) for (let x = cx - 13; x <= cx + 13; x++) if (x >= 19 && y >= 8) fb[(y >> 3) * 128 + x] &= ~(1 << (y & 7)); });
    slotTw.forEach((tw2, i) => { const cx = LAYOUTS.v2.x0 + 12 + (i % 4) * LAYOUTS.v2.pitch, cy = i < 4 ? 20 : 48, v = tw2.step(s.value), p = prev.get(i) ?? v; prev.set(i, v);
      s.assigned[i].draw(fb, cx - 12, cy - 9, v, {t, prev: p, editing: s.editing && i === s.slot}); });
    paint(canvas, fb, {...look, scale: fit()});
    labVariants.forEach((v, i) => { const c = mini[i].querySelector('canvas'), f = createFb(); const val2 = tweens[i].step(s.value); v.draw(f, 0, 0, val2, {t, prev: val2, editing: s.editing}); mini[i].classList.toggle('sel', s.assigned[s.slot] === v);
      const g = c.getContext('2d'); g.fillStyle = '#000'; g.fillRect(0, 0, 144, 114); g.fillStyle = '#e8f4ff'; for (let y = 0; y < 19; y++) for (let x = 0; x < 24; x++) if ((f[(y >> 3) * 128 + x] >> (y & 7)) & 1) g.fillRect(x * 6, y * 6, 5, 5); });
  }};
}

// ---------- Menus & overlays ----------
function mountUi() {
  let cur = patterns[0], st = cur.init(); const canvas = document.createElement('canvas'), keys = ['left', 'right', 'up', 'down', 'push', 'back'];
  root.append($('<div class="stage"></div>'), $('<div class="col"></div>')); const stage = root.children[0], col = root.children[1];
  const hint = $('<p class="hint"></p>'); stage.append(canvas, hint);
  const pad = $('<div class="pad"><span></span><button data-k="up">▲</button><span></span><button data-k="left">◀</button><button data-k="push">●</button><button data-k="right">▶</button><button data-k="back">✕</button><button data-k="down">▼</button><button data-k="yes">✓</button><button data-k="enc-">enc −</button><button data-k="enc+">enc +</button><button data-k="rand">shift+✓</button></div>');
  let now = 0; pad.onclick = e => { const k = e.target.dataset?.k; if (k) cur.input(st, k, now); };
  const list = $('<div class="card"><h2>Pattern</h2><div class="row"></div></div>'), pr = list.querySelector('.row');
  patterns.forEach(p => { const b = $(`<button>${p.name}</button>`); b.onclick = () => { cur = p; st = p.init(); [...pr.children].forEach(x => x.classList.toggle('on', x === b)); hint.textContent = p.note + ' — ' + p.hint; }; pr.append(b); if (p === cur) b.click(); });
  col.append(list, $('<div class="card"><h2>Controller</h2></div>'), lookCard()); col.children[1].append(pad);
  const map = {ArrowLeft: 'left', ArrowRight: 'right', ArrowUp: 'up', ArrowDown: 'down', Enter: 'push', Escape: 'back', '[': 'enc-', ']': 'enc+', KeyY: 'yes', y: 'yes', r: 'rand'};
  addEventListener('keydown', function h(e) { if (!root.contains(canvas)) return removeEventListener('keydown', h); if (map[e.key] && !e.target.matches('select,input')) { e.preventDefault(); cur.input(st, map[e.key], now); } });
  canvas.addEventListener('wheel', e => { e.preventDefault(); cur.input(st, e.deltaY < 0 ? 'enc+' : 'enc-', now); }, {passive: false});
  canvas.addEventListener('click', e => { const r = canvas.getBoundingClientRect(); cur.click?.(st, Math.floor((e.clientX - r.left) * 128 / r.width), Math.floor((e.clientY - r.top) * 64 / r.height)); });
  const bgState = {v: 6, connected: true, track: 3, machineId: 32, playing: true, effective: [64, 92, 40, 100, 20, 127, 64, 10], levels: [100, 60, 30], loopBar: 3, viewId: V.FILTER, selectedParameter: 255};
  const A = renderState(packState(bgState), undefined, 'v2long').slice(), B = renderState(packState({...bgState, viewId: V.AMP, effective: [10, 120, 90, 1, 70, 5, 64, 127]}), undefined, 'v2long').slice();
  return {frame(t) { now = t; const fb = createFb(); cur.draw(fb, st, t, () => A, () => B); paint(canvas, fb, {...look, scale: fit()}); }};
}

const tabs = {screens: mountScreens, pages: () => mountPages(root, {$, sl, lookCard, look, fit}), dials: mountDials, ui: mountUi}; let mod = null;
function route() { root.style.gridTemplateColumns = ''; const k = tabs[location.hash.slice(1)] ? location.hash.slice(1) : 'screens'; root.replaceChildren();
  document.querySelectorAll('#tabs a').forEach(a => a.classList.toggle('on', a.hash === '#' + k)); mod = tabs[k](); }
addEventListener('hashchange', route); route();
const loop = t => { mod.frame(t); requestAnimationFrame(loop); }; requestAnimationFrame(loop);
}

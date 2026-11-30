// "Page dials" tab: compare FILTER / RESONATOR / AMP dial variants on the real page. Choices persist in localStorage and the
// Screens tab draws the same choices, so whatever is picked here is what the page looks like everywhere.
import {createFb, textP, textPWidth} from './lib/fb.js';
import {paint} from './lib/oled.js';
import {renderState, packState, V} from './lib/screens.js';
import {PAGES, defaultChoices, drawPageDials} from './lib/pagedials.js';
import {mountSeq} from './seq-tab.js';

const KEY = 'pagedials.choices';
export const choices = (() => { const c = defaultChoices();
  try { const saved = JSON.parse(localStorage.getItem(KEY) || '{}'); for (const p in c) Object.assign(c[p], saved[p] || {}); } catch {}
  return c; })();
const save = () => { try { localStorage.setItem(KEY, JSON.stringify(choices)); } catch {} };
export const PAGE_OF_VIEW = {[V.TRIGGER]: 'TRIG', [V.FILTER]: 'FILTER', [V.RESONATOR]: 'RESONATOR', [V.AMP]: 'AMP', [V.FX]: 'FX', [V.DELAY]: 'DELAY', [V.REVERB]: 'REVERB', [V.MASTER]: 'MASTER'};

// FX: the firmware still sends the old FX values (SRR, DRIVE, CURV, TYPE, SR.RT, DEL, REV). Map them onto the agreed
// layout (DRIVE, BIAS, TONE, TYPE / DEL, REV, SRR, BITS). BIAS, TONE and BITS don't exist in the firmware yet: shown at
// their neutral placeholder (64, 64, 0). Firmware TYPE SOFT/HARD/FOLD -> new type index 0/5/4. CURV and SR.RT have no slot.
const FX_FROM_FW = [6, 0, -1, 3, -1, 4, 5];   // firmware index -> new slot
const fxValues = v => [v[1], 64, 64, [0, 5, 4][v[3]] ?? 0, v[5], v[6], v[0], 0];

/** Screens tab hook: paint the chosen variants over a FILTER/RESONATOR/AMP/FX/DELAY/REVERB/MASTER frame. */
export function overlayPage(fb, st, t) {
  const page = PAGE_OF_VIEW[st.viewId]; if (!page) return;
  let vals = st.effective.map((v, i) => st.selectedParameter === i ? st.selectedValue : v), sel = st.selectedParameter;
  if (page === 'FX') { vals = fxValues(vals); sel = sel === 255 ? 255 : FX_FROM_FW[sel] ?? -1; if (sel < 0) sel = 255; }
  if (page === 'TRIG') { vals = [...vals.slice(0, 4), 0, 40, 64, 0]; if (sel > 3) sel = 255; }   // the firmware sends ROOT VEL LEN COND; RTRG RATE MICR GATE are new and shown neutral
  drawPageDials(fb, page, vals, choices, t, sel);
}

const LABEL = {ROOT: 'ROOT', VEL: 'VEL', LEN: 'LEN', COND: 'COND', RTRG: 'RTRG', RATE: 'RATE', MICR: 'MICR', GATE: 'GATE', BIAS: 'BIAS', DSND: 'DEL', RSND: 'REV', SRR: 'SRR', BITS: 'BITS', TUNE: 'TUNE', MIX: 'MIX', EXCT: 'EXCIT', DEC: 'DECAY', TYPE: 'TYPE', TONE: 'TONE', STRC: 'STRCT', POS: 'POS', ATK: 'ATK', DLY: 'DELAY', DRV: 'DRIVE', BASE: 'BASE', WDTH: 'WIDTH', RES: 'RESO', ENV: 'ENV', CURV: 'CURVE', AMF: 'AMF', AMD: 'AMD', PAN: 'PAN', VOL: 'VOL'};
const START = {RESONATOR: [72, 90, 70, 80, 1, 100, 40, 30], FILTER: [20, 90, 50, 80, 40, 60, 90, 90], AMP: [10, 80, 64, 1, 40, 64, 64, 110], FX: [70, 64, 64, 1, 30, 50, 0, 0], TRIG: [60, 100, 40, 0, 20, 40, 64, 0]};
const ENUM = {RESONATOR: 4, AMP: 3, FX: 3, TRIG: 7};
const VIEW = {RESONATOR: V.RESONATOR, FILTER: V.FILTER, AMP: V.AMP, FX: V.FX, TRIG: V.TRIGGER};

// Pages whose dials are decided (committed) leave this tab; the Screens tab keeps drawing their chosen variants.
const DONE = new Set(['RESONATOR', 'FILTER', 'AMP', 'DELAY', 'REVERB', 'MASTER', 'TRIG']);
const OPEN = Object.keys(PAGES).filter(k => !DONE.has(k));

export function mountPages(root, {$, sl, lookCard, look, fit}) {
  if (!OPEN.length) { root.append($('<div class="card"><h2>Page dials</h2><p class="hint">No page in progress. FILTER, RESONATOR and AMP are decided; their dials show on the Screens tab. The next page to design appears here.</p></div>')); return {frame() {}}; }
  let page = 'SEQ', selected = 255, sweeping = false;
  const vals = Object.fromEntries(Object.entries(START).map(([k, a]) => [k, [...a]]));
  root.append($('<div class="stage"></div>'), $('<div class="col"></div>'));
  const stage = root.children[0], col = root.children[1], canvas = document.createElement('canvas');
  stage.append(canvas, $('<p class="hint">The page with the chosen variant per dial. Click a tile below (AMP: AMF slider = Hz range, hold Shift = snap to tempo tags) to use it; the Screens tab shows the same choice. Dials with one option are kept as they are.</p>'));

  const top = $('<div class="card"><h2>Page</h2></div>'), row = $('<div class="row"></div>');
  const pageOpts = `<option value="SEQ">Sequence</option>` + OPEN.map(k => [k, PAGES[k]]).map(([k, p]) => `<option value="${k}">${p.title}</option>`).join('');
  const pageS = $(`<select aria-label="Page">${pageOpts}</select>`); pageS.value = page;
  const switchers = [pageS], mkSwitch = () => { const q = $(`<select aria-label="Page">${pageOpts}</select>`); q.value = page; q.onchange = () => setPage(q.value); switchers.push(q); return q; };
  const seq = mountSeq({$, sl, lookCard, look, fit, switcher: mkSwitch}); root.append(seq.stage, seq.col);
  const show = (el, on) => el.style.display = on ? '' : 'none';
  function setPage(k) { page = k; selected = 255; switchers.forEach(q => q.value = k); const isSeq = k === 'SEQ';
    [stage, col, cat].forEach(e => show(e, !isSeq)); show(seq.stage, isSeq); show(seq.col, isSeq); if (!isSeq) build(); }
  const selS = $('<select aria-label="Selected parameter"></select>');
  const sweep = $('<button>Sweep all</button>'); sweep.onclick = () => sweep.classList.toggle('on', sweeping = !sweeping);
  const reset = $('<button>Reset choices</button>'); reset.onclick = () => { Object.assign(choices[page], defaultChoices()[page]); save(); build(); };
  row.append(pageS, selS, sweep, reset); top.append(row);
  const valCard = $('<div class="card"><h2>Values A–H</h2><div class="sliders"></div></div>'), grid = valCard.querySelector('.sliders');
  const picked = $('<div class="card"><h2>Chosen</h2><pre class="vals"></pre></div>');
  col.append(top, valCard, picked, lookCard());
  const cat = $('<div class="catalog"></div>'); root.append(cat);
  let tiles = [], sliders = [];

  function build() {
    const P = PAGES[page];
    selS.innerHTML = '<option value="255">nothing selected</option>' + P.order.map((k, i) => `<option value="${i}">${LABEL[k]}</option>`).join(''); selS.value = selected;
    grid.replaceChildren(); sliders = P.order.map((k, i) => { const s = sl(LABEL[k], 0, 127, vals[page][i], v => vals[page][i] = mapIn(page, i, v)); grid.append(s); return s; });
    cat.replaceChildren(); tiles = [];
    P.order.forEach((key, i) => { const list = P.dials[key]; if (list.length < 2) return;
      list.forEach(d => { const tw = (d.span || 1) * 27 - 3; const el = $(`<div class="tile"${d.span > 1 ? ' style="grid-column: span 2"' : ''}><canvas width="${tw * 6}" height="${26 * 6}"></canvas><b>${LABEL[key]} · ${d.name}</b><small>${d.note}</small></div>`);
        el.onclick = () => { choices[page][key] = d.id; save(); }; cat.append(el); tiles.push({el, key, i, d, tw}); }); });
  }
  pageS.onchange = () => setPage(pageS.value);
  selS.onchange = () => selected = +selS.value;
  setPage(page);

  const blit = (c, f, w, h) => { const g = c.getContext('2d'); g.fillStyle = '#000'; g.fillRect(0, 0, c.width, c.height); g.fillStyle = '#e8f4ff';
    for (let y = 0; y < h; y++) for (let x = 0; x < w; x++) if ((f[(y >> 3) * 128 + x] >> (y & 7)) & 1) g.fillRect(x * 6, y * 6, 5, 5); };
  return {frame(t) {
    if (page === 'SEQ') return seq.frame(t);
    const v = vals[page];
    if (sweeping) { const p = (t / 25 | 0) % 254, s = p < 128 ? p : 254 - p; v.forEach((_, i) => { if (ENUM[page] !== i) { v[i] = mapIn(page, i, s); sliders[i].set(s); } }); }
    const st = {v: 6, connected: true, track: 3, machineId: 32, playing: true, viewId: VIEW[page], levels: [100, 60, 30], loopBar: 3,
      effective: v, selectedParameter: selected, selectedValue: selected === 255 ? 0 : v[selected], filterHz: [200, 8000], ...ampHz(page, v, selected)};
    const fb = renderState(packState(st), undefined, 'v2long');
    drawPageDials(fb, page, v.map((q, i) => selected === i ? st.selectedValue : q), choices, t, selected);   // this tab always draws the page it edits (FX is not on the Screens tab yet)
    paint(canvas, fb, {...look, scale: fit()});
    for (const tl of tiles) {
      const f = createFb(); tl.d.draw(f, 0, 0, v[tl.i], {t, sel: false, vals: v});
      const lab = tl.d.label ? tl.d.label(v[tl.i]) : LABEL[tl.key];
      if (tl.d.span > 1) PAGES[page].order.slice(tl.i, tl.i + tl.d.span).forEach((k, n) => textPc(f, 12 + n * 27, 20, LABEL[k])); else textPc(f, 12, 20, lab);
      blit(tl.el.querySelector('canvas'), f, tl.tw, 26);
      tl.el.classList.toggle('sel', choices[page][tl.key] === tl.d.id);
    }
    picked.querySelector('pre').textContent = PAGES[page].order.map(k => `${LABEL[k]}: ${PAGES[page].dials[k].find(d => d.id === choices[page][k])?.name ?? '-'}`).join('\n');
  }};
}
const textPc = (f, cx, y, s) => textP(f, cx - (textPWidth(s) >> 1), y, s, 1, 1);
/** AMP: the selected-AMF label reads Hz / tempo division from the state (as the firmware sends it). */
function ampHz(page, v, sel) {
  if (page !== 'AMP' || sel !== 4) return {};
  const a = v[4]; if (a < 9) return {filterHz: [0, 2 << a]};
  const hz = 0.25 * Math.pow(12000, (a - 9) / 118);
  return {filterHz: [Math.floor(hz), 0], pickerFolder: Math.floor(hz * 10) % 10};
}

/** AMP AMF slider: plain = Hz range only (values 9..127, like turning the knob); hold Shift = snap to the tempo tags (values 0..8). */
let shiftDown = false;
addEventListener('keydown', e => { if (e.key === 'Shift') shiftDown = true; }); addEventListener('keyup', e => { if (e.key === 'Shift') shiftDown = false; });
function mapIn(page, i, s) {
  if (page !== 'AMP' || i !== 4) return s;
  if (!shiftDown) return 9 + Math.round(s * 118 / 127);
  let best = 0, bd = 1e9; for (let k = 0; k < 9; k++) { const q = (Math.log(Math.pow(2, k) / 0.25) / Math.log(12000) * 118) * 127 / 118; const d = Math.abs(s - q); if (d < bd) { bd = d; best = k; } }
  return best;
}

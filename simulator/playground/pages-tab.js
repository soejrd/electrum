// "Page dials" tab: compare FILTER / RESONATOR dial variants on the real page. Choices persist in localStorage and the
// Screens tab draws the same choices, so whatever is picked here is what the page looks like everywhere.
import {createFb, textP, textPWidth} from './lib/fb.js';
import {paint} from './lib/oled.js';
import {renderState, packState, V} from './lib/screens.js';
import {PAGES, defaultChoices, drawPageDials} from './lib/pagedials.js';

const KEY = 'pagedials.choices';
export const choices = (() => { const c = defaultChoices();
  try { const saved = JSON.parse(localStorage.getItem(KEY) || '{}'); for (const p in c) Object.assign(c[p], saved[p] || {}); } catch {}
  return c; })();
const save = () => { try { localStorage.setItem(KEY, JSON.stringify(choices)); } catch {} };
export const PAGE_OF_VIEW = {[V.FILTER]: 'FILTER', [V.RESONATOR]: 'RESONATOR'};

/** Screens tab hook: paint the chosen variants over a FILTER/RESONATOR frame. */
export function overlayPage(fb, st, t) {
  const page = PAGE_OF_VIEW[st.viewId]; if (!page) return;
  const vals = st.effective.map((v, i) => st.selectedParameter === i ? st.selectedValue : v);
  drawPageDials(fb, page, vals, choices, t, st.selectedParameter);
}

const LABEL = {TUNE: 'TUNE', MIX: 'MIX', EXCT: 'EXCIT', DEC: 'DECAY', TYPE: 'TYPE', TONE: 'TONE', STRC: 'STRCT', POS: 'POS', ATK: 'ATK', DLY: 'DELAY', DRV: 'DRIVE', BASE: 'BASE', WDTH: 'WIDTH', RES: 'RESO', ENV: 'ENV'};
const START = {RESONATOR: [72, 90, 70, 80, 1, 100, 40, 30], FILTER: [20, 90, 50, 80, 40, 60, 90, 90]};

export function mountPages(root, {$, sl, lookCard, look, fit}) {
  let page = 'RESONATOR', selected = 255, sweeping = false;
  const vals = {RESONATOR: [...START.RESONATOR], FILTER: [...START.FILTER]};
  root.append($('<div class="stage"></div>'), $('<div class="col"></div>'));
  const stage = root.children[0], col = root.children[1], canvas = document.createElement('canvas');
  stage.append(canvas, $('<p class="hint">The page with the chosen variant per dial. Click a tile below to use it; the Screens tab shows the same choice. Dials with one option are kept as they are.</p>'));

  const top = $('<div class="card"><h2>Page</h2></div>'), row = $('<div class="row"></div>');
  const pageS = $(`<select aria-label="Page">${Object.entries(PAGES).map(([k, p]) => `<option value="${k}">${p.title}</option>`).join('')}</select>`);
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
    grid.replaceChildren(); sliders = P.order.map((k, i) => { const s = sl(LABEL[k], 0, 127, vals[page][i], v => vals[page][i] = v); grid.append(s); return s; });
    cat.replaceChildren(); tiles = [];
    P.order.forEach((key, i) => { const list = P.dials[key]; if (list.length < 2) return;
      list.forEach(d => { const tw = (d.span || 1) * 27 - 3; const el = $(`<div class="tile"${d.span > 1 ? ' style="grid-column: span 2"' : ''}><canvas width="${tw * 6}" height="${26 * 6}"></canvas><b>${LABEL[key]} · ${d.name}</b><small>${d.note}</small></div>`);
        el.onclick = () => { choices[page][key] = d.id; save(); }; cat.append(el); tiles.push({el, key, i, d, tw}); }); });
  }
  pageS.onchange = () => { page = pageS.value; selected = 255; build(); };
  selS.onchange = () => selected = +selS.value;
  build();

  const blit = (c, f, w, h) => { const g = c.getContext('2d'); g.fillStyle = '#000'; g.fillRect(0, 0, c.width, c.height); g.fillStyle = '#e8f4ff';
    for (let y = 0; y < h; y++) for (let x = 0; x < w; x++) if ((f[(y >> 3) * 128 + x] >> (y & 7)) & 1) g.fillRect(x * 6, y * 6, 5, 5); };
  return {frame(t) {
    const v = vals[page];
    if (sweeping) { const p = (t / 25 | 0) % 254, s = p < 128 ? p : 254 - p; v.forEach((_, i) => { if (!(page === 'RESONATOR' && i === 4)) { v[i] = s; sliders[i].set(s); } }); }
    const st = {v: 6, connected: true, track: 3, machineId: 32, playing: true, viewId: page === 'FILTER' ? V.FILTER : V.RESONATOR, levels: [100, 60, 30], loopBar: 3,
      effective: v, selectedParameter: selected, selectedValue: selected === 255 ? 0 : v[selected], filterHz: [200, 8000]};
    const fb = renderState(packState(st), undefined, 'v2long');
    overlayPage(fb, st, t);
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

// "Final" reference: what the emulator shows. renderFinal(bytes) takes the same state bytes as source.c (87..106 = v6 extension, see
// display/source.h) and composes the chosen page dials, the LFO page, the SEQ page and the toast over the base v2long frame,
// exactly like compose_pages() in source.c. tools/parity.mjs diffs it against source.wasm byte for byte.
import {createFb, invert} from './fb.js';
import {renderBase} from './screens.js';
import {machines} from './metadata.js';
import {PAGES, defaultChoices, drawPageDials} from './pagedials.js';
import {drawLfoPage} from './lfo.js';
import {drawSeqPage} from './seqpage.js';
import {patterns} from './patterns.js';
import {drawMute, drawPicker, drawBoot, drawSettings, drawPresets, drawPatternWindow, toastOverlay, toastText} from './ui.js';

export const STATE_BYTES = 133;
const PAGE_OF_VIEW = {1: 'TRIG', 3: 'FILTER', 4: 'RESONATOR', 5: 'AMP', 6: 'FX', 13: 'DELAY', 14: 'REVERB', 11: 'MASTER'};
const LFO_ORDER = ['SPD', 'MULT', 'FADE', 'DEST', 'WAVE', 'SPH', 'MODE', 'DEP'];
const lfoIdx = (v, n) => v < n ? v : n - 1;   // firmware values are indices
const choices = defaultChoices();

export function renderFinal(bytes) {
  const s = new Uint8Array(STATE_BYTES); s.set(bytes.slice(0, STATE_BYTES));
  const view = s[0] >= 4 ? s[40] : (s[0] === 3 && s[39] === 1 ? 1 : 0);
  const v6 = s[0] === 6, composed = v6 && (PAGE_OF_VIEW[view] || view === 7 || view === 8);
  const stepWindow = fb => {   // ACCENT (window 4) / SLIDE (window 5): drawn by the Menus & overlays patterns
    const steps = Array.from({length: 16}, (_, i) => ((s[111] | (s[112] << 8)) >> i) & 1), own = Array.from({length: 16}, (_, i) => ((s[113] | (s[114] << 8)) >> i) & 1);
    const st = {kind: s[45] === 5 ? 'slide' : 'accent', cur: s[109] & 15, scope: s[107] ? 1 : 0, trk: Math.min(15, s[108]), amt: Math.min(15, s[110]), all: steps, T: Array(16).fill(steps), own,
      val: Array.from({length: 16}, (_, i) => s[117 + i] <= 127 ? s[117 + i] : -1), flash: (s[115] | (s[116] << 8)) < 1000 ? 1 : 0};
    patterns.find(p => p.id === (s[45] === 5 ? 'slide' : 'accent')).draw(fb, st, 0, () => fb.slice()); };
  // Lab designs (lib/ui.js): picker (view 2), BURST boot (16) and SETTINGS (17) own the whole screen.
  const windows = fb => {
    if (fb.result || !s[1] || s[0] < 4 || !s[45]) return fb;
    if ((s[45] === 4 || s[45] === 5) && v6) stepWindow(fb);
    else if (s[45] === 1) drawMute(fb, s[46] | (s[47] << 8), s[48] | (s[49] << 8), s[0] >= 6 ? s[107] & 1 : 0, s[0] >= 6 ? s[108] | (s[109] << 8) : 0);
    else if (s[45] === 6 && v6) drawPatternWindow(fb, s[107] & 1, s[108], s[109], s[110] & 7, s[111] | (s[112] << 8));
    else fb.result = -4;
    return fb;
  };
  if (s[1] && s[0] >= 2 && s[0] <= 6 && ((s[0] >= 4 && view === 2) || (v6 && (view === 16 || view === 17 || view === 18)))) {
    const fb = createFb();
    fb.result = view === 2 ? drawPicker(fb, s) : view === 16 ? (drawBoot(fb, s[92] | (s[93] << 8)), 0) : view === 17 ? drawSettings(fb, s) : drawPresets(fb, s);
    return windows(fb);
  }
  const base = s.slice(0, 87);
  if (view === 15 && v6) base[40] = 1;
  if (composed) base[9] = 0;
  const fb = renderBase(base, createFb(), 'v2long');
  const done = () => windows(fb);
  const machine = machines.find(m => m.id === s[3]);
  const ok = s[1] && machine && v6 && view !== 2 && view <= 15;
  if (!ok) return done();
  const t = s[87] | (s[88] << 8) | (s[89] << 16), toast = () => toastOverlay(fb, s);
  if (view === 15) {
    const mode = s[92] & 3, p = [[], [], [], []]; p[mode] = [0, 1, 2, 3].map(i => Math.min(127, s[102 + i]));
    const sizes = [6, 4, 3, 4, 3];
    const pick = s[95] & 1 ? {fi: Math.min(4, s[96]), li: Math.min(s[97], sizes[Math.min(4, s[96])] - 1), col: s[98] & 1} : null;
    drawSeqPage(fb, {mode, p, sel: s[93], live: s[94], pick, listHot: !!(s[95] & 2), toast: s[99] >= 1 && s[99] <= 26 ? toastText(s) : '', toastAge: s[100] | (s[101] << 8)});
    return done();
  }
  const page = PAGE_OF_VIEW[view];
  let tiles = 0;
  if (page) {
    let vals = [0, 1, 2, 3, 4, 5, 6, 7].map(i => s[6] === i ? s[5] : s[28 + i]), sel = s[6];
    tiles = PAGES[page].order.length;
    drawPageDials(fb, page, vals, choices, t, sel);
    s.page = page;
  } else if (view === 7 || view === 8) {
    const e = i => Math.min(127, s[6] === i ? s[5] : s[28 + i]);
    const v = {SPD: e(0), MULT: lfoIdx(e(1), 24), FADE: e(2), dest: lfoIdx(e(3), 41), wave: lfoIdx(e(4), 7), sph: e(5), MODE: lfoIdx(e(6), 5), DEP: e(7)};
    drawLfoPage(fb, {v, t, animate: true, selected: s[6] < 8 ? LFO_ORDER[s[6]] : null, machineLabels: machine.labels, destHot: !!(s[90] & 1), phaseHot: !!(s[90] & 2)});
    tiles = 8;
  }
  if (s[8] && tiles) for (let i = 0; i < 8; i++) if (s[9] & (1 << i)) {
    let tile = i;
    if (i >= tiles) tile = -1;
    if (tile >= 0) invert(fb, 20 + (tile % 4) * 27, tile < 4 ? 11 : 39, 24, 19);
  }
  toast();
  return done();
}

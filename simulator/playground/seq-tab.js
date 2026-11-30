// SEQ page bench (inside the "Page dials" tab). Drives lib/seqpage.js on a TRIGGER-frame backdrop. Every control move writes the
// selected track's steps only on YES; a double YES switches LIVE on (every move writes, with a new undo point per gesture) and off again. NO undoes the last write.
// The 16 LEDs under the display stand in for the step buttons, which already show steps and playhead on the real panel.
import {paint} from './lib/oled.js';
import {renderState, packState, V} from './lib/screens.js';
import {MODES, MODE_PARAMS, MODE_DEFAULTS, generate, drawSeqPage, PRESETS, presetIndex, folderStart, rawOfPreset, LIBRARY} from './lib/seqpage.js';

const START = Array.from({length: 16}, (_, j) => j % 4 === 0 ? 110 : 0);
const GESTURE_MS = 2000;   // controls idle this long = the next move starts a new gesture (new undo point, XFRM works on the new steps)

export function mountSeq({$, sl, lookCard, look, fit, switcher}) {
  const stage = $('<div class="stage"></div>'), col = $('<div class="col"></div>'), canvas = document.createElement('canvas');
  const leds = $('<div class="leds"></div>'), ledEls = Array.from({length: 16}, () => { const d = document.createElement('i'); leds.append(d); return d; });
  const style = document.createElement('style'); style.textContent = '.leds{display:grid;grid-template-columns:repeat(16,1fr);gap:4px;width:100%;max-width:640px}.leds i{height:14px;border-radius:3px;background:#2a2118;border:1px solid #3a2f22}.leds i.on{background:#ffb23f}.leds i.ph{outline:2px solid #fff;outline-offset:1px}';
  stage.append(canvas, style, leds, $('<p class="hint">SEQ page of the selected track (SHIFT+TRIGGER). Moving a control changes nothing until YES writes it; a double YES (two quick presses) turns LIVE on so every move writes, another double YES turns it off. NO undoes the last write. PRST: turn it for a quick two-column list, or push the encoder (button or Enter) to pick with the arrows (keys too): left/right switches column, up/down moves, YES (or Enter) confirms, NO (or Esc) leaves. The LEDs are the 16 step buttons; the OLED needs no strip.</p>'));
  const S = {mode: 0, p: MODE_DEFAULTS.map(a => [...a]), cur: [...START], anchor: [...START], undo: null, sel: 255, selAt: 0, lastEdit: -1e9, live: false, listAt: -1e9, lastYes: -1e9, pick: null, playing: true, toast: '', toastAt: 0};
  const toast = s => { S.toast = s; S.toastAt = performance.now(); };
  const write = () => { S.cur = generate(S.mode, S.p[S.mode], S.anchor); };
  const resetXfrm = () => { if (S.mode === 2) MODE_DEFAULTS[2].forEach((d, i) => { S.p[2][i] = d; sls[i]?.set(d); }); };
  const gesture = (keepIdx) => {   // start of a new gesture: undo point + the steps XFRM transforms; XFRM controls restart from neutral
    const now = performance.now(); if (now - S.lastEdit > GESTURE_MS) { S.anchor = [...S.cur]; S.undo = [...S.cur];
      if (S.mode === 2) { MODE_DEFAULTS[2].forEach((d, i) => { if (i !== keepIdx) { S.p[2][i] = d; sls[i]?.set(d); } }); } }
    S.lastEdit = now; };

  const modeRow = $('<div class="row"></div>'), modeBtns = MODES.map((m, i) => { const b = $(`<button>${m}</button>`); b.onclick = () => { S.pick = null; S.mode = i; S.anchor = [...S.cur]; S.sel = 0; S.selAt = performance.now(); sync(); }; modeRow.append(b); return b; });
  const sliders = $('<div class="sliders"></div>'); let sls = [];
  function sync() {
    modeBtns.forEach((b, i) => b.classList.toggle('on', i === S.mode));
    sliders.replaceChildren(); sls = [];
    MODE_PARAMS[S.mode].forEach(sp => { const s = sl(sp.l + ' ' + 'ABCDEFGH'[sp.slot], 0, 127, S.p[S.mode][sp.i], v => {
      S.p[S.mode][sp.i] = v; S.sel = sp.slot; S.selAt = performance.now(); if (sp.k === 'preset') S.listAt = performance.now(); if (S.live) { gesture(sp.i); write(); } }); sliders.append(s); sls[sp.i] = s; });
  }
  const act = $('<div class="card"><h2>Buttons</h2></div>'), r2 = $('<div class="row"></div>');
  const yes = $('<button>YES (double = live on/off)</button>'), no = $('<button>NO (undo)</button>'), clear = $('<button>Clear steps</button>'), play = $('<button class="on">Playing</button>');
  const pickOpen = () => { if (S.mode !== 3) return; const k = presetIndex(S.p[3][0]), fi = PRESETS[k].fi; S.pick = {fi, li: k - folderStart[fi], col: 1}; };
  const arrow = d => { const k = S.pick; if (!k) return; if (d === 'left') k.col = 0; else if (d === 'right') k.col = 1;
    else { const n = LIBRARY[k.fi].items.length, step = d === 'up' ? -1 : 1;
      if (k.col === 0) { k.fi = Math.max(0, Math.min(LIBRARY.length - 1, k.fi + step)); k.li = 0; } else k.li = Math.max(0, Math.min(n - 1, k.li + step)); } };
  const pickConfirm = () => { const k = S.pick, raw = rawOfPreset(folderStart[k.fi] + k.li); S.pick = null; S.p[3][0] = raw; sls[0]?.set(raw); if (S.live) { gesture(0); write(); } };
  yes.onclick = () => { if (S.pick) return pickConfirm(); const now = performance.now(), dbl = now - S.lastYes < 450; S.lastYes = dbl ? -1e9 : now;
    if (dbl) { S.live = !S.live; toast(S.live ? 'LIVE ON' : 'LIVE OFF'); yes.classList.toggle('on', S.live); if (!S.live) return; }
    S.anchor = [...S.cur]; S.undo = [...S.cur]; S.lastEdit = now; write(); if (!dbl) { resetXfrm(); toast('SEQ WRITTEN'); } };
  no.onclick = () => { if (S.pick) { S.pick = null; return; } if (S.undo) { S.cur = [...S.undo]; S.anchor = [...S.cur]; S.undo = null; toast('UNDONE'); } };
  clear.onclick = () => { S.undo = [...S.cur]; S.cur = Array(16).fill(0); S.anchor = [...S.cur]; toast('CLEARED'); };
  play.onclick = () => play.classList.toggle('on', S.playing = !S.playing);
  const nav = $('<div class="row"></div>');
  [['◀', 'left'], ['▲', 'up'], ['▼', 'down'], ['▶', 'right']].forEach(([g, d]) => { const b = $(`<button aria-label="${d}">${g}</button>`); b.onclick = () => arrow(d); nav.append(b); });
  const push = $('<button>Encoder push (open PRST list)</button>'); push.onclick = pickOpen; nav.append(push);
  const again = $('<button>Show toast</button>'); again.onclick = () => toast('SEQ WRITTEN');
  r2.append(yes, no, clear, play, again); act.append(r2, nav);
  addEventListener('keydown', e => { if (!stage.isConnected || e.target.matches('select,input')) return; const m = {ArrowLeft: 'left', ArrowRight: 'right', ArrowUp: 'up', ArrowDown: 'down'}[e.key];
    if (m && S.pick) { e.preventDefault(); arrow(m); } else if (e.key === 'Enter') { e.preventDefault(); S.pick ? pickConfirm() : pickOpen(); } else if (e.key === 'Escape') S.pick = null; });
  const vals = $('<div class="card"><h2>Mode controls (encoder letter after the name; A = mode)</h2></div>'); vals.append(sliders);
  col.append($('<div class="card"><h2>Page</h2></div>')); col.firstChild.append(switcher(), modeRow);
  col.append(vals, act, lookCard());
  sync();

  const bg = {v: 6, connected: true, track: 3, machineId: 32, playing: true, viewId: V.TRIGGER, levels: [100, 60, 30], loopBar: 3, effective: [60, 100, 40, 100, 0, 0, 0, 0], selectedParameter: 255, selectedValue: 0};
  return {stage, col, frame(t) {
    const now = performance.now();
    S.listHot = now - S.listAt < 1200;
    if (S.sel !== 255 && now - S.selAt > 2000) S.sel = 255;
    if (S.toast && now - S.toastAt > 1500) S.toast = '';
    const fb = renderState(packState(bg), undefined, 'v2long');
    S.toastAge = now - S.toastAt;
    drawSeqPage(fb, S);
    paint(canvas, fb, {...look, scale: fit()});
    const ph = S.playing ? ((t / 125) | 0) & 15 : -1;
    ledEls.forEach((d, j) => { d.className = (S.cur[j] ? 'on ' : '') + (j === ph ? 'ph' : ''); });
  }};
}

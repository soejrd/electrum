// Emulator display path without a browser: adapter packing (display/browser.js) -> C renderer (WASM) vs the JS reference (playground/lib/final.js),
// for the page dials, LFO hints and the dummy SEQ model. Run: node simulator/tests/display_pages.mjs   (page dials themselves: playground/tools/parity.mjs)
import fs from 'node:fs';
import assert from 'node:assert/strict';
import path from 'node:path';
import {fileURLToPath} from 'node:url';
const here = path.dirname(fileURLToPath(import.meta.url));
globalThis.fetch = async url => ({arrayBuffer: async () => fs.readFileSync(fileURLToPath(url))});
const {packState, renderBytes, STATE_BYTES} = await import('../display/browser.js');
const {SeqModel, StepWindow, MODE_PARAMS, TOAST} = await import('../display/seqmodel.js');
const {renderFinal} = await import('../playground/lib/final.js');
const base = {v: 6, connected: true, track: 3, machineId: 32, playing: true, levels: [100, 60, 30], loopBar: 3, selectedParameter: 255, selectedValue: 0, editStep: 255,
  locksEnabled: true, lockMask: 0, bpmTenths: 1200, base: Array(8).fill(64), stored: Array(8).fill(255), effective: [64, 92, 40, 100, 20, 127, 64, 10], patternName: 'DEMO'};
let n = 0;
const same = (label, st) => {
  const bytes = packState({...base, ...st}); assert.equal(bytes.length, STATE_BYTES);
  const a = renderBytes(bytes), b = renderFinal(bytes);
  assert.ok(a.every((v, i) => v === b[i]), `${label}: C renderer differs from the JS reference`); n++; return a;
};
// every view, with animation time and locks
for (let viewId = 0; viewId <= 14; viewId++) for (const timeMs of [0, 1234, 98765]) for (const sel of [255, 3, 4])
  same(`view ${viewId}`, {viewId, timeMs, selectedParameter: sel, selectedValue: 90, lockMask: sel === 255 ? 0 : 0x38, effective: [64, 92, 40, 100, 20, 127, 64, 10]});
// LFO enums are indices
for (const viewId of [7, 8]) for (const [dest, destHot] of [[0, 0], [12, 1], [38, 1], [39, 1], [40, 0]]) same('lfo', {viewId, destHot, phaseHot: 1, effective: [64, 5, 64, dest, 3, 70, 2, 90], selectedParameter: 3, selectedValue: dest});
// SEQ model: drive it like the encoders and buttons do and render every step of the way
const m = new SeqModel(); let now = 1000; const tick = ms => now += ms;
const shot = label => { const frame = same('seq ' + label, {viewId: 15, ...m.display(now), timeMs: now}); return frame; };
shot('open');
for (let i = 0; i < 6; i++) { m.encoder(1, 1, tick(50)); shot('hits'); }
m.yes(tick(100)); shot('written'); assert.equal(m.cur.filter(Boolean).length, 12);
m.yes(tick(100)); m.yes(tick(100)); assert.ok(m.live); shot('live on');
m.encoder(0, 1, tick(100)); m.encoder(0, 1, tick(100)); m.encoder(0, 1, tick(100)); assert.equal(m.mode, 3);
m.encoder(3, 1, tick(100)); shot('prst list');
m.push(3, tick(100)); shot('pick'); m.arrow('left'); m.arrow('down'); shot('pick folder'); m.arrow('right'); m.arrow('down'); shot('pick item'); m.yes(tick(100)); shot('picked');
m.no(tick(100)); shot('undone');
for (let mode = 0; mode < 4; mode++) { m.encoder(0, mode ? 1 : -9, tick(60)); for (const sp of MODE_PARAMS[m.mode]) { for (let i = 0; i < 12; i++) { m.encoder(sp.slot, i < 6 ? 1 : -1, tick(60)); shot(`mode ${m.mode} ${sp.l}`); } } }
tick(5000); shot('idle');
// ACCENT / SLIDE windows over a page
for (const kind of ['accent', 'slide']) { const w = new StepWindow(kind); let t = 0;
  same(kind + ' open', {viewId: 1, ...w.display(t)});
  w.toggle(5, t); w.data(1, t += 10); w.arrow('right'); w.arrow('up'); w.toggle(7, t); w.data(-1, t += 10); same(kind + ' track tab', {viewId: 3, ...w.display(t)});
  assert.equal(w.no(), false); same(kind + ' follows ALL', {viewId: 3, ...w.display(t + 1500)}); }
console.log(`display_pages: ${n} frames, C renderer == JS reference`);

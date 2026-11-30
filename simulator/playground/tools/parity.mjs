// Byte-for-byte parity: the JS "final" reference (lib/final.js: base v2long + page dials + LFO + SEQ + toast) vs the C renderer compiled to WASM.
//   node simulator/playground/tools/parity.mjs
import fs from 'node:fs';
import path from 'node:path';
import {fileURLToPath} from 'node:url';
import {packState} from '../lib/screens.js';
import {renderFinal, STATE_BYTES} from '../lib/final.js';
const here = path.dirname(fileURLToPath(import.meta.url));
const display = path.join(here, '../../display');
const {instance} = await WebAssembly.instantiate(fs.readFileSync(path.join(display, 'source.wasm')));
const api = instance.exports;
const wasm = bytes => { const i = new Uint8Array(api.memory.buffer, api.md_state_ptr(), STATE_BYTES); i.fill(0); i.set(bytes); api.md_render(); return new Uint8Array(api.memory.buffer, api.md_framebuffer_ptr(), 1024).slice(); };
const base = {v: 6, connected: true, track: 3, machineId: 32, playing: true, levels: [100, 60, 30], loopBar: 3};
const states = [];
const pack = (st, ext = {}) => { const b = new Uint8Array(STATE_BYTES); b.set(packState({...base, ...st})); for (const [k, v] of Object.entries(ext)) b[k] = v; return b; };
const time = t => ({87: t & 255, 88: (t >> 8) & 255, 89: (t >> 16) & 255});
// every view x value sweep x locks x selection, with a few frame times
for (let view = 0; view <= 14; view++) for (let value = 0; value < 128; value += 3) for (const lockMask of [0, 255]) for (const sel of [255, 0, 3, 4, 5, 7]) {
  const t = (value * 977 + view * 131) % 20000;
  states.push(pack({viewId: view, selectedParameter: sel, selectedValue: value, locksEnabled: true, lockMask, effective: Array(8).fill(value), filterHz: [1234, 4321], patternName: 'TEST'}, time(t)));
}
// mixed per-parameter values (AMP AMF + AMD, FX types, LFO enums, TRIG)
let seed = 7; const rnd = n => { seed = (Math.imul(seed, 1664525) + 1013904223) >>> 0; return (seed >>> 8) % n; };
for (let n = 0; n < 4000; n++) {
  const view = rnd(15), enumHeavy = rnd(2), eff = Array.from({length: 8}, () => enumHeavy ? rnd(40) : rnd(128));
  const sel = rnd(10) > 7 ? 255 : rnd(8);
  states.push(pack({viewId: view, machineId: [32, 17, 128, 22][rnd(4)], selectedParameter: sel, selectedValue: rnd(128), effective: eff, locksEnabled: !!rnd(2), lockMask: rnd(256), filterHz: [rnd(20000), rnd(100)]},
    {...time(rnd(3000000)), 90: rnd(4)}));
}
// toast over any view
for (let view = 0; view <= 15; view++) for (const id of [1, 2, 5, 6, 8, 9, 10]) for (const age of [0, 100, 700, 1450, 1499, 1500, 3000])
  states.push(pack({viewId: view === 15 ? 1 : view, effective: Array(8).fill(40)}, {99: id, 100: age & 255, 101: age >> 8, ...(view === 15 ? {} : {})}));
// SEQ page
for (let mode = 0; mode < 4; mode++) for (const sel of [255, 0, 1, 2, 3, 4, 5]) for (const live of [0, 1]) for (let k = 0; k < 8; k++) {
  const p = [rnd(128), rnd(128), rnd(128), rnd(128)]; if (k < 2) p.fill(k * 127);
  states.push(pack({viewId: 15}, {92: mode, 93: sel, 94: live, 102: p[0], 103: p[1], 104: p[2], 105: p[3], 95: k & 2 ? 2 : 0, 99: k % 6, 100: (k * 211) & 255}));
}
for (const fi of [0, 1, 2, 3, 4, 5]) for (let li = 0; li < 7; li++) for (const col of [0, 1]) for (const mode of [3, 0])
  states.push(pack({viewId: 15}, {92: mode, 93: 3, 95: 1, 96: fi, 97: li, 98: col, 102: 40, 103: 64}));
for (let v = 0; v < 128; v += 5) for (const flag of [0, 2]) states.push(pack({viewId: 15}, {92: 3, 93: 3, 95: flag, 102: v, 103: 90}));
for (let v = 0; v < 128; v += 2) states.push(pack({viewId: 15}, {92: 0, 93: 1, 102: v, 103: v}), pack({viewId: 15}, {92: 1, 93: 4, 102: v, 103: 127 - v, 104: v, 105: v}), pack({viewId: 15}, {92: 2, 93: 2, 102: v, 103: v, 104: v, 105: v}));
// LFO lists and phase value
for (const view of [7, 8]) for (let d = 0; d < 40; d++) for (const machineId of [32, 17, 128]) states.push(pack({viewId: view, machineId, selectedParameter: d % 9 === 8 ? 255 : d % 8, selectedValue: d, effective: [10, d % 24, 64, d, d % 8, 70, d % 6, 100]}, {...time(d * 333), 90: d % 4}));
// ACCENT / SLIDE windows over a few pages
for (const win of [4, 5]) for (const view of [1, 3, 5, 9]) for (let k = 0; k < 40; k++) {
  const ext = {107: rnd(2), 108: rnd(16), 109: rnd(16), 110: rnd(16), 111: rnd(256), 112: rnd(256), 113: rnd(256), 114: rnd(256), 115: k % 3 ? rnd(256) : 0, 116: k % 3 ? 0 : 0};
  for (let i = 0; i < 16; i++) ext[117 + i] = rnd(3) ? 255 : rnd(128);
  states.push(pack({viewId: view, windowId: win}, ext));
}
// PICKER/mute/storage windows keep working
for (const w of [1, 2, 3]) for (let p = 0; p < 16; p++) states.push(pack({viewId: 5, windowId: w, muteMask: 0x0f0f, pendingMuteMask: p}));
for (let c = 0; c < 20; c++) for (const f of [0, 1]) for (const col of [0, 1, 2]) for (const fam of [0, 1, 2]) states.push(pack({viewId: 2, pickerFolder: f, pickerFamily: fam, pickerColumn: col, pickerCursor: c}));
// random junk, including the extension bytes
for (let n = 0; n < 1500; n++) { const b = new Uint8Array(STATE_BYTES); for (let i = 0; i < STATE_BYTES; i++) b[i] = rnd(256); if (n % 3) { b[0] = 6; b[1] = 1; b[3] = n % 2 ? 32 : 17; b[40] %= 16; b[39] %= 9; b[89] &= 7; b[53] &= 1; b[51] &= 63; } states.push(b); }
let bad = 0;
states.forEach((s, i) => {
  const a = wasm(s), b = renderFinal(s);
  if (a.some((v, k) => v !== b[k])) { if (bad++ < 8) console.log('MISMATCH state', i, 'view', s[40], 'sel', s[6], Array.from(s.slice(0, 12)), Array.from(s.slice(87))); }
});
console.log(`${states.length} states, ${bad} mismatches`);
process.exit(bad ? 1 : 0);

// Byte-for-byte parity: JS port (lib/screens.js) vs the C renderer compiled to WASM.
//   node simulator/playground/tools/parity.mjs
import fs from 'node:fs';
import path from 'node:path';
import {fileURLToPath} from 'node:url';
import {renderState, packState} from '../lib/screens.js';
const here = path.dirname(fileURLToPath(import.meta.url));
const display = path.join(here, '../../display');
const {instance} = await WebAssembly.instantiate(fs.readFileSync(path.join(display, 'source.wasm')));
const api = instance.exports;
const wasm = bytes => { const i = new Uint8Array(api.memory.buffer, api.md_state_ptr(), 87); i.fill(0); i.set(bytes); api.md_render(); return new Uint8Array(api.memory.buffer, api.md_framebuffer_ptr(), 1024).slice(); };
const fixtures = JSON.parse(fs.readFileSync(path.join(display, 'fixtures.json')));
const base = fixtures[0].state;
const states = fixtures.map(f => packState(f.state));
for (let view = 0; view <= 14; view++) for (let value = 0; value < 128; value += 3) for (const lockMask of [0, 255]) for (const sel of [255, 0, 4, 7])
  states.push(packState({...base, v: 6, viewId: view, selectedParameter: sel, selectedValue: value, locksEnabled: true, lockMask, effective: Array(8).fill(value), filterHz: [1234, 4321], patternName: 'TEST', loopBar: 3}));
for (const w of [1, 2, 3]) for (let p = 0; p < 16; p++) states.push(packState({...base, v: 6, viewId: 5, windowId: w, muteMask: 0x0f0f, pendingMuteMask: p}));
for (let c = 0; c < 20; c++) for (const f of [0, 1]) for (const col of [0, 1, 2]) for (const fam of [0, 1, 2])
  states.push(packState({...base, v: 6, viewId: 2, pickerFolder: f, pickerFamily: fam, pickerColumn: col, pickerCursor: c}));
for (let seed = 1, n = 0; n < 500; n++) { const b = new Uint8Array(87); for (let i = 0; i < 87; i++) { seed = (Math.imul(seed, 1664525) + 1013904223) >>> 0; b[i] = seed >>> 24; } if (n % 3) { b[0] = 6; b[1] = 1; b[3] = n % 2 ? 32 : 17; b[40] %= 15; b[39] %= 9; } states.push(b); }
let bad = 0;
states.forEach((s, i) => {
  const a = wasm(s), b = renderState(s);
  if (a.some((v, k) => v !== b[k])) { if (bad++ < 5) console.log('MISMATCH state', i, Array.from(s.slice(0, 12))); }
});
console.log(`${states.length} states, ${bad} mismatches`);
process.exit(bad ? 1 : 0);

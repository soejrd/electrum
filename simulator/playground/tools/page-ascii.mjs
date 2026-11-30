// ASCII render of a Page dials page (FX) for quick checks without a browser.
//   node simulator/playground/tools/page-ascii.mjs <playground dir> '{"DRV":"scope2"}' '[70,64,64,1,30,50,0,0]' [selected]
const base = process.argv[2];
const {renderState, packState, V} = await import(base + '/lib/screens.js');
const {drawPageDials, defaultChoices, PAGES} = await import(base + '/lib/pagedials.js');
const ch = defaultChoices(); const over = JSON.parse(process.argv[3] || '{}'); Object.assign(ch.FX, over);
const vals = JSON.parse(process.argv[4] || '[70,64,64,1,30,50,0,0]'), sel = +(process.argv[5] ?? 255);
const st = {v: 6, connected: true, track: 3, machineId: 32, playing: true, viewId: V.FX, levels: [100, 60, 30], loopBar: 3, effective: vals, selectedParameter: sel, selectedValue: sel === 255 ? 0 : vals[sel], filterHz: [200, 8000]};
const fb = renderState(packState(st), undefined, 'v2long'); drawPageDials(fb, 'FX', vals, ch, 1000, sel);
let out = ''; for (let y = 0; y < 64; y++) { let r = ''; for (let x = 0; x < 128; x++) r += (fb[(y >> 3) * 128 + x] >> (y & 7)) & 1 ? '#' : '.'; out += r + '\n'; } console.log(out);

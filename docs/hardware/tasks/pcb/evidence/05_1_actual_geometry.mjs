// Reconcile actual project-library bodies with live instance pad coordinates.
// Changes solver metadata only; never edits a CAD device or footprint.
// Generated automatic DSL is diagnostic history, not the saved native placement.
// Update preservation scope from the task Result before any future application.
import { readFile, writeFile } from 'node:fs/promises';
import { dirname, resolve, join } from 'node:path';
import { fileURLToPath, pathToFileURL } from 'node:url';
import { createRequire, isBuiltin } from 'node:module';
import assert from 'node:assert/strict';
const here = dirname(fileURLToPath(import.meta.url));
const parserPath = 'C:/Users/Sjoerd/AppData/Roaming/npm/node_modules/easyeda-copilot-mcp/node_modules/eda-copilot-backend/dist/chunk-MBUIJYRR.js';
const requireAtParser = createRequire(pathToFileURL(parserPath));
let parserCode = await readFile(parserPath, 'utf8');
parserCode = parserCode.replace(/from "([^\"]+)"/g, (_, p) => 'from ' + JSON.stringify(isBuiltin(p) ? p : pathToFileURL(p.startsWith('.') ? resolve(dirname(parserPath), p) : requireAtParser.resolve(p)).href));
parserCode += '\nexport { parseEasyEdaFootprintDataStr };';
const { parseEasyEdaFootprintDataStr } = await import('data:text/javascript;base64,' + Buffer.from(parserCode).toString('base64'));
const read = async name => JSON.parse(await readFile(join(here, name), 'utf8'));
const live = (await read('05_1_live_native_geometry.json')).result;
const exports = (await read('05_1_local_library_sources.json')).result;
exports.push({ designator: 'OLED1', ...(await read('05_1_oled_library_source.json')).result });
const overrides = await read('05_1_U5_regression.js.footprints.json');
const checks = [];
const localPins = c => c.pads.map(p => {
  const angle = c.rotation * Math.PI / 180;
  const dx = (p.x - c.x) * 0.0254, dy = (p.y - c.y) * 0.0254;
  return { ...p, localX: dx * Math.cos(angle) + dy * Math.sin(angle), localY: -dx * Math.sin(angle) + dy * Math.cos(angle) };
});
const median = values => [...values].sort((a, b) => a - b)[Math.floor(values.length / 2)];
for (const item of exports) {
  const arrays = [['DOCTYPE', 'FOOTPRINT', '1.0']];
  for (const line of item.source.trim().split(/\r?\n/)) {
    const i = line.indexOf('||');
    const h = JSON.parse(line.slice(0, i)), p = JSON.parse(line.slice(i + 2).replace(/\|$/, ''));
    if (h.type === 'PAD') {
      assert.equal(p.specialPad.length, 0);
      arrays.push(['PAD', h.id, 0, '', p.layerId, p.num, p.centerX, p.centerY, p.padAngle,
        [p.hole.holeType, p.hole.width, p.hole.height], [p.defaultPad.padType, p.defaultPad.width, p.defaultPad.height]]);
    } else if (h.type === 'POLY') arrays.push(['POLY', h.id, 0, '', p.layerId, p.width, p.path]);
    else if (h.type === 'FILL') arrays.push(['FILL', h.id, 0, '', p.layerId, p.width, p.fillStyle, p.path]);
  }
  const reference = live.find(c => c.designator === item.designator);
  const fp = parseEasyEdaFootprintDataStr(arrays.map(x => JSON.stringify(x)).join('\n'), reference.footprint.name);
  const actual = localPins(reference);
  const matches = actual.flatMap(p => {
    const candidates = fp.pads.filter(q => String(q.pin_number) === p.pad);
    return candidates.length === 1 ? [{ p, q: candidates[0] }] : [];
  });
  const offset = { x: median(matches.map(({ p, q }) => q.x + p.localX)), y: median(matches.map(({ p, q }) => q.y - p.localY)) };
  const residual = Math.max(...matches.flatMap(({ p, q }) => [Math.abs(q.x + p.localX - offset.x), Math.abs(q.y - p.localY - offset.y)]));
  assert(residual < 0.003, `${item.designator} body/pad correspondence failed: ${residual}`);
  // Use live pad numbering, including the encoder's separate retention pads 6/7.
  const pads = actual.map(p => {
    const point = { x: offset.x - p.localX, y: p.localY + offset.y };
    const nearest = [...fp.pads].sort((a, b) => Math.hypot(a.x - point.x, a.y - point.y) - Math.hypot(b.x - point.x, b.y - point.y))[0];
    assert(Math.hypot(nearest.x - point.x, nearest.y - point.y) < 0.005);
    return { ...nearest, pin_number: p.pad, name: p.pad, ...point };
  });
  const corrected = { ...fp, sourceOriginOffset: offset, pads };
  const selected = item.designator === 'ENC01' ? live.filter(c => /^ENC0[1-9]$/.test(c.designator)) : [reference];
  for (const c of selected) {
    const delta = Math.max(...localPins(c).flatMap(p => {
      const q = pads.find(q => q.pin_number === p.pad); assert(q);
      return [Math.abs(q.x - (offset.x - p.localX)), Math.abs(q.y - (p.localY + offset.y))];
    }));
    assert(delta < 0.003, `${c.designator} live pad mismatch ${delta}`);
    overrides[c.designator] = corrected;
    checks.push({ designator: c.designator, pads: c.pads.length, maxPadCentreErrorMm: delta, width: fp.width, height: fp.height, sourceOriginOffset: offset });
  }
}
assert.equal(overrides.C73.pads.length, 2);
assert(overrides.C73.pads.every(p => p.mount === 'through_hole'));
assert(Math.abs(Math.hypot(overrides.C73.pads[0].x - overrides.C73.pads[1].x, overrides.C73.pads[0].y - overrides.C73.pads[1].y) - 3.5) < 0.005);
const standoffs = overrides.OLED1.graphics.filter(g => g.kind === 'circle' && g.layer === 'document' && g.radius > 0.7 && g.radius < 0.8);
assert.equal(standoffs.length, 4);
// 6 mm provisional fastener envelopes at the four CAD module-hole centres.
const areas = standoffs.map(g => ({ left: g.x - 3, right: g.x + 3, top: g.y - 3, bottom: g.y + 3 }));
let dsl = await readFile(join(here, '05_1_refined_floorplan.js'), 'utf8');
dsl = dsl.replace('// NOT READY TO APPLY: reconcile OLED/encoder/pot origins and C73 geometry first.\n// See 05_1_geometry_checks.json; the companion currently repairs only U5.\n', '');
dsl = dsl.replace('// 2. Panel MCU', '// Owner provisional height: 30 mm. Keep actual connector pads and four fastener envelopes.\ncomponent("OLED1").occupancy(' + JSON.stringify({ top: areas, bottom: areas }) + ');\n\n// 2. Panel MCU');
dsl = dsl.replace('solver({ grid: 0.5,', 'solver({ grid: 1,');
const file = '05_1_actual_floorplan.js';
await writeFile(join(here, file), dsl);
await writeFile(join(here, file + '.footprints.json'), JSON.stringify(overrides, null, 2) + '\n');
await writeFile(join(here, '05_1_actual_geometry_checks.json'), JSON.stringify({ checks, fastenerEnvelopeDiameterMm: 6, fastenerDimensionProvisional: true, oledHeightAssumptionMm: 30, carrierMountingHolesAdded: false, cadEditsApplied: false }, null, 2) + '\n');
console.log(JSON.stringify({ checked: checks.length, padCentres: checks.reduce((s, c) => s + c.pads, 0), checks, standoffs: standoffs.length }));

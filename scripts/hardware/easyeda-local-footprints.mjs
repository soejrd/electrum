// Local compatibility patch for easyeda-copilot-mcp 1.3.2 / backend 0.4.0.
// Placement DSL <file>.footprints.json supplies exact exported footprints by designator.
// Run: node this-file.mjs install <installed easyeda-copilot-mcp directory>
// Run: node this-file.mjs convert <package directory> <native source> <output json>
import { readFile, writeFile, copyFile } from 'node:fs/promises';
import { join, dirname, resolve } from 'node:path';
import { pathToFileURL } from 'node:url';
import { createRequire, isBuiltin } from 'node:module';
import assert from 'node:assert/strict';

const [action, root, sourcePath, outputPath] = process.argv.slice(2);
const pkg = JSON.parse(await readFile(join(root, 'package.json'), 'utf8'));
assert.equal(pkg.version, '1.3.2', 'Review patch against the new MCP version');
const backend = JSON.parse(await readFile(join(root, 'node_modules/eda-copilot-backend/package.json'), 'utf8'));
assert.equal(backend.version, '0.4.0', 'Review patch against the new backend version');
const target = join(root, 'dist/chunk-MHWVFTDR.js');
const oldLine = '  return { code, circuit, ...existingPlacement ? { existingPlacement } : {} };';
const replacement = `  // md-controller local-footprints compatibility patch v1
  let localFootprints = {};
  try { localFootprints = JSON.parse(await readFile(file + ".footprints.json", "utf8")); }
  catch (error) { if (error.code !== "ENOENT") throw error; }
  const footprints = {};
  for (const [designator, footprint] of Object.entries(localFootprints)) {
    const matches = circuit.components.filter(c => c.designator === designator);
    if (matches.length !== 1) throw new Error("Local footprint requires one component: " + designator);
    const c = matches[0];
    const part = typeof c.part_uuid === "string" ? c.part_uuid : c.part_uuid?.uuid;
    const key = c.footprint_uuid || part;
    if (!key) throw new Error("Local footprint lacks a component identity: " + designator);
    if (footprints[key] && JSON.stringify(footprints[key]) !== JSON.stringify(footprint))
      throw new Error("Conflicting local footprints for " + key);
    footprints[key] = footprint;
  }
  return { code, circuit, footprints, ...existingPlacement ? { existingPlacement } : {} };`;

if (action === 'install') {
  const text = await readFile(target, 'utf8');
  if (!text.includes(replacement)) {
    assert.equal(text.split(oldLine).length, 2, 'Unexpected installed source; refusing to patch');
    await copyFile(target, target + '.before-local-footprints');
    await writeFile(target, text.replace(oldLine, replacement));
  }
  const nativePath = join(root, 'node_modules/eda-copilot-backend/native/pcb-board-packer/index.cjs');
  const native = await readFile(nativePath, 'utf8');
  const cpuDefaults = `// md-controller Windows solver compatibility: GPU auto crashes in native code.
if (process.platform === 'win32') {
  process.env.PCB_BLOCK_BACKEND ??= 'cpu';
  process.env.PCB_BOARD_BACKEND ??= 'cpu';
  process.env.PCB_POST_PLACE_BACKEND ??= 'cpu';
}
`;
  if (!native.includes(cpuDefaults)) {
    assert(native.startsWith("'use strict';"), 'Unexpected native loader');
    await copyFile(nativePath, nativePath + '.before-local-footprints');
    await writeFile(nativePath, native.replace("'use strict';", "'use strict';\n" + cpuDefaults));
  }
  console.log('Installed; restart MCP/CLI runtime to load the patch. Original retained alongside file.');
} else if (action === 'convert') {
  // Reuse the installed parser unchanged, exposing its private entry point in an in-memory module.
  const parserPath = join(root, 'node_modules/eda-copilot-backend/dist/chunk-MBUIJYRR.js');
  let parserCode = await readFile(parserPath, 'utf8');
  const requireAtParser = createRequire(pathToFileURL(parserPath));
  parserCode = parserCode.replace(/from "([^\"]+)"/g, (_, p) => 'from ' + JSON.stringify(isBuiltin(p) ? p : pathToFileURL(p.startsWith('.') ? resolve(dirname(parserPath), p) : requireAtParser.resolve(p)).href));
  parserCode += '\nexport { parseEasyEdaFootprintDataStr };';
  const { parseEasyEdaFootprintDataStr } = await import('data:text/javascript;base64,' + Buffer.from(parserCode).toString('base64'));
  const native = await readFile(sourcePath, 'utf8');
  const records = native.trim().split(/\r?\n/).map(line => {
    const i = line.indexOf('||'); assert(i > 0);
    return [JSON.parse(line.slice(0, i)), JSON.parse(line.slice(i + 2).replace(/\|$/, ''))];
  });
  assert.equal(records[0][1].uuid, '4f1e3261a2e5879a_541bd2a020d7e09b');
  const arrays = [['DOCTYPE', 'FOOTPRINT', '1.0']];
  for (const [h, p] of records) {
    if (h.type === 'PAD') {
      assert.equal(p.hole.holeType, 'ROUND');
      assert(['RECT', 'ELLIPSE'].includes(p.defaultPad.padType));
      assert.equal(p.specialPad.length, 0);
      assert.equal(p.padOffsetX, 0); assert.equal(p.padOffsetY, 0);
      arrays.push(['PAD', h.id, 0, '', p.layerId, p.num, p.centerX, p.centerY, p.padAngle,
        [p.hole.holeType, p.hole.width, p.hole.height],
        [p.defaultPad.padType, p.defaultPad.width, p.defaultPad.height]]);
    } else if (h.type === 'POLY') {
      arrays.push(['POLY', h.id, 0, '', p.layerId, p.width, p.path]);
    }
  }
  const footprint = parseEasyEdaFootprintDataStr(arrays.map(x => JSON.stringify(x)).join('\n'), 'Daisy_Seed');
  assert.equal(footprint.pads.length, 40);
  assert.deepEqual(footprint.pads.map(p => Number(p.pin_number)).sort((a,b) => a-b), Array.from({length:40}, (_,i) => i+1));
  await writeFile(outputPath, JSON.stringify({U5:footprint}, null, 2) + '\n');
  console.log(JSON.stringify({pads:footprint.pads.length,width:footprint.width,height:footprint.height,sourceOriginOffset:footprint.sourceOriginOffset}));
} else { throw new Error('Expected install or convert'); }

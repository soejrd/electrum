// Verify the actual installed loader, including fallback and error cases.
// node --test this-file.mjs <installed MCP directory> is not needed; use EASYEDA_MCP_ROOT.
import { readFile } from 'node:fs/promises';
import { join } from 'node:path';
import assert from 'node:assert/strict';
import test from 'node:test';
import { spawnSync } from 'node:child_process';

const root = process.env.EASYEDA_MCP_ROOT || 'C:/Users/Sjoerd/AppData/Roaming/npm/node_modules/easyeda-copilot-mcp';
const installed = await readFile(join(root, 'dist/chunk-MHWVFTDR.js'), 'utf8');
const start = installed.indexOf('async function readPcbLayoutInput(bridge, file) {');
const end = installed.indexOf('\n// src/tools/pcb/pcb-layout.ts', start);
assert(start > 0 && end > start);
const AsyncFunction = Object.getPrototypeOf(async function(){}).constructor;
const circuit = {components:[{designator:'U5',footprint_uuid:'dfd24e601c4d12ec',part_uuid:{uuid:'device'}}]};
const footprint = JSON.parse(await readFile(new URL('../../docs/hardware/tasks/pcb/evidence/05_1_U5_regression.js.footprints.json', import.meta.url), 'utf8')).U5;
async function load(sidecar) {
  const mockRead = async path => {
    if (!path.endsWith('.footprints.json')) return '// test DSL';
    if (sidecar === undefined) throw Object.assign(new Error('missing'), {code:'ENOENT'});
    return typeof sidecar === 'string' ? sidecar : JSON.stringify(sidecar);
  };
  const mockBridge = {requestEasyEda:async event => event === 'get-multi-page-schematic' ? circuit : {board:{},components:[]}};
  return new AsyncFunction('readFile','placementForCircuit','bridge',installed.slice(start,end) + '\nreturn readPcbLayoutInput(bridge,"test.js");')(mockRead, x=>x, mockBridge);
}
test('passes exact 40-pad footprint using the short local footprint identity', async()=> {
  const result=await load({U5:footprint});
  assert.deepEqual(result.footprints.dfd24e601c4d12ec,footprint);
  assert.equal(result.footprints.dfd24e601c4d12ec.pads.length,40);
  assert.equal(result.circuit,circuit);
});
test('preserves normal catalogue fallback when no sidecar exists',async()=>assert.deepEqual((await load()).footprints,{}));
test('rejects unknown component instead of silently ignoring stale data',async()=>assert.rejects(load({U99:footprint}),/requires one component/));
test('rejects malformed override data',async()=>assert.rejects(load('{invalid'),SyntaxError));
test('all U5 pad centers and drills match the native footprint export',async()=> {
  const native=await readFile(new URL('../../docs/hardware/tasks/pcb/evidence/05_1_U5_native_footprint.txt',import.meta.url),'utf8');
  const pads=native.trim().split(/\r?\n/).map(l=>[JSON.parse(l.slice(0,l.indexOf('||'))),JSON.parse(l.slice(l.indexOf('||')+2).replace(/\|$/,''))]).filter(([h])=>h.type==='PAD').map(([,p])=>p);
  assert.equal(pads.length,40);
  for(const p of pads) {
    const f=footprint.pads.find(f=>String(f.pin_number)===p.num); assert(f);
    const round=n=>Number(n.toFixed(4));
    assert.equal(f.x,round(footprint.sourceOriginOffset.x-p.centerX*0.0254));
    assert.equal(f.y,round(p.centerY*0.0254+footprint.sourceOriginOffset.y));
    assert.equal(f.drillDiameter,round(p.hole.width*0.0254));
  }
});
test('Windows native loader defaults to CPU and preserves explicit selections', {skip:process.platform!=='win32'},()=> {
  const module=join(root,'node_modules/eda-copilot-backend/native/pcb-board-packer/index.cjs');
  for(const explicit of [undefined,'cpu']) {
    const env={...process.env};
    for(const k of ['PCB_BLOCK_BACKEND','PCB_BOARD_BACKEND','PCB_POST_PLACE_BACKEND']) {delete env[k];if(explicit)env[k]=explicit;}
    const r=spawnSync(process.execPath,['-e',`require(${JSON.stringify(module)}); console.log(JSON.stringify(['PCB_BLOCK_BACKEND','PCB_BOARD_BACKEND','PCB_POST_PLACE_BACKEND'].map(k=>process.env[k])))`],{env,encoding:'utf8',windowsHide:true});
    assert.equal(r.status,0,r.stderr); assert.deepEqual(JSON.parse(r.stdout),['cpu','cpu','cpu']);
  }
});

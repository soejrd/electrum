import fs from 'node:fs';
import assert from 'node:assert/strict';
import {execFileSync} from 'node:child_process';
import {fileURLToPath} from 'node:url';
import path from 'node:path';
const here=path.dirname(fileURLToPath(import.meta.url));
const fixtures=JSON.parse(fs.readFileSync(path.join(here,'fixtures.json')));
function pack(s){const b=new Uint8Array(50);b.set([s.v,+s.connected,s.track,s.machineId,+s.playing,s.selectedValue,s.selectedParameter,s.editStep,+s.locksEnabled,s.lockMask]);b[10]=s.bpmTenths&255;b[11]=s.bpmTenths>>8;b.set(s.base,12);b.set(s.stored,20);b.set(s.effective,28);b.set(s.levels,36);b[39]=s.loopBar;b[40]=s.viewId??0;b[41]=s.pickerFolder??255;b[42]=s.pickerCursor??0;b[43]=s.pickerFamily??0;b[44]=s.pickerColumn??0;b[45]=s.windowId??0;b[46]=(s.muteMask??0)&255;b[47]=(s.muteMask??0)>>8;b[48]=(s.pendingMuteMask??0)&255;b[49]=(s.pendingMuteMask??0)>>8;return b;}
const states=fixtures.map(f=>pack(f.state));
for(const viewId of [0,1,2,99])states.push(pack({...fixtures[0].state,v:4,viewId}));
for(const viewId of [0,1,2])states.push(pack({...fixtures[0].state,v:4,viewId,windowId:1,muteMask:2,pendingMuteMask:3}));
const pickerStart=states.length;
for(const pickerColumn of [0,1,2])states.push(pack({...fixtures[0].state,v:4,viewId:2,pickerFolder:0,pickerFamily:1,pickerCursor:0,pickerColumn}));
// Fixed-seed fuzz covers malformed bytes and every selection/lock/value boundary.
let seed=0x12345678;
for(let n=0;n<1000;n++){const b=new Uint8Array(50);for(let i=0;i<50;i++){seed=(Math.imul(seed,1664525)+1013904223)>>>0;b[i]=seed>>>24;}if(n%3){b[0]=2;b[1]=1;b[3]=n%2?32:17;}states.push(b);}
fs.writeFileSync(path.join(here,'fixtures.bin'),Buffer.concat(states));
for(const [name,flags] of [['source-test',[]],['source-test-sanitized',['-fsanitize=address,undefined','-fno-omit-frame-pointer']]]){
 execFileSync('cc',['-std=c99','-Wall','-Wextra','-Werror','-O1',...flags,path.join(here,'source.c'),path.join(here,'test_native.c'),'-o',path.join(here,name)]);
 execFileSync(path.join(here,name),[path.join(here,'fixtures.bin'),path.join(here,'native-frames.bin')]);
}
const native=fs.readFileSync(path.join(here,'native-frames.bin'));
const wasmBytes=fs.readFileSync(path.join(here,'source.wasm'));
assert.deepEqual(WebAssembly.Module.imports(new WebAssembly.Module(wasmBytes)),[]);
const {instance}=await WebAssembly.instantiate(wasmBytes),a=instance.exports;
for(let i=0;i<states.length;i++){
 new Uint8Array(a.memory.buffer,a.md_state_ptr(),50).set(states[i]);a.md_render();
 const frame=new Uint8Array(a.memory.buffer,a.md_framebuffer_ptr(),1024).slice();
 assert.equal(frame.length,1024);assert.deepEqual(Buffer.from(frame),native.subarray(i*1024,(i+1)*1024));
 a.md_render();assert.deepEqual(new Uint8Array(a.memory.buffer,a.md_framebuffer_ptr(),1024),frame);
}
// Layout invariants: ring, separators, selected label, active/bypassed knob inversion,
// including the rightmost knob tile.
const pixel=(frame,x,y)=>(frame[(y>>3)*128+x]>>(y&7))&1;
const frame=i=>native.subarray(i*1024,(i+1)*1024);
assert.equal(pixel(frame(0),36,12),1);assert.equal(pixel(frame(0),0,14),0);
for(let x=26;x<50;x++)assert.equal(pixel(frame(2),x,30),1);
assert.equal(pixel(frame(2),28,11),1);assert.equal(pixel(frame(3),28,11),0);
assert.equal(pixel(frame(6),126,39),1);
// Precise picker grid: 7px header, 28x9 item, dot and inactive underline.
for(let col=0;col<3;col++){
 const f=frame(pickerStart+col),x=29+col*30,y=col===1?22:12;
 assert.equal(pixel(f,25,6),1);assert.equal(pixel(f,25,7),0);
 assert.equal(pixel(f,x+1,y),1);assert.equal(pixel(f,x,y+1),1);
 assert.equal(pixel(f,x+24,y+3),0);assert.equal(pixel(f,x+28,y+1),0);
 assert.equal(pixel(f,x+1,y+9),0);
}
assert.equal(pixel(frame(pickerStart+2),29,20),1);
assert.equal(pixel(frame(pickerStart+2),59,30),1);
// The actual application metadata must match the generated renderer table.
const metadata=fs.readFileSync(path.join(here,'metadata.h'),'utf8');
const voices=JSON.parse(fs.readFileSync(path.join(here,'../../firmware/voices.json'))).buildable;
for(const suffix of ['EFM_BD','TRX_SD'])for(const label of voices.find(v=>v.sc_suffix===suffix).controls)assert(metadata.includes('"'+label+'"'));
console.log(`PASS: ${states.length} deterministic native/WASM frames match byte-for-byte; guards + ASan/UBSan; no WASM imports; both machine inventories.`);

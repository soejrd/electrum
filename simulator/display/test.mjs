import fs from 'node:fs';
import assert from 'node:assert/strict';
import {execFileSync} from 'node:child_process';
import {fileURLToPath} from 'node:url';
import path from 'node:path';
const here=path.dirname(fileURLToPath(import.meta.url));
// Windows runs the same native checks through WSL; Node/WASM stays on the host.
function runNative(command,args){
 if(process.platform!=='win32')return execFileSync(command,args);
 const linux=p=>p.replaceAll('\\','/').replace(/^([A-Za-z]):/,(_,drive)=>'/mnt/'+drive.toLowerCase());
 return execFileSync('wsl',['--exec',linux(command),...args.map(linux)]);
}
const fixtures=JSON.parse(fs.readFileSync(path.join(here,'fixtures.json')));
function pack(s){const b=new Uint8Array(133);b.set([s.v,+s.connected,s.track,s.machineId,+s.playing,s.selectedValue,s.selectedParameter,s.editStep,+s.locksEnabled,s.lockMask]);b[10]=s.bpmTenths&255;b[11]=s.bpmTenths>>8;b.set(s.base,12);b.set(s.stored,20);b.set(s.effective,28);b.set(s.levels,36);b[39]=s.loopBar;b[40]=s.viewId??0;b[41]=s.pickerFolder??255;b[42]=s.pickerCursor??0;b[43]=s.pickerFamily??0;b[44]=s.pickerColumn??0;b[45]=s.windowId??0;b[46]=(s.muteMask??0)&255;b[47]=(s.muteMask??0)>>8;b[48]=(s.pendingMuteMask??0)&255;b[49]=(s.pendingMuteMask??0)>>8;for(let i=0;i<2;i++){const hz=s.filterHz?.[i]??0;b[50+i*2]=hz&255;b[51+i*2]=hz>>8;}if(s.v>=6)for(let i=0;i<32&&i<(s.patternName??'').length;i++)b[54+i]=s.patternName.charCodeAt(i);return b;}
const states=fixtures.map(f=>pack(f.state));
for(const viewId of [0,1,2,3,4,5,99])states.push(pack({...fixtures[0].state,v:4,viewId}));
for(const viewId of [0,1,2,3,4,5])states.push(pack({...fixtures[0].state,v:4,viewId,windowId:1,muteMask:2,pendingMuteMask:3}));
for(const viewId of [0,1,2,3,4,5]){
 for(let row=0;row<6;row++)for(const confirm of [0,8])states.push(pack({...fixtures[0].state,v:4,viewId,windowId:2,pendingMuteMask:row+confirm}));
 for(let code=1;code<=4;code++)states.push(pack({...fixtures[0].state,v:4,viewId,windowId:3,pendingMuteMask:code}));
}
for(let value=0;value<128;value++)for(const lockMask of [0,255])states.push(pack({...fixtures[0].state,v:5,viewId:5,selectedParameter:4,selectedValue:value,effective:Array(8).fill(value),lockMask,filterHz:[16000,0]}));
const ampStyleStart=states.length;
for(let value=0;value<128;value++)for(const lockMask of [0,255])states.push(pack({...fixtures[0].state,v:5,viewId:5,selectedParameter:255,locksEnabled:true,lockMask,effective:[value,value,value,value%3,64,64,64,127],filterHz:[200,0]}));
const amfLabelStart=states.length;
for(const selectedParameter of [255,4])for(const denominator of [0,16])states.push(pack({...fixtures[0].state,v:5,viewId:5,selectedParameter,selectedValue:64,effective:[0,100,64,0,64,0,64,127],filterHz:[20,denominator]}));
const pickerStart=states.length;
for(const pickerColumn of [0,1,2])states.push(pack({...fixtures[0].state,v:4,viewId:2,pickerFolder:0,pickerFamily:1,pickerCursor:0,pickerColumn}));
// Sweep the complete FILTER value domain, including bipolar neutral and locks.
const filterStart=states.length;
for(let value=0;value<128;value++)for(const lockMask of [0,255])states.push(pack({
 ...fixtures[0].state,v:4,viewId:3,selectedParameter:255,locksEnabled:true,
 lockMask,effective:Array(8).fill(value)
}));
const pairStart=states.length;
for(const base of [0,32,64,127])for(const width of [0,32,64,127])for(const lockMask of [0,16,32,48]){
 const effective=[64,64,0,32,base,width,0,0];
 states.push(pack({...fixtures[0].state,v:4,viewId:3,selectedParameter:255,locksEnabled:true,lockMask,effective}));
}
// Fixed-seed fuzz covers malformed bytes and every selection/lock/value boundary.
const resonatorStart=states.length;
for(let value=0;value<128;value++)for(const lockMask of [0,255]){
 const effective=[24+Math.round(value*72/127),value,value,value,Math.floor(value*4/127),value,value,value];
 states.push(pack({...fixtures[0].state,v:4,viewId:4,selectedParameter:255,locksEnabled:true,lockMask,effective}));
}
const namedStart=states.length;
for(let type=0;type<5;type++)for(const selectedParameter of [255,4])states.push(pack({
 ...fixtures[0].state,v:5,viewId:4,effective:[60,0,72,64,type,100,64,64],selectedParameter,selectedValue:type
}));
const hzStart=states.length;
for(const selectedParameter of [4,5])for(const hz of [65,999,1000,14700,65535])states.push(pack({
 ...fixtures[0].state,v:5,viewId:3,selectedParameter,selectedValue:32,filterHz:[hz,hz]
}));
const extraStart=states.length;
for(let viewId=6;viewId<=14;viewId++)for(let value=0;value<128;value++)for(const lockMask of [0,255])states.push(pack({
 ...fixtures[0].state,v:5,viewId,selectedParameter:255,locksEnabled:true,lockMask,effective:Array(8).fill(value)
}));
const mixerStart=states.length;
for(const viewId of [9,10])for(const value of [0,64,127])states.push(pack({...fixtures[0].state,v:6,viewId,patternName:'PATTERN NAME',loopBar:3,selectedParameter:255,effective:Array(8).fill(value)}));
const shelfStart=states.length;
for(const freq of [0,64,127])for(const gain of [0,64,127])states.push(pack({...fixtures[0].state,v:6,viewId:14,selectedParameter:255,effective:[0,72,freq,gain,0,127,127,100]}));
const switchStart=states.length;
for(let type=0;type<3;type++)for(let route=0;route<2;route++)states.push(pack({...fixtures[0].state,v:5,viewId:6,selectedParameter:255,effective:[40,60,64,type,route,80,90,0]}));
states.push(pack({...fixtures[0].state,v:5,viewId:13,selectedParameter:0,selectedValue:128,effective:[128,1,127,46,0,127,0,100]}));
const panStart=states.length;
for(const pan of [0,64,127])states.push(pack({...fixtures[0].state,v:6,viewId:5,selectedParameter:255,effective:[0,100,64,0,64,0,pan,127]}));
const assignedStart=states.length;
states.push(pack({...fixtures[0].state,v:6,viewId:2,pickerFolder:0,pickerFamily:1,pickerCursor:2,pickerColumn:2}));
states.push(pack({...fixtures[0].state,v:6,viewId:2,machineId:132,pickerFolder:1,pickerCursor:3,pickerColumn:1}));
states.push(pack({...fixtures[0].state,v:6,viewId:2,machineId:16,pickerFolder:0,pickerFamily:1,pickerCursor:2,pickerColumn:2}));
let seed=0x12345678;
for(let n=0;n<1000;n++){const b=new Uint8Array(133);for(let i=0;i<133;i++){seed=(Math.imul(seed,1664525)+1013904223)>>>0;b[i]=seed>>>24;}if(n%3){b[0]=2;b[1]=1;b[3]=n%2?32:17;}states.push(b);}
fs.writeFileSync(path.join(here,'fixtures.bin'),Buffer.concat(states));
for(const [name,flags] of [['source-test',[]],['source-test-sanitized',['-fsanitize=address,undefined','-fno-omit-frame-pointer']]]){
 runNative('cc',['-std=c99','-Wall','-Wextra','-Werror','-O1',...flags,path.join(here,'source.c'),path.join(here,'test_native.c'),'-o',path.join(here,name)]);
 runNative(path.join(here,name),[path.join(here,'fixtures.bin'),path.join(here,'native-frames.bin')]);
}
const native=fs.readFileSync(path.join(here,'native-frames.bin'));
const wasmBytes=fs.readFileSync(path.join(here,'source.wasm'));
assert.deepEqual(WebAssembly.Module.imports(new WebAssembly.Module(wasmBytes)),[]);
const {instance}=await WebAssembly.instantiate(wasmBytes),a=instance.exports;
for(let i=0;i<states.length;i++){
 new Uint8Array(a.memory.buffer,a.md_state_ptr(),133).set(states[i]);a.md_render();
 const frame=new Uint8Array(a.memory.buffer,a.md_framebuffer_ptr(),1024).slice();
 assert.equal(frame.length,1024);assert.deepEqual(Buffer.from(frame),native.subarray(i*1024,(i+1)*1024));
 a.md_render();assert.deepEqual(new Uint8Array(a.memory.buffer,a.md_framebuffer_ptr(),1024),frame);
}
// Layout invariants (v2 geometry: tiles at x = 20 + 27*column, 24x19, rows at y = 11 and 39). The page dials, LFO, SEQ and toast frames are
// compared against the JS reference by playground/tools/parity.mjs and simulator/tests/display_pages.mjs; the fixtures here carry old state
// versions, so they exercise the base frame.
const pixel=(frame,x,y)=>(frame[(y>>3)*128+x]>>(y&7))&1;
const frame=i=>native.subarray(i*1024,(i+1)*1024);
const tile=(x,y)=>x>=20&&(x-20)%27<24&&((y>=11&&y<30)||(y>=39&&y<58));
for(let view=6;view<=14;view++)for(let value=0;value<128;value++){
 const index=extraStart+(view-6)*256+value*2,plain=frame(index),locked=frame(index+1);
 const count=view===6?7:view===11?2:8;
 for(let y=0;y<64;y++)for(let x=0;x<128;x++){
  const control=Math.floor((x-20)/27)+(y>=39?4:0);
  const mixerColumn=(view===9||view===10)&&x>=22&&x<=126&&(x-22)%14<5&&y>=15&&y<57;
  const inverted=view===9||view===10?mixerColumn:tile(x,y)&&control<count;
  assert.equal(pixel(plain,x,y)^pixel(locked,x,y),+inverted,`view ${view}: locks invert only the owning graph or mixer bar`);
 }
}
for(let value=0;value<128;value++)for(const start of [ampStyleStart,filterStart]){
 const plain=frame(start+value*2),locked=frame(start+value*2+1);
 for(let y=0;y<64;y++)for(let x=0;x<128;x++){
  assert.equal(pixel(plain,x,y)^pixel(locked,x,y),+tile(x,y),'exact 24x19 lock tiles');
  const pair=start===filterStart&&x>=20&&x<72&&y>=39&&y<58;
  if(!tile(x,y)&&!pair&&y>=8&&y<30)assert.equal(pixel(plain,x,y),pixel(frame(start),x,y),'dial animation stays in tiles');
 }
}
for(let i=0;i<8;i++){
 const crop=f=>Array.from({length:19*24},(_,n)=>pixel(f,20+(i%4)*27+n%24,(i<4?11:39)+Math.floor(n/24)));
 assert.notDeepEqual(crop(frame(filterStart)),crop(frame(filterStart+254)),`control ${i} animates`);
}
const amfCaption=f=>Array.from({length:24*5},(_,n)=>pixel(f,20+n%24,59+Math.floor(n/24)));
assert.deepEqual(amfCaption(frame(amfLabelStart)),amfCaption(frame(amfLabelStart+1)),'idle AMF label ignores Hz/division setting');
assert.notDeepEqual(amfCaption(frame(amfLabelStart)),amfCaption(frame(amfLabelStart+2)),'edited AMF shows Hz');
console.log(`PASS: ${states.length} deterministic native/WASM frames match byte-for-byte; guards + ASan/UBSan; no WASM imports; both machine inventories.`);

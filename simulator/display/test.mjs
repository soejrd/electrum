import fs from 'node:fs';
import assert from 'node:assert/strict';
import {execFileSync} from 'node:child_process';
import {fileURLToPath} from 'node:url';
import path from 'node:path';
const here=path.dirname(fileURLToPath(import.meta.url));
const fixtures=JSON.parse(fs.readFileSync(path.join(here,'fixtures.json')));
function pack(s){const b=new Uint8Array(54);b.set([s.v,+s.connected,s.track,s.machineId,+s.playing,s.selectedValue,s.selectedParameter,s.editStep,+s.locksEnabled,s.lockMask]);b[10]=s.bpmTenths&255;b[11]=s.bpmTenths>>8;b.set(s.base,12);b.set(s.stored,20);b.set(s.effective,28);b.set(s.levels,36);b[39]=s.loopBar;b[40]=s.viewId??0;b[41]=s.pickerFolder??255;b[42]=s.pickerCursor??0;b[43]=s.pickerFamily??0;b[44]=s.pickerColumn??0;b[45]=s.windowId??0;b[46]=(s.muteMask??0)&255;b[47]=(s.muteMask??0)>>8;b[48]=(s.pendingMuteMask??0)&255;b[49]=(s.pendingMuteMask??0)>>8;for(let i=0;i<2;i++){const hz=s.filterHz?.[i]??0;b[50+i*2]=hz&255;b[51+i*2]=hz>>8;}return b;}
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
let seed=0x12345678;
for(let n=0;n<1000;n++){const b=new Uint8Array(54);for(let i=0;i<54;i++){seed=(Math.imul(seed,1664525)+1013904223)>>>0;b[i]=seed>>>24;}if(n%3){b[0]=2;b[1]=1;b[3]=n%2?32:17;}states.push(b);}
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
 new Uint8Array(a.memory.buffer,a.md_state_ptr(),54).set(states[i]);a.md_render();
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
const amfCaption=f=>Array.from({length:24*5},(_,n)=>pixel(f,26+n%24,59+Math.floor(n/24)));
assert.deepEqual(amfCaption(frame(amfLabelStart)),amfCaption(frame(amfLabelStart+1)),'idle AMF label ignores Hz/division setting');
assert.notDeepEqual(amfCaption(frame(amfLabelStart)),amfCaption(frame(amfLabelStart+2)),'edited AMF shows Hz');
// 1/16: four glyphs at advance 5, start x=29. Slash is glyph two.
for(const [row,bits] of [1,2,2,4,8].entries())for(let col=0;col<4;col++)
 assert.equal(pixel(frame(amfLabelStart+3),34+col,59+row),1-((bits>>(3-col))&1),'division slash is rendered in the inverted readout');
const tile=(x,y)=>x>=26 && x<128 && (x-26)%26<24 &&
 ((y>=11 && y<30)||(y>=39 && y<58));
for(let value=0;value<128;value++){
 const plain=frame(ampStyleStart+value*2),locked=frame(ampStyleStart+value*2+1);
 for(let y=0;y<64;y++)for(let x=0;x<128;x++){
  assert.equal(pixel(plain,x,y)^pixel(locked,x,y),+tile(x,y),'AMP lock inversion stays in tiles');
  if(!tile(x,y)&&y<30)assert.equal(pixel(plain,x,y),pixel(frame(ampStyleStart),x,y),'AMP dial animation stays in tiles');
 }
 const thumb=104+4+(value%3)*6;
 assert.equal(pixel(plain,thumb,17),1,'TYPE thumb follows the supplied switch');
 assert.equal(pixel(plain,108,15),1,'supplied switch top rail');
}
for(let value=0;value<128;value++){
 const plain=frame(filterStart+value*2),locked=frame(filterStart+value*2+1);
 for(let y=0;y<64;y++)for(let x=0;x<128;x++){
  assert.equal(pixel(plain,x,y)^pixel(locked,x,y),+tile(x,y),'exact 24x19 lock tiles');
  const pair=x>=26 && x<76 && y>=39 && y<58;
  if(!tile(x,y) && !pair)assert.equal(pixel(plain,x,y),pixel(frame(filterStart),x,y),'animation stays in tiles');
 }
}
for(let i=0;i<8;i++){
 const crop=f=>Array.from({length:19*24},(_,n)=>pixel(f,26+(i%4)*26+n%24,(i<4?11:39)+Math.floor(n/24)));
 assert.notDeepEqual(crop(frame(filterStart)),crop(frame(filterStart+254)),`control ${i} animates`);
}
// Bipolar center is exactly vertical, while the minus/plus marks stay fixed.
const neutral=frame(filterStart+64*2);
for(const x of [104]){
 for(let y=40;y<=48;y++)assert.equal(pixel(neutral,x+12,y),1);
 assert.equal(pixel(neutral,x+1,54),1);assert.equal(pixel(neutral,x+22,53),1);
}
// Shared graph reacts independently to both values; locks invert only their slot.
for(let combination=0;combination<16;combination++){
 const plain=frame(pairStart+combination*4);
 for(let lock=1;lock<4;lock++){
  const locked=frame(pairStart+combination*4+lock);
  for(let y=0;y<64;y++)for(let x=0;x<128;x++){
   const inverted=y>=39 && y<58 &&
    (((lock&1)!==0 && x>=26 && x<50)||((lock&2)!==0 && x>=52 && x<76));
   assert.equal(pixel(plain,x,y)^pixel(locked,x,y),+inverted,'independent paired locks');
  }
 }
}
assert.notDeepEqual(frame(pairStart),frame(pairStart+4*4),'WIDTH changes shared graph');
assert.notDeepEqual(frame(pairStart),frame(pairStart+4*4*4),'BASE changes shared graph');
// Supplied default artwork: BASE=0 / WIDTH=127 retains two inset guides,
// a horizontal passband and full diagonal shoulders, rather than vertical edges.
const defaultPair=frame(pairStart+3*4);
for(const x of [12,38])for(const y of [3,5,9,11,13,15])
 assert.equal(pixel(defaultPair,26+x,39+y),1,'default cutoff guides match reference');
for(let x=12;x<=38;x++)assert.equal(pixel(defaultPair,26+x,46),1,'default flat passband');
assert.equal(pixel(defaultPair,28,47),0,'left shoulder does not collapse against frame');
assert.equal(pixel(defaultPair,73,47),0,'right shoulder does not collapse against frame');
assert.equal(pixel(frame(pairStart+12*4),28,55),0,'no horizontal tail before the left shoulder');
assert.equal(pixel(frame(pairStart),73,55),0,'no horizontal tail after the right shoulder');
// Every BASE/WIDTH combination keeps its guides and slopes inset. This catches
// shoulder collapse at intermediate values as well as the default endpoints.
const pairState=states[pairStart].slice();
const inputBytes=new Uint8Array(a.memory.buffer,a.md_state_ptr(),54);
const outputBytes=new Uint8Array(a.memory.buffer,a.md_framebuffer_ptr(),1024);
for(let base=0;base<128;base++)for(let width=0;width<128;width++){
 pairState[32]=base;pairState[33]=width;inputBytes.set(pairState);a.md_render();
 let guides=0;
 for(let x=2;x<48;x++)if(pixel(outputBytes,26+x,42)){
  assert(x>=12 && x<=38,'cutoff guide leaves room for diagonal shoulder');guides++;
 }
 assert(guides>=1 && guides<=2);
 assert.equal(pixel(outputBytes,28,47),0,'left shoulder remains diagonal');
 assert.equal(pixel(outputBytes,73,47),0,'right shoulder remains diagonal');
}
// The actual application metadata must match the generated renderer table.
for(let value=0;value<128;value++){
 const plain=frame(resonatorStart+value*2),locked=frame(resonatorStart+value*2+1);
 for(let y=0;y<64;y++)for(let x=0;x<128;x++){
  const active=tile(x,y);
  assert.equal(pixel(plain,x,y)^pixel(locked,x,y),+active,'active resonator locks invert 24x19 tiles');
  if(!tile(x,y) && !(x>=26&&x<50&&y>=59))assert.equal(pixel(plain,x,y),pixel(frame(resonatorStart),x,y),'resonator artwork stays inside tiles');
 }
 const model=Math.floor(value*4/127);
 for(let i=0;i<4;i++){
  const x=26+7+(i%2)*10,y=39+5+Math.floor(i/2)*9;
  assert.equal(pixel(plain,x,y),1,'four visible model dots');
  assert.equal(pixel(plain,x+1,y),+(model===i+1),'only selected model dot is enlarged');
 }
}
for(let i=0;i<8;i++){
 const crop=f=>Array.from({length:24*19},(_,n)=>pixel(f,26+i%4*26+n%24,(i<4?11:39)+Math.floor(n/24)));
 assert.notDeepEqual(crop(frame(resonatorStart)),crop(frame(resonatorStart+254)),`resonator control ${i} animates`);
}
// TUNE center, pickup endpoints, and actual model modes including OFF.
for(let y=13;y<=20;y++)assert.equal(pixel(frame(resonatorStart+64*2),38,y),1);
assert.equal(pixel(frame(resonatorStart),108,40),1);
assert.equal(pixel(frame(resonatorStart+254),124,40),1);
// Named selectors show the same fitted text before and after edit highlight.
for(let type=0;type<5;type++)for(let y=58;y<64;y++)for(let x=26;x<50;x++)
 assert.equal(pixel(frame(namedStart+type*2),x,y)^pixel(frame(namedStart+type*2+1),x,y),1,'persistent enum names');
for(let control=0;control<2;control++)for(let i=0;i<4;i++)
 assert.notDeepEqual(frame(hzStart+control*5+i),frame(hzStart+control*5+i+1),'frequency readouts change with supplied Hz');
// Exercise the actual browser byte adapter, including legacy zero extension.
const originalFetch=globalThis.fetch;
let browser;
try {
 globalThis.fetch=async url=>{assert.equal(fileURLToPath(url),path.join(here,'source.wasm'));return {arrayBuffer:async()=>wasmBytes};};
 browser=await import('./browser.js');
} finally {globalThis.fetch=originalFetch;}
const packed=browser.packState({...fixtures[0].state,v:5,viewId:3,filterHz:[65,14700]});
assert.equal(packed.length,54);assert.deepEqual([...packed.slice(50)],[65,0,108,57]);
assert.deepEqual(Buffer.from(browser.renderBytes(states[hzStart])),frame(hzStart));
assert.deepEqual(Buffer.from(browser.renderBytes(states[0].slice(0,50))),frame(0));
const metadata=fs.readFileSync(path.join(here,'metadata.h'),'utf8');
const voices=JSON.parse(fs.readFileSync(path.join(here,'../../firmware/voices.json'))).buildable;
for(const suffix of ['EFM_BD','TRX_SD'])for(const label of voices.find(v=>v.sc_suffix===suffix).controls)assert(metadata.includes('"'+label+'"'));
console.log(`PASS: ${states.length} deterministic native/WASM frames match byte-for-byte; guards + ASan/UBSan; no WASM imports; both machine inventories.`);

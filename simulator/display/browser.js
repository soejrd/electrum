// Thin platform adapter. All glyphs, layout, indicators and pixels come from C.
const {instance} = await WebAssembly.instantiate(await (await fetch(new URL('./source.wasm', import.meta.url))).arrayBuffer());
const api = instance.exports;
export function packState(state) {
  const bytes = new Uint8Array(87);
  if (!state) { bytes[0]=2; return bytes; }
  bytes.set([state.v, +state.connected, state.track, state.machineId, +state.playing,
    state.selectedValue, state.selectedParameter, state.editStep, +state.locksEnabled, state.lockMask]);
  bytes[10]=state.bpmTenths&255; bytes[11]=state.bpmTenths>>8;
  bytes.set(state.base,12); bytes.set(state.stored,20); bytes.set(state.effective,28);
  bytes.set(state.levels,36); bytes[39]=state.loopBar; bytes[40]=state.viewId??0; bytes[41]=state.pickerFolder??255; bytes[42]=state.pickerCursor??0; bytes[43]=state.pickerFamily??0; bytes[44]=state.pickerColumn??0; bytes[45]=state.windowId??0; bytes[46]=(state.muteMask??0)&255; bytes[47]=(state.muteMask??0)>>8; bytes[48]=(state.pendingMuteMask??0)&255; bytes[49]=(state.pendingMuteMask??0)>>8;
  for(let i=0;i<2;i++){const hz=state.filterHz?.[i]??0;bytes[50+i*2]=hz&255;bytes[51+i*2]=hz>>8;}
  if(state.v>=6)for(let i=0;i<32&&i<(state.patternName??'').length;i++)bytes[54+i]=state.patternName.charCodeAt(i);
  return bytes;
}
export function renderBytes(bytes) {
  if (![40,41,43,45,50,54,87].includes(bytes.length)) throw new Error('Invalid display state length');
  const input=new Uint8Array(api.memory.buffer,api.md_state_ptr(),87);input.fill(0);input.set(bytes);
  const result=api.md_render();
  if (result<0) throw new Error(`Invalid SOURCE state (${result})`);
  return new Uint8Array(api.memory.buffer,api.md_framebuffer_ptr(),1024).slice();
}
export function paint(canvas,frame) {
  const ctx=canvas.getContext('2d');ctx.imageSmoothingEnabled=false;
  const image=ctx.createImageData(128,64);
  for(let y=0;y<64;y++)for(let x=0;x<128;x++) {
    const color=(frame[(y>>3)*128+x]>>(y&7))&1?255:0,index=(y*128+x)*4;
    image.data[index]=image.data[index+1]=image.data[index+2]=color;image.data[index+3]=255;
  }
  ctx.putImageData(image,0,0);
}
export function renderDisplay(state,canvases) {
  const bytes=renderBytes(packState(state));
  for (const canvas of canvases) paint(canvas,bytes);
}

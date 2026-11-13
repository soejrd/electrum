// Thin platform adapter. All glyphs, layout, indicators and pixels come from C.
const {instance} = await WebAssembly.instantiate(await (await fetch(new URL('./source.wasm', import.meta.url))).arrayBuffer());
const api = instance.exports;
export function packState(state) {
  const bytes = new Uint8Array(41);
  if (!state) { bytes[0]=2; return bytes; }
  bytes.set([state.v, +state.connected, state.track, state.machineId, +state.playing,
    state.selectedValue, state.selectedParameter, state.editStep, +state.locksEnabled, state.lockMask]);
  bytes[10]=state.bpmTenths&255; bytes[11]=state.bpmTenths>>8;
  bytes.set(state.base,12); bytes.set(state.stored,20); bytes.set(state.effective,28);
  bytes.set(state.levels,36); bytes[39]=state.loopBar; bytes[40]=state.viewId??0;
  return bytes;
}
export function renderBytes(bytes) {
  if (bytes.length!==40 && bytes.length!==41) throw new Error('SOURCE state must be 40 bytes');
  new Uint8Array(api.memory.buffer,api.md_state_ptr(),41).set(bytes);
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

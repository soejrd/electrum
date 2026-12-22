// Thin platform adapter. All glyphs, layout, indicators and pixels come from C.
const {instance} = await WebAssembly.instantiate(await (await fetch(new URL('./source.wasm', import.meta.url))).arrayBuffer());
const api = instance.exports;
export const STATE_BYTES = 133;
export function packState(state) {
  const bytes = new Uint8Array(STATE_BYTES);
  if (!state) { bytes[0]=2; return bytes; }
  bytes.set([state.v, +state.connected, state.track, state.machineId, +state.playing,
    state.selectedValue, state.selectedParameter, state.editStep, +state.locksEnabled, state.lockMask]);
  bytes[10]=state.bpmTenths&255; bytes[11]=state.bpmTenths>>8;
  bytes.set(state.base,12); bytes.set(state.stored,20); bytes.set(state.effective,28);
  bytes.set(state.levels,36); bytes[39]=state.loopBar; bytes[40]=state.viewId??0; bytes[41]=state.pickerFolder??255; bytes[42]=state.pickerCursor??0; bytes[43]=state.pickerFamily??0; bytes[44]=state.pickerColumn??0; bytes[45]=state.windowId??0; bytes[46]=(state.muteMask??0)&255; bytes[47]=(state.muteMask??0)>>8; bytes[48]=(state.pendingMuteMask??0)&255; bytes[49]=(state.pendingMuteMask??0)>>8;
  for(let i=0;i<2;i++){const hz=state.filterHz?.[i]??0;bytes[50+i*2]=hz&255;bytes[51+i*2]=hz>>8;}
  if(state.v>=6)for(let i=0;i<32&&i<(state.patternName??'').length;i++)bytes[54+i]=state.patternName.charCodeAt(i);
  // v6 extension (display/source.h): frame time for animated dials, LFO hints, SEQ page fields and the toast.
  const t=Math.round(state.timeMs??0)&0xffffff;bytes[87]=t&255;bytes[88]=(t>>8)&255;bytes[89]=t>>16;
  bytes[90]=(state.destHot?1:0)|(state.phaseHot?2:0);
  bytes[92]=state.seqMode??0;bytes[93]=state.seqSel??255;bytes[94]=state.seqLive??0;bytes[95]=state.seqPick??0;
  bytes[96]=state.seqPickFolder??0;bytes[97]=state.seqPickItem??0;bytes[98]=state.seqPickColumn??0;
  const age=Math.min(65535,state.toastAge??0);bytes[99]=state.toast??0;bytes[100]=age&255;bytes[101]=age>>8;
  (state.seqValues??[]).slice(0,4).forEach((v,i)=>{bytes[102+i]=v;});
  bytes[107]=state.winScope??0;bytes[108]=state.winTrack??0;bytes[109]=state.winCursor??0;bytes[110]=state.winLevel??0;
  bytes[111]=(state.winSteps??0)&255;bytes[112]=(state.winSteps??0)>>8;bytes[113]=(state.winOwn??0)&255;bytes[114]=(state.winOwn??0)>>8;
  const wage=Math.min(65535,state.winAge??65535);bytes[115]=wage&255;bytes[116]=wage>>8;
  for(let i=0;i<16;i++)bytes[117+i]=state.winValues?.[i]??255;
  if(state.windowId===1){const other=state.otherMuteMask??0;bytes[107]=state.muteMode??0;bytes[108]=other&255;bytes[109]=other>>8;}
  // Picker YES flash (view 2), BURST boot clock (view 16) and SETTINGS (view 17) reuse the SEQ / window bytes of other views.
  bytes[91]=state.pickerFlash??255;
  if(state.viewId===16){const ms=Math.min(65535,state.bootMs??0);bytes[92]=ms&255;bytes[93]=ms>>8;}
  if(state.viewId===17){
    bytes[92]=state.setScreen??0;bytes[93]=state.setCursor??0;bytes[94]=state.setFirst??0;bytes[95]=state.setConfirm?1:0;bytes[96]=state.setOk?1:0;
    bytes[97]=state.setPicker??0;bytes[98]=state.setBoot??0;
    for(let i=0;i<12;i++)bytes[107+i]=(state.name??'').charCodeAt(i)||32;
    bytes[119]=state.nameSpin??0;bytes[120]=state.nameSpinAge??255;bytes[121]=state.nameScrambleAge??255;
    bytes[122]=state.setDisplay??4;bytes[123]=state.setSaver??0;bytes[124]=state.setLeds??4;bytes[125]=state.setColours??0;
    bytes[126]=state.slideDir??0;bytes[127]=state.slideAge??255;bytes[128]=state.slideScreen??0;bytes[129]=state.slideCursor??0;bytes[130]=state.slideFirst??0;
  }
  // Projects and presets (display/source.h): five visible rows of a long list, reusing bytes that these views do not draw.
  if(state.viewId===17||state.viewId===18){
    for(let i=0;i<60;i++)bytes[i<24?12+i:26+i]=(state.rowText?.[Math.floor(i/12)]??'').charCodeAt(i%12)||32;
    for(let r=0;r<5;r++)bytes[102+r]=state.rowFlags?.[r]??0;
    bytes[131]=state.browseMode??0;bytes[132]=state.projects??0;
    if(state.viewId===17&&state.setScreen===3)bytes[94]=state.nameTitle??0;
  }
  if(state.viewId===18){
    const c=state.listCursor??0,f=state.listFirst??0,n=state.listCount??0;
    bytes[92]=c&255;bytes[93]=c>>8;bytes[94]=f&255;bytes[97]=f>>8;bytes[95]=state.setConfirm?1:0;bytes[96]=state.setOk?1:0;
    if(state.setConfirm)for(let i=0;i<12;i++)bytes[107+i]=(state.name??'').charCodeAt(i)||32;
    else{bytes[108]=n&255;bytes[109]=n>>8;}
  }
  return bytes;
}
export function renderBytes(bytes) {
  if (![40,41,43,45,50,54,87,107,133].includes(bytes.length)) throw new Error('Invalid display state length');
  const input=new Uint8Array(api.memory.buffer,api.md_state_ptr(),STATE_BYTES);input.fill(0);input.set(bytes);
  const result=api.md_render();
  if (result<0) throw new Error(`Invalid SOURCE state (${result})`);
  return new Uint8Array(api.memory.buffer,api.md_framebuffer_ptr(),1024).slice();
}
// OLED look (as in the playground): amber pixels with a thin gap and a soft glow. The canvas is drawn at 8x and scaled down by CSS.
const SCALE=8,AMBER='#ffb23f';let lit=null;
export function paint(canvas,frame) {
  const w=128*SCALE,h=64*SCALE;
  if(canvas.width!==w||canvas.height!==h){canvas.width=w;canvas.height=h;canvas.style.imageRendering='auto';}
  lit??=document.createElement('canvas');lit.width=w;lit.height=h;
  const g=lit.getContext('2d'),gap=Math.max(1,Math.round(SCALE/6)),size=SCALE-gap;
  g.clearRect(0,0,w,h);g.fillStyle=AMBER;
  for(let y=0;y<64;y++){const row=(y>>3)*128,bit=y&7;for(let x=0;x<128;x++)if((frame[row+x]>>bit)&1)g.fillRect(x*SCALE,y*SCALE,size,size);}
  const ctx=canvas.getContext('2d');ctx.fillStyle='#000';ctx.fillRect(0,0,w,h);
  ctx.filter=`blur(${SCALE*.9}px)`;ctx.globalAlpha=.55;ctx.drawImage(lit,0,0);
  ctx.filter='none';ctx.globalAlpha=1;ctx.drawImage(lit,0,0);
}
export function renderDisplay(state,canvases) {
  const bytes=renderBytes(packState(state));
  for (const canvas of canvases) paint(canvas,bytes);
}

import {renderDisplay} from './display/browser.js';
import {connectPanel} from './connection.js';
import {controls,leds,geometry,pageLed} from './manifest.js';
const $=s=>document.querySelector(s),panel=$('#panel');
const held=new Map();let seq=0,cancelling=false;
const elements=new Map();
// SEQ page, ACCENT and SLIDE windows live in the firmware core; the panel only sends the inputs and shows the display state.
function emit(event){const e={v:1,seq:++seq,...event};window.dispatchEvent(new CustomEvent('controller-input',{detail:e}));draw();}
function button(id,source,down){let sources=held.get(id);if(down){if(!sources){sources=new Set();held.set(id,sources);}if(sources.has(source))return;const first=!sources.size;sources.add(source);if(first)emit({type:'button',id,down:true});}else if(sources?.delete(source)&&!sources.size){held.delete(id);emit({type:'button',id,down:false,cancelled:cancelling});}refresh();}
function refresh(){for(const c of controls)elements.get(c.id)?.classList.toggle('down',held.has(c.kind==='encoder'?`${c.id}-push`:c.id));}
function releaseAll(){window.dispatchEvent(new Event('controller-release'));cancelling=true;for(const [id,sources] of [...held])for(const source of [...sources])button(id,source,false);cancelling=false;}
const DETENT_PX=40;let master=.5;
function turn(c,delta){if(c.kind==='analog'){master=Math.max(0,Math.min(1,master+delta*.01));emit({type:'analog',id:c.id,value:Number(master.toFixed(2))});}else emit({type:'encoder',id:c.id,delta});}
for(const c of controls){const el=document.createElement('button');el.className=`hit ${c.rect?'rect':''}`;el.dataset.id=c.id;el.setAttribute('aria-label',c.label);el.title=c.label;Object.assign(el.style,{left:`${c.x/21.5}%`,top:`${c.y/11.1}%`,width:`${c.width/21.5}%`,height:`${c.height/11.1}%`});const tag=document.createElement('span');tag.className='tag';tag.textContent=c.id;el.append(tag);panel.append(el);elements.set(c.id,el);
 const id=c.kind==='encoder'?`${c.id}-push`:c.id;
 el.addEventListener('pointerdown',e=>{if(e.button!==0)return;el.focus({preventScroll:true});if(c.kind==='analog')return;el.setPointerCapture(e.pointerId);button(id,`pointer:${e.pointerId}`,true);});
 el.addEventListener('pointerup',e=>button(id,`pointer:${e.pointerId}`,false));
 for(const type of ['pointercancel','lostpointercapture'])el.addEventListener(type,e=>{if(held.get(id)?.has(`pointer:${e.pointerId}`))releaseAll();});
 if(c.kind!=='button'){let acc=0,last=0,lastDetent=0;el.addEventListener('wheel',e=>{e.preventDefault();
  // Trackpads send dozens of small events plus inertia: collect pixels, turn one detent per DETENT_PX, at most one per 40 ms, and forget leftovers after a pause.
  const now=performance.now();if(now-last>250)acc=0;last=now;
  acc+=e.deltaY*(e.deltaMode===1?16:1);
  if(Math.abs(acc)>=DETENT_PX&&now-lastDetent>=40){turn(c,acc>0?1:-1);acc=0;lastDetent=now;}else if(Math.abs(acc)>=DETENT_PX*2)acc=0;},{passive:false});}
 el.addEventListener('keydown',e=>{if(['ArrowLeft','ArrowRight'].includes(e.code)&&c.kind!=='button'){e.preventDefault();turn(c,e.code==='ArrowRight'?1:-1);}if(['Space','Enter'].includes(e.code)&&c.kind!=='analog'){e.preventDefault();if(!e.repeat)button(id,`focus:${e.code}`,true);}});
 el.addEventListener('keyup',e=>{if(['Space','Enter'].includes(e.code)){e.preventDefault();button(id,`focus:${e.code}`,false);}});
 el.addEventListener('blur',()=>{if([...held.get(id)||[]].some(source=>source.startsWith('focus:')))releaseAll();});
}
const keys=Object.fromEntries([...Array.from({length:8},(_,i)=>[`Digit${i+1}`,`step-${i+1}`]),...['Q','W','E','R','T','Y','U','I'].map((k,i)=>[`Key${k}`,`step-${i+9}`]),['ShiftLeft','shift'],['ShiftRight','shift']]);
window.addEventListener('keydown',e=>{if(e.target.matches('input,select,textarea'))return;if(keys[e.code]){e.preventDefault();if(!e.repeat)button(keys[e.code],`key:${e.code}`,true);}});
window.addEventListener('keyup',e=>{if(keys[e.code])button(keys[e.code],`key:${e.code}`,false);});
window.addEventListener('blur',releaseAll);window.addEventListener('pagehide',releaseAll);document.addEventListener('visibilitychange',()=>{if(document.hidden)releaseAll();});
// Any future adapter must invoke this same release path when it disconnects.
window.addEventListener('controller-disconnect',releaseAll);

for(const l of leds){if(l.id==='led-record'){const mask=document.createElement('div');mask.className='led-mask';mask.style.left=`${l.x/21.5}%`;mask.style.top=`${l.y/11.1}%`;panel.append(mask);}const el=document.createElement('div');el.className='led';el.title=l.id;el.dataset.id=l.id;el.style.left=`${l.x/21.5}%`;el.style.top=`${l.y/11.1}%`;panel.append(el);}
let state=null;
// Hints the C renderer cannot derive from one frame: the LFO destination list opens while DEST turns, the phase value while PHASE turns.
let lastLfo=null,destAt=-1e9,phaseAt=-1e9;
function lfoHints(d,now){
 if(!d||(d.viewId!==7&&d.viewId!==8)){lastLfo=null;return {};}
 const e=i=>d.selectedParameter===i?d.selectedValue:d.effective[i];
 if(lastLfo&&lastLfo.view===d.viewId){if(e(3)!==lastLfo.dest)destAt=now;if(e(5)!==lastLfo.phase)phaseAt=now;}
 lastLfo={view:d.viewId,dest:e(3),phase:e(5)};
 return {destHot:now-destAt<1200,phaseHot:now-phaseAt<1200};
}
// Storage notices (SAVED, RELOADED, ...) show as toasts: the firmware keeps window 3 open until the next input, the panel shows 1.5 s of toast and no window.
let noticeKey=null,noticeAt=-1e9;
function draw(){
 const now=performance.now();let d=state?.display;
 if(d&&d.windowId===3){const key=`${d.pendingMuteMask}`;if(noticeKey!==key){noticeKey=key;noticeAt=now;}d={...d,windowId:0,toast:5+(d.pendingMuteMask&7),toastAge:Math.round(now-noticeAt)};}else noticeKey=null;
 if(d){d={...d,timeMs:now,...lfoHints(d,now)};}
 renderDisplay(d,[$('#display')]);
}
setInterval(draw,33);

function render(snapshot){
 state=snapshot;draw();
 for(const el of document.querySelectorAll('.led')){el.style.setProperty('--led','#202422');el.style.opacity='1';el.style.boxShadow='none';}
 const led=(id,color)=>{const el=document.querySelector(`.led[data-id="${id}"]`);if(el){el.style.setProperty('--led',color);el.style.boxShadow=`0 0 8px ${color}`;}};
 if(!state)return;
 const track=state.tracks[state.viewTrack],edit=state.editStep<0?null:state.editStep;
 if(state.recording||state.page==='seq')track.steps.forEach((step,i)=>{let color=step.trig?'#69e4ac':'#202422';if(Object.keys(step.locks).length&&step.trig)color=state.lockEnabled?'#eebc61':'#8b8070';if(state.playhead===i)color='#f9ffff';led(`led-step-${i+1}`,color);});
 else state.trackHits.forEach((hit,i)=>led(`led-step-${i+1}`,hit?'#f9ffff':'#202422'));
 led('led-record',state.recording?'#ff3f3f':'#202422');
 led(pageLed(state.page),'#69e4ac');led(`led-bank-${state.selectedTrack+1}`,'#69e4ac');

}
connectPanel(render,()=>window.dispatchEvent(new Event('controller-disconnect')));
new ResizeObserver(()=>{const box=$('#display-opening').getBoundingClientRect();const scale=Math.max(1,Math.floor(Math.min(box.width/128,box.height/64)));Object.assign($('#display').style,{width:`${128*scale}px`,height:`${64*scale}px`});}).observe(panel);draw();

const stateSession=crypto.randomUUID(),slots=$('#state-slots'),status=$('#state-status');
async function stateRequest(op,event={}){
 const response=await fetch('/api/'+op,{method:'POST',headers:{'Content-Type':'application/json'},body:JSON.stringify({session:stateSession,event})});
 const result=await response.json();if(!response.ok)throw Error(result.error||'State operation failed');return result;
}
async function refreshStates(){
 try{const data=await stateRequest('test_states');slots.replaceChildren();
 for(let slot=0;slot<8;slot++){
  const item=data.slots[slot],group=document.createElement('div');group.className='test-slot';
  const load=document.createElement('button');load.textContent=item?`${slot+1} · ${item}`:`${slot+1} · Empty`;load.disabled=!item;
  load.onclick=()=>runState('test_load',slot);
  const save=document.createElement('button');save.textContent='Save current';save.title=`Save current pattern to slot ${slot+1}`;
  save.onclick=()=>{if(!item||confirm(`Replace test state ${slot+1}?`))runState('test_save',slot);};
  group.append(load,save);slots.append(group);
 }
 }catch(error){status.textContent=error.message;}
}
async function runState(op,slot){
 for(const button of slots.querySelectorAll('button'))button.disabled=true;
 releaseAll();try{await stateRequest(op,{slot});status.textContent=op==='test_save'?`Saved state ${slot+1}`:`Loaded state ${slot+1}`;}
 catch(error){status.textContent=error.message;}finally{await refreshStates();}
}
refreshStates();

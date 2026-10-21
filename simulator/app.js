import {connectPanel} from './connection.js';
import {controls,leds,geometry} from './manifest.js';
const $=s=>document.querySelector(s),panel=$('#panel');
const held=new Map(),events=[];let seq=0,cancelling=false;
const elements=new Map();
function emit(event){const e={v:1,seq:++seq,...event};events.push(e);if(events.length>150)events.shift();$('#events').textContent=events.map(e=>JSON.stringify(e)).reverse().join('\n');window.dispatchEvent(new CustomEvent('controller-input',{detail:e}));draw();}
function button(id,source,down){let sources=held.get(id);if(down){if(!sources){sources=new Set();held.set(id,sources);}if(sources.has(source))return;const first=!sources.size;sources.add(source);if(first)emit({type:'button',id,down:true});}else if(sources?.delete(source)&&!sources.size){held.delete(id);emit({type:'button',id,down:false,cancelled:cancelling});}refresh();}
function refresh(){for(const c of controls)elements.get(c.id)?.classList.toggle('down',held.has(c.kind==='encoder'?`${c.id}-push`:c.id));$('#held').textContent=`Held: ${[...held.keys()].join(', ')||'none'}`;}
function releaseAll(){window.dispatchEvent(new Event('controller-release'));cancelling=true;for(const [id,sources] of [...held])for(const source of [...sources])button(id,source,false);cancelling=false;}
let master=.5;
function turn(c,delta){if(c.kind==='analog'){master=Math.max(0,Math.min(1,master+delta*.01));emit({type:'analog',id:c.id,value:Number(master.toFixed(2))});}else emit({type:'encoder',id:c.id,delta});}
for(const c of controls){const el=document.createElement('button');el.className=`hit ${c.rect?'rect':''}`;el.dataset.id=c.id;el.setAttribute('aria-label',c.label);el.title=c.label;Object.assign(el.style,{left:`${c.x/21.5}%`,top:`${c.y/11.1}%`,width:`${c.width/21.5}%`,height:`${c.height/11.1}%`});const tag=document.createElement('span');tag.className='tag';tag.textContent=c.id;el.append(tag);panel.append(el);elements.set(c.id,el);
 const id=c.kind==='encoder'?`${c.id}-push`:c.id;
 el.addEventListener('pointerdown',e=>{if(e.button!==0)return;el.focus({preventScroll:true});if(c.kind==='analog')return;el.setPointerCapture(e.pointerId);button(id,`pointer:${e.pointerId}`,true);});
 el.addEventListener('pointerup',e=>button(id,`pointer:${e.pointerId}`,false));
 for(const type of ['pointercancel','lostpointercapture'])el.addEventListener(type,e=>{if(held.get(id)?.has(`pointer:${e.pointerId}`))releaseAll();});
 if(c.kind!=='button'){el.addEventListener('wheel',e=>{e.preventDefault();if(e.deltaY)turn(c,e.deltaY<0?1:-1);},{passive:false});}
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
$('#release').onclick=releaseAll;$('#clear').onclick=()=>{events.length=0;$('#events').textContent='';};$('#regions').onchange=e=>panel.classList.toggle('identify',e.target.checked);
for(const l of leds){const el=document.createElement('div');el.className='led';el.title=l.id;el.dataset.id=l.id;el.style.left=`${l.x/21.5}%`;el.style.top=`${l.y/11.1}%`;panel.append(el);}
let state=null;
function draw(){
 const canvas=$('#display'),ctx=canvas.getContext('2d');ctx.fillStyle='#000';ctx.fillRect(0,0,128,64);ctx.fillStyle='#fff';ctx.font='8px monospace';
 if(!state){ctx.fillText('DISCONNECTED',4,14);ctx.fillText('NO LIVE STATE',4,28);}else{
  const track=state.tracks[state.viewTrack],edit=state.editStep<0?null:state.editStep;
  ctx.fillText(`T${state.viewTrack+1} ${track.machine.replace('_','-')}`,2,8);
  ctx.fillText(`${state.transport==='playing'?'PLAY':'STOP'} ${state.playhead<0?'--':String(state.playhead+1).padStart(2,'0')} ${state.lockEnabled?'LOCK':'BYP'}`,2,18);
  ctx.fillText(edit===null?'SOURCE / BASE':`SOURCE / STEP ${edit+1}`,2,28);
  track.controls.forEach((name,i)=>{const x=(i%4)*32,y=36+Math.floor(i/4)*15;ctx.fillText(name,x,y);ctx.fillText(String(state.editValues[i]),x,y+8);});
 }
 const data=ctx.getImageData(0,0,128,64);for(let i=0;i<data.data.length;i+=4){const v=data.data[i]>=128?255:0;data.data[i]=data.data[i+1]=data.data[i+2]=v;data.data[i+3]=255;}ctx.putImageData(data,0,0);$('#preview').getContext('2d').putImageData(data,0,0);
}
function render(snapshot){
 state=snapshot;draw();
 for(const el of document.querySelectorAll('.led')){el.style.setProperty('--led','#202422');el.style.opacity='1';el.style.boxShadow='none';}
 const led=(id,color)=>{const el=document.querySelector(`.led[data-id="${id}"]`);if(el){el.style.setProperty('--led',color);el.style.boxShadow=`0 0 8px ${color}`;}};
 if(!state){$('#source-state').textContent='Disconnected — displayed state is unavailable.';$('#parameters').replaceChildren();return;}
 const track=state.tracks[state.viewTrack],edit=state.editStep<0?null:state.editStep;
 track.steps.forEach((step,i)=>{let color=step.trig?'#69e4ac':'#202422';if(Object.keys(step.locks).length&&step.trig)color=state.lockEnabled?'#eebc61':'#8b8070';if(state.playhead===i)color='#f9ffff';led(`led-step-${i+1}`,color);});
 led('led-page-2','#69e4ac');led(`led-bank-${state.selectedTrack+1}`,'#69e4ac');led('led-mode-left',state.lockEnabled?'#69e4ac':'#ef9768');
 $('#source-state').textContent=`Track ${state.viewTrack+1} · ${track.machine} · ${state.transport} · ${state.tempo} BPM · ${state.lockEnabled?'locks enabled':'LOCK BYPASS (stored locks kept)'} · ${edit===null?'base editing':`editing step ${edit+1}`}`;
 const body=$('#parameters');body.replaceChildren();
 track.controls.forEach((name,i)=>{const row=document.createElement('tr');const stored=edit===null?null:track.steps[edit].locks[String(i)];
  // The effective column is supplied by the application; no browser lock resolver.
  for(const value of ['ABCDEFGH'[i],name,track.base[i],stored??'—',state.editValues[i]]){const cell=document.createElement('td');cell.textContent=value;row.append(cell);}body.append(row);});
}
connectPanel(render,()=>window.dispatchEvent(new Event('controller-disconnect')));
new ResizeObserver(()=>{const box=$('#display-opening').getBoundingClientRect();const scale=Math.max(1,Math.floor(Math.min(box.width/128,box.height/64)));Object.assign($('#display').style,{width:`${128*scale}px`,height:`${64*scale}px`});}).observe(panel);draw();

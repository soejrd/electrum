// The drive section of the Filter A/B page. Renders the loop through both drives on every change and swaps it in place.
{
const types=['SOFT','SCRM','DIST','FUZZ','FOLD','HARD'];
const sounds=[['kick','808 kick'],['snare','Snare'],['hats','Hats'],['clap','Clap'],['tom','Tom'],['bass','Saw bass']];
const box=document.getElementById('drive'),$=q=>box.querySelector(q);
const pick=(name,list)=>`<div class="row" id="drive-${name}">${list.map((n,i)=>`<button data-i="${i}">${n}</button>`).join('')}</div>`;
const knob=(id,name,min,max,value)=>`<label class="knob" for="drive-${id}"><span>${name}</span><input type="range" id="drive-${id}" min="${min}" max="${max}" value="${value}"><output>${value}</output></label>`;
box.innerHTML=`${pick('sound',sounds.map(s=>s[1]))}${pick('type',types)}
${knob('amount','DRIVE',0,127,64)}${knob('bias','BIAS',0,127,64)}${knob('tone','TONE',0,127,64)}
<div class="row" id="drive-play"><button data-v="0" class="a">A · now</button><button data-v="1" class="b">B · new</button><button data-v="2" class="x">No drive</button><button data-v="-1">Stop</button></div>
<div class="row"><label><input type="checkbox" id="drive-match" checked> Same loudness</label><label><input type="checkbox" id="drive-blind"> Blind: hide which is which</label></div>
<div class="note" id="drive-note" role="status">Loading…</div>`;
const note=$('#drive-note'),blind=$('#drive-blind'),match=$('#drive-match');
let sound=0,type=0,heard=1,flip=false,on=false,context,x,playing=null,clips=[],timer=0;
const mark=(id,i)=>box.querySelectorAll(`#drive-${id} button`).forEach((b,n)=>b.classList.toggle('on',n===i));
const value=id=>+$('#drive-'+id).value;
const real=()=>heard<2&&blind.checked&&flip?1-heard:heard;
// Loudness as ITU-R BS.1770 weighs it.
const loud=s=>{let a=0,b=0,c=0,d=0,sum=0;for(const v of s){const y=1.5308412300503478*v+a;a=-2.6509799951547297*v+1.6636551132560204*y+b;b=1.1690790799215869*v-.7125954280732254*y;const z=y+c;c=-2*y+1.9891696736297957*z+d;d=y-.989199035787039*z;sum+=z*z;}return Math.sqrt(sum/s.length)+1e-9;};
const ready=(async()=>{
  const get=async(f)=>{const r=await fetch(f);if(!r.ok)throw Error(f);return r.arrayBuffer();};
  const [code,...files]=await Promise.all(['drive.wasm',...sounds.map(s=>s[0]+'.wav')].map(get));
  x=(await WebAssembly.instantiate(code,{})).instance.exports;
  clips=files.map(f=>Float32Array.from(new Int16Array(f,44),v=>v/32768));
  note.textContent='Press A or B to start.';
})().catch(e=>{note.textContent='Could not load '+e.message;});
function render(){
  const dry=clips[sound],n=dry.length,view=p=>new Float32Array(x.memory.buffer,p,n);
  view(x.lab_dry()).set(dry);
  x.lab_render(n,type,value('amount'),value('bias'),value('tone'));
  const parts=[view(x.lab_out(0)).slice(),view(x.lab_out(1)).slice(),dry],levels=parts.map(loud);
  const gains=match.checked?levels.map(l=>levels[2]/l):[1,1,1];
  let peak=0;parts.forEach((p,i)=>{for(const v of p)peak=Math.max(peak,Math.abs(v)*gains[i]);});
  const all=Math.min(.8,.95/peak);
  if(!blind.checked&&value('amount'))note.textContent=`Before matching, A is ${(20*Math.log10(levels[0]/levels[2])).toFixed(1)} dB and B is ${(20*Math.log10(levels[1]/levels[2])).toFixed(1)} dB against no drive.`;
  else note.textContent=blind.checked?'X and Y are shuffled. Untick Blind to see which was which.':'DRIVE at 0 is off, so A and B are the same.';
  return {parts,gains:gains.map(g=>g*all)};
}
function start(){                        // same place in the loop, 15 ms crossfade
  const {parts,gains}=render(),now=context.currentTime+.01,length=parts[2].length/44100;
  const buffer=context.createBuffer(3,parts[2].length,44100);parts.forEach((p,i)=>buffer.copyToChannel(p,i));
  const source=context.createBufferSource(),split=context.createChannelSplitter(3),out=context.createGain();
  source.channelInterpretation='discrete';source.buffer=buffer;source.loop=true;source.connect(split);
  const taps=gains.map((g,i)=>{const t=context.createGain();t.gain.value=i===real()?g:0;split.connect(t,i);t.connect(out);return t;});
  out.gain.setValueAtTime(0,now);out.gain.linearRampToValueAtTime(1,now+.015);out.connect(context.destination);
  const zero=playing?playing.zero:now,at=((now-zero)%length+length)%length;source.start(now,at);
  silence(now);playing={source,out,taps,gains,zero};
}
function silence(now){if(!playing)return;const p=playing;p.out.gain.cancelScheduledValues(now);p.out.gain.setValueAtTime(1,now);p.out.gain.linearRampToValueAtTime(0,now+.015);p.source.stop(now+.03);playing=null;}
function hear(){playing.taps.forEach((t,i)=>t.gain.setTargetAtTime(i===real()?playing.gains[i]:0,context.currentTime,.004));}
function changed(){clearTimeout(timer);timer=setTimeout(()=>{if(on)start();else if(x)render();},25);}
function stop(){on=false;if(context)silence(context.currentTime);mark('play',-1);}
const names=()=>{const b=box.querySelectorAll('#drive-play button');[['A · now','a'],['B · new','b']].forEach(([n,c],i)=>{b[i].textContent=blind.checked?'XY'[i]:n;b[i].className=blind.checked?'x':c;});mark('play',on?heard:-1);};
box.addEventListener('click',async e=>{
  const b=e.target.closest('button');if(!b)return;const row=b.parentElement.id;
  if(row==='drive-sound'){sound=+b.dataset.i;mark('sound',sound);changed();}
  else if(row==='drive-type'){type=+b.dataset.i;mark('type',type);changed();}
  else if(+b.dataset.v<0)stop();
  else{
    context??=new AudioContext({sampleRate:44100});context.resume();heard=+b.dataset.v;
    await ready;if(!x||!clips.length)return;
    window.dispatchEvent(new Event('drive-start'));
    if(on)hear();else{on=true;start();}
    mark('play',heard);
  }
});
box.addEventListener('input',e=>{if(e.target.type==='range'){e.target.nextElementSibling.textContent=e.target.value;changed();}});
match.onchange=changed;
blind.onchange=()=>{const was=flip;if(blind.checked)flip=Math.random()<.5;names();if(on)hear();if(x)render();if(!blind.checked)note.textContent=`X was ${was?'B, the new one':'A, the one you have now'}.`;};
window.addEventListener('filter-start',stop);
mark('sound',0);mark('type',0);
}

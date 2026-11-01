// Optional development test: Playwright + installed Chrome; running S2 bridge required.
const {chromium}=require('playwright');
const assert=require('node:assert/strict');
const {execFileSync}=require('node:child_process');
const fs=require('node:fs');
const url='http://127.0.0.1:8766';
const observer=crypto.randomUUID();
const pause=ms=>new Promise(r=>setTimeout(r,ms));
async function snapshot(){const r=await fetch(url+'/api/snapshot',{method:'POST',headers:{'Content-Type':'application/json'},body:JSON.stringify({session:observer})});assert(r.ok);return (await r.json()).snapshot;}
async function until(check,label){for(let i=0;i<80;i++){if(await check())return;await pause(100);}throw Error('timeout: '+label);}
(async()=>{
const browser=await chromium.launch({channel:'chrome',headless:true});
try{
const context=await browser.newContext({viewport:{width:1440,height:1150}});
let page=await context.newPage(),latest,errors=[];
function attach(p){p.on('pageerror',e=>errors.push(e.message));p.on('response',async r=>{if(r.url().includes('/api/')){try{const body=await r.json();if(body.snapshot)latest=body.snapshot;}catch{}}});}
attach(page);await page.goto(url+'/simulator/');await until(()=>latest,'connected');
const control=id=>page.locator(`.hit[data-id="${id}"]`);
const click=async id=>{await control(id).click();await pause(250);};
async function select(track){await control('track').hover();await page.mouse.down();await page.keyboard.press(String(track+1));await page.mouse.up();await until(async()=>(await snapshot()).selectedTrack===track,'track selection');}
async function detent(letter,direction=1){await control('encoder-'+letter).hover();await page.mouse.wheel(0,direction>0?80:-80);await pause(200);}
await select(0);await click('stop');if(!latest.recording)await click('record');
let before=await snapshot();
await page.keyboard.press('3');await until(async()=>(await snapshot()).tracks[0].steps[2].trig!==before.tracks[0].steps[2].trig,'track 1 trig');
assert.equal((await snapshot()).tracks[1].steps[2].trig,before.tracks[1].steps[2].trig);
await select(1);await page.keyboard.press('4');await until(async()=>(await snapshot()).tracks[1].steps[3].trig!==before.tracks[1].steps[3].trig,'track 2 trig');
let baseBefore=(await snapshot()).tracks[1].base;
for(const letter of 'abcdefgh')await detent(letter);
assert.deepEqual((await snapshot()).tracks[1].base,baseBefore.map(v=>v+1));
const display=(await snapshot()).display;assert.equal(display.machineId,17);assert.equal(display.selectedParameter,7);assert.equal(display.v,2);
assert.deepEqual((await snapshot()).tracks[0].base,before.tracks[0].base);
// Existing snare DEC lock on step 13: edit from stored value, not base.
await page.keyboard.down('t');await detent('b');await page.keyboard.up('t');await pause(200);
let s=await snapshot();assert.equal(s.tracks[1].steps[12].locks['1'],31);assert.equal(s.tracks[1].base[1],baseBefore[1]+1);assert.equal(s.tracks[1].steps[12].trig,true);
// Two held steps acquire locks without toggling their trigs.
const trig5=s.tracks[1].steps[4].trig,trig6=s.tracks[1].steps[5].trig;
await page.keyboard.down('5');await page.keyboard.down('6');await detent('a');await page.keyboard.up('5');await page.keyboard.up('6');await pause(200);
s=await snapshot();assert.equal(s.tracks[1].steps[4].locks['0'],s.tracks[1].base[0]+1);assert.equal(s.tracks[1].steps[5].locks['0'],s.tracks[1].base[0]+1);assert.equal(s.tracks[1].steps[4].trig,trig5);assert.equal(s.tracks[1].steps[5].trig,trig6);
const stored=JSON.stringify(s.tracks.map(t=>t.steps.map(s=>s.locks)));
await click('mode');await page.keyboard.down('t');await until(()=>latest.editStep===12,'held lock view');assert.equal(latest.lockEnabled,false);assert.equal(latest.editValues[1],latest.tracks[1].base[1]);assert.equal(latest.tracks[1].steps[12].locks['1'],31);assert.match(await page.locator('#source-state').textContent(),/BYPASS/);await pause(600);await page.keyboard.up('t');await click('mode');
s=await snapshot();assert.equal(JSON.stringify(s.tracks.map(t=>t.steps.map(s=>s.locks))),stored);
// Held track is captured even if selection changes mid-gesture.
await select(0);await page.keyboard.down('7');await select(1);await detent('c');await until(()=>latest.editStep===6,'captured hold');assert.equal(latest.viewTrack,0);await page.keyboard.up('7');await pause(200);s=await snapshot();assert.equal(s.tracks[0].steps[6].locks['2'],65);assert.equal(s.tracks[1].steps[6].locks['2'],undefined);
// Focus loss cancels, never commits a deferred trig toggle.
const trig8=s.tracks[1].steps[7].trig;await page.keyboard.down('8');await until(()=>latest.held.includes('step-8'),'hold before blur');await page.evaluate(()=>window.dispatchEvent(new Event('blur')));await until(()=>latest.held.length===0,'blur release');await page.keyboard.up('8');assert.equal((await snapshot()).tracks[1].steps[7].trig,trig8);
await control('step-8').hover();await page.mouse.down();await control('step-8').dispatchEvent('pointercancel',{pointerId:1});await page.mouse.up();await pause(250);assert.equal((await snapshot()).tracks[1].steps[7].trig,trig8);
// A real network outage drops held inputs, then reconnects with current state.
await page.keyboard.down('8');await until(()=>latest.held.includes('step-8'),'hold before outage');await context.setOffline(true);await until(async()=>!(await page.locator('#connection').textContent()).startsWith('Connected'),'offline status');assert.equal(await page.locator('#held').textContent(),'Held: none');await page.keyboard.up('8');await pause(2300);await context.setOffline(false);await until(async()=>(await page.locator('#connection').textContent()).startsWith('Connected'),'reconnect');await until(()=>latest.held.length===0,'reconnected hold release');assert.equal((await snapshot()).tracks[1].steps[7].trig,trig8);assert.equal(JSON.stringify(latest.tracks),JSON.stringify((await snapshot()).tracks));
// Audio continues with the entire browser page frozen and then closed.
await click('play');await until(async()=>(await snapshot()).transport==='playing','play');
execFileSync('python3',['simulator/tests/audio_probe.py','start','/tmp/md-panel-s2-probe']);
await pause(800);const start=Date.now();
const cdp=await context.newCDPSession(page);await cdp.send('Page.setWebLifecycleState',{state:'frozen'});
const bars=new Set();let positions=new Set();for(let i=0;i<8;i++){const s=await snapshot();bars.add(s.display.loopBar);positions.add(s.step);await pause(360);}assert(positions.size>=6,'clock progresses while page frozen');assert(bars.size>=2,'application eight-repetition counter progresses');
await cdp.send('Page.setWebLifecycleState',{state:'active'});await page.close();
positions=new Set();for(let i=0;i<8;i++){positions.add((await snapshot()).step);await pause(360);}assert(positions.size>=6,'clock progresses with browser closed');
execFileSync('python3',['simulator/tests/audio_probe.py','stop']);
fs.writeFileSync('/tmp/md-panel-s2-probe/phases.json',JSON.stringify({frozenMs:2880,closedMs:2880,totalMs:Date.now()-start}));
page=await context.newPage();latest=null;attach(page);await page.goto(url+'/simulator/');await until(()=>latest,'new tab reconnect');assert.equal(latest.transport,'playing');assert.equal(latest.selectedTrack,1);assert.equal(latest.tracks[1].steps[12].locks['1'],31);
await click('stop');assert.equal((await snapshot()).transport,'stopped');await click('play');assert.equal((await snapshot()).tracks[1].steps[12].locks['1'],31);await click('stop');
assert.deepEqual(errors,[]);
await page.screenshot({path:'simulator/screenshot.png',fullPage:true});
console.log('PASS: real application track/trig isolation, all 8 SOURCE parameters, stored-lock increments, multi-step holds, bypass preservation and effective feedback, captured track, blur/cancel/outage release, reconnect/new tab snapshot, transport restart preserves pattern, audio clock continues while page frozen/closed. Audio saved /tmp/md-panel-s2-probe/audio.wav for separate waveform check.');
}finally{await browser.close();}
})().catch(e=>{console.error(e);process.exitCode=1});

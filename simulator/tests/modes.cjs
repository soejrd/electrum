const {chromium}=require('playwright'),assert=require('node:assert/strict');
const pause=ms=>new Promise(r=>setTimeout(r,ms));
(async()=>{const b=await chromium.launch({channel:'chrome',headless:true});try{
const p=await b.newPage({viewport:{width:1440,height:1100}}),errors=[];p.on('pageerror',e=>errors.push(e.message));let latest;
p.on('response',async r=>{if(r.url().includes('/api/'))try{const body=await r.json();if(body.snapshot)latest=body.snapshot;}catch{}});
const wait=async f=>{for(let i=0;i<80;i++){if(await f())return;await pause(100);}throw Error('timeout');};
await p.goto('http://127.0.0.1:8766/simulator/');await wait(()=>latest);
const click=async id=>{await p.locator(`.hit[data-id="${id}"]`).click();await pause(250);};
assert.equal(latest.recording,false);const initial=JSON.stringify(latest.tracks);
await p.keyboard.press('2');await wait(()=>latest.selectedTrack===1);assert.equal(JSON.stringify(latest.tracks),initial);
await p.keyboard.down('5');await p.locator('.hit[data-id="encoder-a"]').hover();await p.mouse.wheel(0,80);await p.keyboard.up('5');await wait(()=>latest.display.selectedParameter===0);
assert.equal(latest.tracks[1].base[0],71);assert.deepEqual(latest.tracks[1].steps[4].locks,{});assert.equal(latest.editStep,-1);assert.equal(latest.display.selectedValue,71);
await pause(1300);assert.equal(latest.display.selectedParameter,0);await wait(()=>latest.display.selectedParameter===255);
await click('record');assert.equal(latest.recording,true);assert.equal(await p.locator('.led[data-id="led-record"]').evaluate(e=>e.style.getPropertyValue('--led')),'#ff3f3f');
const was=latest.tracks[1].steps[2].trig;await p.keyboard.press('3');await wait(()=>latest.tracks[1].steps[2].trig!==was);
await p.keyboard.down('5');await p.locator('.hit[data-id="encoder-b"]').hover();await p.mouse.wheel(0,80);await wait(()=>latest.tracks[1].steps[4].locks['1']===65);await p.keyboard.up('5');await wait(()=>latest.editStep===-1);assert.equal(latest.display.selectedValue,65);assert.equal(latest.tracks[1].steps[4].trig,true);
// Exiting RECORD cancels all pending step gestures; a later release cannot toggle.
await p.keyboard.down('8');await wait(()=>latest.editStep===7);const trig=latest.tracks[1].steps[7].trig;await click('record');await p.keyboard.up('8');assert.equal(latest.recording,false);assert.equal(latest.editStep,-1);assert.equal(latest.tracks[1].steps[7].trig,trig);
await p.keyboard.press('1');await wait(()=>latest.selectedTrack===0);assert.equal(latest.tracks[1].steps[4].locks['1'],65);
await click('play');await wait(()=>latest.transport==='playing');const hits=[false,false];for(let i=0;i<40;i++){latest.trackHits.forEach((hit,j)=>hits[j] ||= hit);await pause(100);}assert.deepEqual(hits,[true,true]);await click('stop');await wait(()=>latest.trackHits.every(x=>!x));
await p.locator('.hit[data-id="encoder-a"]').hover();await p.mouse.wheel(0,80);await wait(()=>latest.display.selectedParameter===0);await p.screenshot({path:'simulator/screenshot.png',fullPage:true});await wait(()=>latest.display.selectedParameter===255);
assert.deepEqual(errors,[]);console.log('PASS: default track selection/no trig edits/no p-locks, timed value labels, record toggle and LED, record trigs/locks, exit cancels held steps, stored locks preserved, real track-hit pulses for both tracks.');
}finally{await b.close();}})().catch(e=>{console.error(e);process.exit(1)});

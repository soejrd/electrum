const {chromium}=require('playwright'),assert=require('node:assert/strict');
const pause=ms=>new Promise(r=>setTimeout(r,ms));
(async()=>{const browser=await chromium.launch({channel:'chrome',headless:true});try{
const p=await browser.newPage({viewport:{width:1440,height:1100}});let state;const errors=[];p.on('pageerror',e=>errors.push(e.message));p.on('response',async r=>{if(r.url().includes('/api/'))try{const b=await r.json();if(b.snapshot)state=b.snapshot;}catch{}});
async function wait(f){for(let i=0;i<70;i++){if(f())return;await pause(100);}throw Error('timeout');}
await p.goto('http://127.0.0.1:8766/simulator/');await wait(()=>state);
const control=id=>p.locator(`.hit[data-id="${id}"]`);
await p.keyboard.press('1');await wait(()=>state.selectedTrack===0);
const base=state.tracks[0].base[0];await control('encoder-a').hover();await p.mouse.wheel(0,-80);await wait(()=>state.tracks[0].base[0]===base-1);await p.mouse.wheel(0,80);await wait(()=>state.tracks[0].base[0]===base);
await control('record').click();await wait(()=>state.recording);
assert.equal(state.tracks[0].steps[4].trig,true);assert.equal(state.tracks[0].steps[4].locks['0'],100);
await p.keyboard.down('5');await wait(()=>state.editStep===4);await pause(650);await p.keyboard.up('5');await wait(()=>state.editStep===-1);assert.equal(state.tracks[0].steps[4].trig,true);assert.equal(state.tracks[0].steps[4].locks['0'],100);
// A short disable clears all locks immediately, before re-enable.
await p.keyboard.press('5');await wait(()=>!state.tracks[0].steps[4].trig);assert.deepEqual(state.tracks[0].steps[4].locks,{});
await p.keyboard.down('5');await wait(()=>state.editStep===4);await pause(650);await p.keyboard.up('5');await wait(()=>state.editStep===-1);assert.equal(state.tracks[0].steps[4].trig,false);
await p.keyboard.press('5');await wait(()=>state.tracks[0].steps[4].trig);assert.deepEqual(state.tracks[0].steps[4].locks,{});
// Turning while held remains a lock gesture, even with a short hold.
await p.keyboard.down('5');await control('encoder-a').hover();await p.mouse.wheel(0,80);await wait(()=>state.tracks[0].steps[4].locks['0']===base+1);await p.keyboard.up('5');await wait(()=>state.editStep===-1);assert.equal(state.tracks[0].steps[4].trig,true);
await p.keyboard.down('5');await wait(()=>state.editStep===4);await pause(2100);await p.screenshot({path:'simulator/screenshot.png',fullPage:true});await p.evaluate(()=>window.dispatchEvent(new Event('blur')));await wait(()=>state.editStep===-1);
assert.equal(state.tracks[0].steps[4].locks['0'],base+1);assert.deepEqual(errors,[]);
console.log('PASS: wheel direction, long holds preserve enabled/disabled trigs and locks, short disable clears locks immediately, re-enable starts clean, short held encoder edit preserves trig.');
}finally{await browser.close();}})().catch(e=>{console.error(e);process.exit(1)});

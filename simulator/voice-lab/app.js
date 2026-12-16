// Voice lab page: knobs, hits and the A/B mix go to worklet.js; CPU is measured here.
const TRIMMED = ['TRX-OH', 'TRX-CY', 'TRX-B2', 'EFM-BD', 'EFM-RS', 'EFM-CY', 'PI-BD', 'PI-SD', 'PI-MT', 'PI-ML', 'PI-RS', 'PI-RC', 'PI-CC', 'PI-HH'];
// The voices changed in the latest round of trimming: the picker lists only these
// unless "All voices" is ticked.
const CHANGED = ['EFM-BD', 'PI-BD', 'PI-SD', 'PI-MT', 'PI-ML', 'PI-RS'];
const $ = (id) => document.getElementById(id);
const [exactBytes, trimBytes, machines] = await Promise.all([
  fetch('exact.wasm').then((r) => { if (!r.ok) throw new Error('exact.wasm missing: run npm run build'); return r.arrayBuffer(); }),
  fetch('trim.wasm').then((r) => { if (!r.ok) throw new Error('trim.wasm missing: run npm run build'); return r.arrayBuffer(); }),
  // beside the page when published on its own, else from the repository
  fetch('machines.json').then((r) => r.ok ? r.json() : fetch('/firmware/machines.json').then((q) => q.json())),
]);
const probe = (await WebAssembly.instantiate(exactBytes, {})).instance.exports;
const text = (x, ptr) => { const m = new Uint8Array(x.memory.buffer); let s = ''; for (let i = ptr; m[i]; ++i) s += String.fromCharCode(m[i]); return s; };
const voices = [];
for (let i = 0; i < probe.lab_count(); ++i) {
  const name = text(probe, probe.lab_name(i));
  const controls = Array.from({length: probe.lab_controls(i)}, (_, c) => text(probe, probe.lab_control_name(i, c)));
  const entry = machines.find((m) => m.name === name.replace('-', '_'));
  voices.push({name, controls, defaults: entry ? entry.defaults.slice(0, controls.length) : controls.map(() => 64)});
}

let node = null, ctx = null;
const state = {voice: Math.max(0, voices.findIndex((v) => v.name === CHANGED[0])), knobs: []};
const send = (m) => node && node.port.postMessage(m);

function fillPicker() {
  const all = $('all').checked;
  $('voice').replaceChildren(...voices.flatMap((v, i) => {
    if (!all && !CHANGED.includes(v.name)) return [];
    const o = document.createElement('option');
    o.value = i; o.textContent = (TRIMMED.includes(v.name) ? '● ' : '  ') + v.name;
    return [o];
  }));
  if (!all && !CHANGED.includes(voices[state.voice].name)) selectVoice(+$('voice').options[0].value);
  $('voice').value = state.voice;
}

const encoders = [];
for (let c = 0; c < 8; ++c) {
  const el = document.createElement('div');
  el.className = 'enc';
  el.innerHTML = `<svg viewBox="0 0 64 64"><circle cx="32" cy="32" r="24" fill="none" stroke="#33373d" stroke-width="6" stroke-dasharray="113 151" transform="rotate(135 32 32)"/><circle class="arc" cx="32" cy="32" r="24" fill="none" stroke="#5fb3ff" stroke-width="6" stroke-dasharray="0 151" transform="rotate(135 32 32)"/></svg><div class="name"></div><div class="value"></div>`;
  $('encoders').append(el);
  const enc = {el, arc: el.querySelector('.arc'), name: el.querySelector('.name'), value: el.querySelector('.value')};
  encoders.push(enc);
  let drag = null;
  el.addEventListener('pointerdown', (e) => { if (c >= state.knobs.length) return; drag = {y: e.clientY, v: state.knobs[c]}; el.setPointerCapture(e.pointerId); });
  el.addEventListener('pointermove', (e) => { if (drag) setKnob(c, Math.round(drag.v + (drag.y - e.clientY) / (e.shiftKey ? 8 : 2))); });
  el.addEventListener('pointerup', () => { drag = null; });
  el.addEventListener('wheel', (e) => { e.preventDefault(); if (c < state.knobs.length) setKnob(c, state.knobs[c] + (e.deltaY < 0 ? 1 : -1)); }, {passive: false});
  el.addEventListener('dblclick', () => { if (c < state.knobs.length) setKnob(c, voices[state.voice].defaults[c]); });
}
function drawKnob(c) {
  const v = voices[state.voice], enc = encoders[c];
  const used = c < v.controls.length;
  enc.el.classList.toggle('empty', !used);
  enc.name.textContent = used ? v.controls[c] : '–';
  enc.value.textContent = used ? state.knobs[c] : '';
  enc.arc.setAttribute('stroke-dasharray', `${used ? (state.knobs[c] / 127) * 113 : 0} 151`);
}
function setKnob(c, value) {
  value = Math.max(0, Math.min(127, value));
  if (value === state.knobs[c]) return;
  state.knobs[c] = value; drawKnob(c);
  send({type: 'set', control: c, value});
}
function selectVoice(i) {
  state.voice = i;
  state.knobs = voices[i].defaults.slice();
  for (let c = 0; c < 8; ++c) drawKnob(c);
  $('trimmed').textContent = TRIMMED.includes(voices[i].name) ? 'trimmed: B differs from A' : 'not trimmed: A and B are the same';
  send({type: 'select', voice: i, knobs: state.knobs});
}
selectVoice(state.voice);
fillPicker();
$('all').onchange = fillPicker;
$('voice').onchange = () => selectVoice(+$('voice').value);
$('defaults').onclick = () => selectVoice(state.voice);
function randomize() {
  for (let c = 0; c < voices[state.voice].controls.length; ++c) setKnob(c, Math.floor(Math.random() * 128));
  if ($('auto').value === '0') send({type: 'trigger'});
}
$('random').onclick = randomize;

function sendAuto() {
  const sixteenth = 44100 * 60 / (+$('bpm').value || 120) / 4;
  send({type: 'auto', frames: Math.round(sixteenth * +$('auto').value)});
}
function sendMix() {
  send({type: 'mix', x: +$('xfade').value / 1000, diff: $('diff').checked, diffGain: +$('diffgain').value});
  const b = +$('xfade').value >= 500;
  $('ab').textContent = b ? 'B' : 'A'; $('ab').classList.toggle('b', b);
}
$('auto').onchange = sendAuto; $('bpm').onchange = sendAuto;
$('xfade').oninput = sendMix; $('diff').onchange = sendMix; $('diffgain').onchange = sendMix;
$('ab').onclick = () => { $('xfade').value = +$('xfade').value >= 500 ? 0 : 1000; sendMix(); };
$('trigger').onclick = () => send({type: 'trigger'});
addEventListener('keydown', (e) => {
  if (e.target.tagName === 'INPUT' || e.target.tagName === 'SELECT') return;
  if (e.code === 'Space') { e.preventDefault(); send({type: 'trigger'}); }
  if (e.key === 'a') { $('xfade').value = 0; sendMix(); }
  if (e.key === 'b') { $('xfade').value = 1000; sendMix(); }
  if (e.key === 'r') randomize();
});

$('start').onclick = async () => {
  if (ctx) { if (ctx.state === 'running') { await ctx.suspend(); $('start').textContent = 'Resume audio'; } else { await ctx.resume(); $('start').textContent = 'Pause audio'; } return; }
  ctx = new AudioContext({sampleRate: 44100});
  await ctx.audioWorklet.addModule('worklet.js');
  node = new AudioWorkletNode(ctx, 'voice-lab', {numberOfOutputs: 1, outputChannelCount: [2]});
  node.connect(ctx.destination);
  await new Promise((resolve) => { node.port.onmessage = (e) => { if (e.data.type === 'ready') resolve(); }; node.port.postMessage({type: 'load', exact: exactBytes, trim: trimBytes}); });
  node.port.onmessage = (e) => message(e.data);
  selectVoice(state.voice); sendAuto(); sendMix();
  $('start').textContent = 'Pause audio';
};
const dbfs = (p) => p > 0 ? 20 * Math.log10(p) : -Infinity;
const show = (bar, label, p) => { const db = dbfs(p); bar.style.width = `${Math.max(0, Math.min(100, (db + 90) / 90 * 100))}%`; label.textContent = isFinite(db) ? `${db.toFixed(1)} dB` : 'silent'; };
function message(m) {
  if (m.type === 'meter') { show($('ma'), $('ta'), m.a); show($('mb'), $('tb'), m.b); show($('md'), $('td'), m.d); }
  if (m.type === 'hit') {
    const rel = m.d - m.a;
    $('hit').textContent = isFinite(m.d) ? `Last hit: A−B is ${rel.toFixed(1)} dB under A (A ${m.a.toFixed(1)} dB rms)` : 'Last hit: A and B identical';
  }
}

$('measure').onclick = async () => {
  $('cpu').textContent = 'Measuring…';
  await new Promise((r) => setTimeout(r, 20));
  const sixteenth = 44100 * 60 / (+$('bpm').value || 120) / 4, seconds = 20;
  const run = async (bytes, every) => {
    const x = (await WebAssembly.instantiate(bytes, {})).instance.exports;
    x.lab_select(state.voice); state.knobs.forEach((v, c) => x.lab_set(c, v));
    let best = Infinity;
    for (let rep = 0; rep < 3; ++rep) {
      x.lab_select(state.voice); state.knobs.forEach((v, c) => x.lab_set(c, v));
      const t0 = performance.now();
      for (let f = 0, step = 0, next = 0; f < 44100 * seconds;) {
        if (f >= next) { if (step % every === 0) x.lab_trigger(); ++step; next = Math.round(step * sixteenth); }
        const n = Math.min(64, next - f); x.lab_render(n); f += n;
      }
      best = Math.min(best, performance.now() - t0);
    }
    return best / (seconds * 1000) * 100;
  };
  const r = {};
  for (const every of [16, 1]) r[every] = [await run(exactBytes, every), await run(trimBytes, every)];
  const fmt = ([a, b]) => `A ${a.toFixed(2)}%, B ${b.toFixed(2)}% (${(b / a * 100).toFixed(0)}% of A)`;
  $('cpu').textContent = `Share of one browser core. One hit per bar: ${fmt(r[16])}. Every 16th: ${fmt(r[1])}.`;
};

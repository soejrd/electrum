// Dial / control animation variants. Each draws in a 24x19 tile at (x,y) via the fb API.
// draw(fb,x,y,value,ctx) with value 0..127 (bipolar neutral 64), ctx={t(ms),prev,editing}.
// Everything is integer maths + the SIN/COS LUT so it ports to C directly.
import {pixel, rect, line, ring, disc, hdots, vdots, idiv} from './fb.js';
import {SIN, COS} from './anim.js';
import {K, KIND_NAMES, draw_dial} from './dials.js';

const cx = x => x + 12, cy = y => y + 9;
// point on a circle: step 0..63 turn, clockwise from 12 o'clock
const px = (c, r, a) => c + ((r * SIN[a & 63] + (SIN[a & 63] < 0 ? -128 : 128)) / 256 | 0);
const py = (c, r, a) => c - ((r * COS[a & 63] + (COS[a & 63] < 0 ? -128 : 128)) / 256 | 0);
// 270° sweep: value 0 -> step 40 (7:30), 127 -> step 24+64=88 (4:30)
const sweep = v => 40 + idiv(v * 48, 127);

export const variants = [
  {id:'arc-ticks', name:'Arc ticks', note:'11 ticks on a 270° arc; passed ticks thicken', draw(fb,x,y,v){
    for (let i = 0; i <= 10; i++) { const a = 40 + idiv(i * 48, 10), on = v >= idiv(i * 127, 10);
      const X = px(cx(x), 8, a), Y = py(cy(y), 8, a); pixel(fb, X, Y, 1);
      if (on) { pixel(fb, px(cx(x), 6, a), py(cy(y), 6, a), 1); pixel(fb, px(cx(x), 7, a), py(cy(y), 7, a), 1); } }
    pixel(fb, cx(x), cy(y), 1); }},
  {id:'pie', name:'Pie fill', note:'Wedge of rays from the centre inside a ring', draw(fb,x,y,v){
    ring(fb, cx(x), cy(y), 8); const n = idiv(v * 48, 127);
    for (let i = 0; i <= n; i++) line(fb, cx(x), cy(y), px(cx(x), 7, 40 + i), py(cy(y), 7, 40 + i)); }},
  {id:'needle-gauge', name:'Half gauge', note:'180° dial with end stops and a long needle', draw(fb,x,y,v){
    for (let i = 0; i <= 8; i++) { const a = 48 + 2 * i * 2; const X = px(cx(x), 10, a), Y = py(cy(y) + 6, 10, a);
      pixel(fb, X, Y, 1); if (i % 4 === 0) pixel(fb, px(cx(x), 9, a), py(cy(y) + 6, 9, a), 1); }
    const a = 48 + idiv(v * 32, 127);
    line(fb, cx(x), cy(y) + 6, px(cx(x), 8, a), py(cy(y) + 6, 8, a)); rect(fb, cx(x) - 1, cy(y) + 5, 3, 3, 1); }},
  {id:'orbit', name:'Orbit + trail', note:'Dot on a ring with a fading 3-dot trail', draw(fb,x,y,v,c){
    ring(fb, cx(x), cy(y), 8); const a = sweep(v), p = sweep(c.prev ?? v), d = a === p ? 0 : a > p ? -1 : 1;
    for (let k = 3; k >= 1; k--) { const t = a + d * k * 2; if (d) pixel(fb, px(cx(x), 8, t), py(cy(y), 8, t), 1); }
    disc(fb, px(cx(x), 8, a), py(cy(y), 8, a), 1); }},
  {id:'bar-h', name:'Slider', note:'Horizontal track with thumb and quarter ticks', draw(fb,x,y,v){
    rect(fb, x + 2, y + 9, 20, 1, 1); for (let i = 0; i < 5; i++) rect(fb, x + 2 + i * 5, y + 12, 1, 2, 1);
    const t = x + 2 + idiv(v * 18, 127); rect(fb, t - 1, y + 5, 4, 8, 1); rect(fb, t, y + 7, 2, 4, 0); }},
  {id:'bar-v', name:'Level bar', note:'Dotted well that fills from the bottom, like the mixer', draw(fb,x,y,v){
    rect(fb, x + 9, y + 1, 6, 1, 1); vdots(fb, x + 11, y + 3, 14); const h = idiv(v * 15, 127);
    rect(fb, x + 9, y + 17 - h, 6, h, 1); }},
  {id:'segments', name:'LED segments', note:'Two columns of eight blocks, lit from the bottom; unlit ones are hollow dots', draw(fb,x,y,v){
    const lit = idiv(v * 8 + 126, 127);
    for (let i = 0; i < 8; i++) for (let c = 0; c < 2; c++) { const X = x + 3 + c * 10, Y = y + 16 - i * 2;
      if (i < lit) rect(fb, X, Y, 8, 1, 1); else { pixel(fb, X, Y, 1); pixel(fb, X + 7, Y, 1); } } }},
  {id:'center-bar', name:'Center bar', note:'Bipolar: fills outwards from a dotted centre line', draw(fb,x,y,v){
    vdots(fb, x + 12, y + 2, 16); rect(fb, x + 1, y + 9, 22, 1, 1);
    const w = idiv(((v < 64 ? 64 - v : v - 64) * 11) + 31, 63); if (v >= 64) rect(fb, x + 12, y + 6, w, 7, 1); else rect(fb, x + 12 - w, y + 6, w, 7, 1); }},
  {id:'spokes', name:'Spoke fan', note:'Eight spokes grow with the value', draw(fb,x,y,v){
    for (let i = 0; i < 8; i++) { const a = i * 8, len = 2 + idiv(v * 6, 127) + (i & 1 ? 0 : 1);
      line(fb, cx(x), cy(y), px(cx(x), len, a), py(cy(y), len, a)); } pixel(fb, cx(x), cy(y), 1); }},
  {id:'ripples', name:'Ripples', note:'Animated: ring count = value, a ripple expands over time', animated:true, draw(fb,x,y,v,c){
    const n = 1 + idiv(v * 3, 127); for (let i = 0; i < n; i++) ring(fb, cx(x), cy(y), 2 + i * 2 + 0);
    const r = 1 + ((c.t / 110 | 0) % 9); if (v) ring(fb, cx(x), cy(y), r); }},
  {id:'wave', name:'Wave', note:'Animated: amplitude = value, phase scrolls', animated:true, draw(fb,x,y,v,c){
    let prev = 0; for (let i = 0; i < 22; i++) { const s = SIN[((i * 5) + (c.t / 40 | 0)) & 63], nxt = 9 - idiv(s * idiv(v * 7, 127), 256);
      if (i) line(fb, x + 1 + i - 1, y + prev, x + 1 + i, y + nxt); prev = nxt; } }},
  {id:'pulse-core', name:'Pulse core', note:'Animated: disc whose radius follows value and breathes', animated:true, draw(fb,x,y,v,c){
    const r = 1 + idiv(v * 6, 127) + (c.t / 180 & 1 && v > 8 ? 1 : 0); ring(fb, cx(x), cy(y), 8); disc(fb, cx(x), cy(y), r); }},
  {id:'dots-matrix', name:'Dot matrix', note:'4×3 grid of dots lighting in a snake order', draw(fb,x,y,v){
    const n = idiv(v * 12 + 126, 127); for (let i = 0; i < 12; i++) { const col = i % 4, row = idiv(i, 4), X = x + 3 + (row & 1 ? 3 - col : col) * 5, Y = y + 3 + row * 6;
      if (i < n) rect(fb, X, Y, 3, 3, 1); else pixel(fb, X + 1, Y + 1, 1); } }},
  {id:'knob-flash', name:'Knob + edit flash', note:'Firmware knob that hollows its needle while being edited', draw(fb,x,y,v,c){
    draw_dial(fb, x, y, K.REGULAR, v); if (c.editing) { rect(fb, x + 11, y + 8, 3, 3, 1); } }},
];

// Existing firmware control artwork, exposed under the same interface.
export const firmwareVariants = KIND_NAMES.map(name => ({id:'fw-' + name.toLowerCase(), name:'fw ' + name.toLowerCase(), note:'Existing firmware control (dials.h)', firmware:true,
  draw(fb, x, y, v) { draw_dial(fb, x, y, K[name], v); }}));
export const allVariants = [...variants, ...firmwareVariants];

// Port of simulator/display/source.c render_view()/md_source_render().
// Takes the same 87-byte state ABI and returns a 1024-byte frame, so it can be
// diffed byte-for-byte against source.wasm (tools/parity.mjs).
import {createFb, pixel, rect, text as baseText, textP, textPWidth, idiv, invert, scrollbar, rrect, W} from './fb.js';
import {label_font} from './font.js';
import {machines, md_picker_names, m2k_picker_names} from './metadata.js';
import {K, draw_dial, draw_base_width, draw_frequency_pair, draw_shelf, knob, MD_DIAL_WIDTH} from './dials.js';
import {drawTrackHeader} from './sidebar.js';

// Layouts. 'firmware' is byte-identical to source.c (parity-tested). 'v2' uses the locked 18px track header
// and spends the freed 6px on wider dial gaps; 'v2long' also allows 5-letter labels (demo dictionary).
export const LAYOUTS = Object.freeze({
  firmware: {v2: false, x0: 26, pitch: 26, mx0: 31, mpitch: 13, long: false},
  v2:       {v2: true,  x0: 20, pitch: 27, mx0: 22, mpitch: 14, long: false},
  v2long:   {v2: true,  x0: 20, pitch: 27, mx0: 22, mpitch: 14, long: true},  // current choice: header v2 + 5-letter labels
});
const LONG = {PTCH:'PITCH',DEC:'DECAY',NOIS:'NOISE',NDEC:'NDECY',RDEC:'RDECY',MFRQ:'MFREQ',MDEC:'MDECY',MFB:'MFDBK',HARM:'HARMN',TENS:'TENSN',DAMP:'DAMPN',WDTH:'WIDTH',CURV:'CURVE',STRC:'STRCT',EXCT:'EXCIT',SNAP:'SNAPY',DIST:'DISTO',TUNE:'TUNE',CLIP:'CLIPS',GRNS:'GRAIN',GLEN:'GLENG'};
let L = LAYOUTS.firmware;
const box = (fb, x, y, w, h, on) => (L.v2 ? rrect : rect)(fb, x, y, w, h, on);  // 1px corner radius in v2 layouts
export const V = Object.freeze({SOURCE:0,TRIGGER:1,PICKER:2,FILTER:3,RESONATOR:4,AMP:5,FX:6,LFO1:7,LFO2:8,MIXER1:9,MIXER2:10,MASTER:11,COMPRESSOR:12,DELAY:13,REVERB:14});

const text = (fb, x, y, str, on, adv) => L.v2 && adv === 5 ? textP(fb, x, y, str, on, 1) : baseText(fb, x, y, str, on, adv);
const number_string = v => String(Math.min(v, 999));
export function number(fb, centre, y, value, on) {
  const s = number_string(value), n = s.length;
  text(fb, centre - idiv(n * 4 - 1, 2) - 1, y, s, on, 4);
}
export function parameter_text(fb, centre, y, label, on) {
  if (L.v2) { textP(fb, centre - idiv(textPWidth(label), 2), y, label, on, 1); return; }
  const len = label.length, advance = len > 4 ? 4 : 5;
  text(fb, centre - idiv((len - 1) * advance + 4, 2), y, label, on, advance);
}
function frequency(fb, centre, y, hz, on) {
  if (hz === 65535) { parameter_text(fb, centre, y, 'OPEN', on); return; }
  let label;
  if (hz < 1000) label = hz + 'HZ';
  else { const tenths = idiv(hz + 50, 100); label = idiv(tenths, 10) + 'K' + (tenths % 10); }
  parameter_text(fb, centre, y, label, on);
}

function sidebar(fb, s, machine) {
  rect(fb, 0, 0, 24, 14, 1);
  const track = Math.min(s[2], 99), digits = [idiv(track, 10), track % 10];
  for (let n = 0; n < 2; n++) for (let r = 0; r < 5; r++) for (let c = 0; c < 3; c++)
    if (label_font[26 + digits[n]][r] & (1 << (2 - c))) rect(fb, 2 + n * 9 + c * 2, 2 + r * 2, 2, 2, 0);
  rect(fb, 0, 15, 24, 13, 1);
  text(fb, 1, 16, machines[machine].family, 0, 5); text(fb, 1, 22, machines[machine].role, 0, 5);
  rect(fb, 0, 29, 24, 35, 1);
  const xs = [1, 13, 19], widths = [10, 4, 4];
  for (let i = 0; i < 3; i++) {
    rect(fb, xs[i], 30, widths[i], 33, 0);
    let v = s[36 + i];
    if (v === 255) { rect(fb, xs[i] + 1, 45, widths[i] - 2, 1, 1); continue; }
    if (v > 127) v = 127;
    const h = idiv(v * 31 + 63, 127);
    for (let y = 0; y < h; y++) for (let x = 0; x < widths[i] - 2; x++)
      if (i === 0 || ((x + y) & 1)) pixel(fb, xs[i] + 1 + x, 62 - y, 1);
  }
}

const fmt = (choices) => choices ? {choices, count: choices.length} : null;
const trigger_labels = ['ROOT','VEL','LEN','COND'];
const pv = (title, labels, formats = null, count = labels.length) => ({title, count, labels, formats});
const amp_modes = ['ONE','GATE','LOOP'];
const amp_view = pv('AMP', ['ATK','DEC','CURV','TYPE','AMF','AMD','PAN','VOL'], [null,null,null,fmt(amp_modes),null,null,null,null]);
const resonator_types = ['OFF','STRNG','PIPE','CHORD','MODAL'];
const filter_view = pv('FILTER 1/2', ['ATK','DEC','DLY','DRV','BASE','WDTH','RES','ENV']);
const resonator_view = pv('RESONATOR 2/2', ['TUNE','MIX','EXCT','DEC','TYPE','TONE','STRC','POS'], [null,null,null,null,fmt(resonator_types),null,null,null]);
const trigger_view = pv('TRIG', trigger_labels);
const drive_types = ['SOFT','HARD','FOLD'], srr_routes = ['PRE','POST'], toggles = ['OFF','ON'];
const fx_view = pv('FX', ['SRR','DRIVE','CURV','TYPE','SR.RT','DEL','REV'], [null,null,null,fmt(drive_types),fmt(srr_routes),null,null]);
const delay_view = pv('DELAY 1/2', ['TIME','PING','WIDTH','FDBK','HPF','LPF','REV','VOL'], [null,fmt(toggles),null,null,null,null,null,null]);
const reverb_view = pv('REVERB 2/2', ['PRE','DEC','FREQ','GAIN','HPF','LPF','WIDTH','VOL']);
const lfo_waves = ['TRI','SINE','SQR','SAW','EXPO','RAMP','RAND'], lfo_modes = ['FREE','TRIG','HOLD','ONE','HALF'];
const lfo_multipliers = ['B1','B2','B4','B8','B16','B32','B64','B128','B256','B512','B1K','B2K','F1','F2','F4','F8','F16','F32','F64','F128','F256','F512','F1K','F2K'];
const lfo_destinations = ['OFF','SYN A','SYN B','SYN C','SYN D','SYN E','SYN F','SYN G','SYN H','BASE','WIDTH','RES','F.DLY','F.ATK','F.DEC','F.ENV','F.DRV','TYPE','TUNE','R.DEC','R.MIX','TONE','STRCT','POS','EXCT','A.ATK','A.DEC','A.TYP','CURVE','AMF','AMD','PAN','VOL','SRR','DRIVE','BIAS','DEL','REV','LEVEL','TONE','BITS'];
const lfo_formats = [null,fmt(lfo_multipliers),null,fmt(lfo_destinations),fmt(lfo_waves),null,fmt(lfo_modes),null];
const lfo_labels = ['SPD','MULT','FADE','DEST','WAVE','SPH','MODE','DEP'];
const lfo1_view = pv('LFO 1', lfo_labels, lfo_formats), lfo2_view = pv('LFO 2', lfo_labels, lfo_formats);
const mixer1_view = pv('MIXER 1/4', Array.from({length:8}, (_, i) => 'TRK' + (i + 1)));
const mixer2_view = pv('MIXER 2/4', Array.from({length:8}, (_, i) => 'TRK' + (i + 9)));
const master_view = pv('MASTER 3/4', ['VOL','DRIVE','D.RET','R.RET']);
const ratios = ['1.5','2','3','4','6','8','16','20'];
const sidechains = ['MIX', ...Array.from({length:16}, (_, i) => 'TRK' + (i + 1))];
const compressor_view = pv('COMP 4/4', ['THR','ATK','REL','MUP','RAT','SCS','SCF','MIX'], [null,null,null,null,fmt(ratios),fmt(sidechains),null,null]);

function parameter_symbol(view, control) {
  if ((view === V.FX && control === 5) || (view === V.MASTER && control === 2)) return K.DELAY;
  if ((view === V.FX && control === 6) || (view === V.MASTER && control === 3) || (view === V.DELAY && control === 6) || (view === V.REVERB && control === 1)) return K.REVERB;
  if (view === V.AMP && control === 6) return K.PAN;
  return -1;
}

function mixer_bars(fb, s, view) {
  for (let i = 0; i < 8; ++i) {
    const x = L.mx0 + i * L.mpitch, selected = s[6] === i;
    let value = selected ? s[5] : s[28 + i]; if (value > 127) value = 127;
    rect(fb, x, 15, 5, 1, 1);
    for (let y = 17; y < 57; y += 2) pixel(fb, x + 2, y, 1);
    const height = idiv(value * 40, 127);
    rect(fb, x, 57 - height, 5, height, 1);
    if (s[8] && (s[9] & (1 << i))) invert(fb, x, 15, 5, 42);
    let hx = i === 7 ? 116 : x - 4, hw = i === 7 ? 12 : 13;
    if (L.v2) { hw = 13; hx = Math.min(x - 4, 128 - hw); }
    if (selected) box(fb, hx, 58, hw, 6, 1);
    number(fb, selected && i === 7 ? (L.v2 ? hx + 6 : 122) : x + 2, 59, selected ? value : i + 1 + (view === V.MIXER2 ? 8 : 0), !selected);
  }
}

function picker_item(fb, column, row, width, label, path, assigned, cursor) {
  const x = 29 + column * 30, y = 12 + row * 10;
  if (assigned) { rect(fb, x, y, width, 9, 1); rect(fb, x + width - 4, y + 3, 3, 3, 0); }
  else if (cursor) { rect(fb, x, y, width, 9, 1); rect(fb, x + 1, y + 1, width - 2, 7, 0); }
  if (path && !assigned && !cursor) rect(fb, x, y + 8, width, 1, 1);
  let length = idiv(width - 5, 5); if (length > 11) length = 11;
  text(fb, x + 2, y + 2, label.slice(0, length), !assigned, 5);
}
function picker(fb, s) {
  let machine = 0; machines.forEach((m, i) => { if (m.id === s[3]) machine = i; });
  sidebar(fb, s, machine);
  rect(fb, 25, 0, 103, 7, 1); text(fb, 37, 1, 'MACHINE SELECTION', 0, 5);
  let assigned_name = machines[machine].family.slice(0, 16);
  if (assigned_name.length && assigned_name.slice(-1) !== '+') assigned_name += '-';
  assigned_name = (assigned_name + machines[machine].role).slice(0, 17);
  const folder = s[41] === 1 ? 1 : 0, focus = s[44], family = s[43] < 3 ? s[43] : 0;
  const roots = ['MD','M2K'], families = ['TRX','EFM','PI'];
  for (let i = 0; i < 2; i++) picker_item(fb, 0, i, 28, roots[i], folder === i, 0, focus === 0 && folder === i);
  let count = m2k_picker_names.length, cursor = s[42];
  const last = folder === 0 ? 2 : 1;
  if (folder === 0) {
    for (let i = 0; i < 3; i++) picker_item(fb, 1, i, 28, families[i], family === i, 0, focus === 1 && family === i);
    count = md_picker_names.filter(n => n[0] === families[family][0]).length;
  }
  if (cursor >= count) cursor = 0;
  const first = cursor >= 5 ? cursor - 4 : 0; let row = 0;
  if (folder === 1) {
    for (let i = first; i < count && i < first + 5; i++)
      picker_item(fb, 1, i - first, 58, m2k_picker_names[i], 0, assigned_name === m2k_picker_names[i], focus === 1 && i === cursor);
  } else for (const full of md_picker_names) {
    if (full[0] !== families[family][0]) continue;
    const assigned = assigned_name === full, index = row++;
    if (index < first || index >= first + 5) continue;
    const dash = full.indexOf('-'), name = dash >= 0 ? full.slice(dash + 1) : '';
    picker_item(fb, last, index - first, 28, name, 0, assigned, focus === last && index === cursor);
  }
  rect(fb, 122, 8, 5, 55, 1); rect(fb, 123, 9, 3, 53, 0);
  if (count > 5) { let height = idiv(53 * 5, count); if (height < 7) height = 7; const top = 9 + idiv((53 - height) * cursor, count - 1); rect(fb, 123, top, 3, height, 1); }
}


// ---- Picker v2: macOS-style columns (roots > families > voices), drawn right of the locked header ----
const MD_SHORT = {BD:'KICK',SD:'SNARE',XT:'TOM',CP:'CLAP',RS:'RIM',CB:'BELL',CH:'CHAT',OH:'OHAT',CY:'CYMBL',MA:'MARACA',CL:'CLAVE',XC:'CONGA',B2:'KICK2',MT:'MTOM',ML:'METAL',RC:'RIDE',CC:'CRASH',HH:'HIHAT'};
function chevron(fb, x, y, on) { for (let r = 0; r < 5; r++) pixel(fb, x + Math.min(r, 4 - r), y + r, on); }
function col_row(fb, x, y, w, label, name, st) {  // st: cursor = filled, path = hollow box; flags: assigned, chevron
  if (st.cursor) rrect(fb, x, y, w, 9, 1);
  else if (st.path) { rrect(fb, x, y, w, 9, 1); rect(fb, x + 1, y + 1, w - 2, 7, 0); }
  const ink = st.cursor ? 0 : 1;
  textP(fb, x + 2, y + 2, label, ink, 1);
  if (name) textP(fb, x + 2 + textPWidth(label) + 4, y + 2, name, ink, 1);
  if (st.chevron) chevron(fb, x + w - 5, y + 2, ink);
  if (st.assigned) rect(fb, x + w - (st.chevron ? 9 : 6), y + 3, 3, 3, st.cursor ? 0 : 1);
}
function picker_v2(fb, s) {
  let machine = 0; machines.forEach((m, i) => { if (m.id === s[3]) machine = i; });
  const m = machines[machine]; drawTrackHeader(fb, {track: s[2], family: m.family, role: m.role, vol: s[36] > 127 ? 0 : s[36], delay: s[37] > 127 ? 0 : s[37], reverb: s[38] > 127 ? 0 : s[38]});
  text(fb, L.x0, 1, 'MACHINE', 1, 5);
  rect(fb, 96, 0, 15, 7, 1); rect(fb, 112, 0, 16, 7, 1);
  text(fb, 96, 1, ((s[0] === 2 || s[0] >= 6) && s[39] >= 1 && s[39] <= 8 ? String(s[39]) : '-') + ':8', 0, 4); number(fb, 119, 1, idiv(s[10] | (s[11] << 8), 10), 0);
  const assigned = m.family + (m.family.endsWith('+') ? '' : '-') + m.role;
  const folder = s[41] === 1 ? 1 : 0, focus = s[44], family = s[43] < 3 ? s[43] : 0, famLetter = ['T', 'E', 'P'][family];
  const mdList = md_picker_names.filter(n => n[0] === famLetter), list = folder === 1 ? m2k_picker_names : mdList, count = list.length;
  let cursor = s[42]; if (cursor >= count) cursor = 0;
  const voiceCol = folder === 1 ? 1 : 2;           // column index of the voice list
  // 1px air on both sides of every separator: col | gap | line | gap | col
  const xs = [20, 45, 72], ws = [22, 24, 49];
  if (folder === 1) ws[1] = 76;
  // column 0: roots
  ['MD', 'M2K'].forEach((r, i) => col_row(fb, xs[0], 10 + i * 10, ws[0], r, '', {cursor: focus === 0 && folder === i, path: folder === i && focus > 0, chevron: true}));
  if (folder === 0) {
    ['TRX', 'EFM', 'PI'].forEach((f, i) => col_row(fb, xs[1], 10 + i * 10, ws[1], f, '', {cursor: focus === 1 && family === i, path: family === i && focus > 1, chevron: true}));
  }
  const first = cursor >= 5 ? cursor - 4 : 0;
  for (let r = 0; r < 5 && first + r < count; r++) { const i = first + r, full = list[i];
    const label = folder === 1 ? full : full.slice(full.indexOf('-') + 1);
    col_row(fb, xs[voiceCol], 10 + r * 10, ws[voiceCol], label, folder === 1 ? '' : (MD_SHORT[label] || ''), {cursor: focus === voiceCol && i === cursor, assigned: full === assigned}); }
  rect(fb, 43, 8, 1, 56, 1); if (folder === 0) rect(fb, 70, 8, 1, 56, 1);
  scrollbar(fb, 122, 8, 53, count, cursor, 5);
}

function render_view(s, fb) {
  const hdr = () => ({track: s[2], family: '', role: '', vol: s[36] > 127 ? 0 : s[36], delay: s[37] > 127 ? 0 : s[37], reverb: s[38] > 127 ? 0 : s[38]});
  if (![2,3,4,5,6].includes(s[0])) { text(fb, 4, 25, 'STATE VERSION', 1, 5); return -1; }
  if (!s[1]) { text(fb, 4, 25, 'DISCONNECTED', 1, 5); return 0; }
  if (s[0] >= 4 && s[40] === V.PICKER) { if (L.v2) picker_v2(fb, s); else picker(fb, s); return 0; }
  let machine = -1; machines.forEach((m, i) => { if (m.id === s[3]) machine = i; });
  if (machine < 0) { text(fb, 4, 25, 'UNKNOWN MACHINE', 1, 5); return -2; }
  if (L.v2) { const h = hdr(); h.family = machines[machine].family; h.role = machines[machine].role; drawTrackHeader(fb, h); } else sidebar(fb, s, machine);
  const view = s[0] >= 4 ? s[40] : (s[0] === 3 && s[39] === 1 ? V.TRIGGER : V.SOURCE);
  if (view < 0 || view > V.REVERB || view === V.PICKER) { text(fb, 4, 25, 'UNKNOWN VIEW', 1, 5); return -3; }
  const source_view = pv('SOURCE', machines[machine].labels);
  let layout = view === V.AMP ? amp_view : view === V.TRIGGER ? trigger_view : view === V.FILTER ? filter_view : view === V.RESONATOR ? resonator_view : source_view;
  if (view >= V.FX) layout = [fx_view, lfo1_view, lfo2_view, mixer1_view, mixer2_view, master_view, compressor_view, delay_view, reverb_view][view - V.FX];
  const mixer = view === V.MIXER1 || view === V.MIXER2;
  const paged = (view >= V.MIXER1 && view <= V.REVERB) || view === V.FILTER || view === V.RESONATOR;
  const title_len = layout.title.length;
  text(fb, L.x0, 1, layout.title, 1, 5);
  if (s[7] !== 255 && paged && title_len <= 10) { text(fb, 80, 1, 'S', 1, 4); number(fb, 90, 1, s[7] + 1, 1); }
  else if (s[7] !== 255 && !mixer && title_len <= 10) {
    let step_x = L.x0 + title_len * 5 + 4; if (step_x < 61) step_x = 61;
    text(fb, step_x, 1, 'S', 1, 5); number(fb, step_x + 14, 1, s[7] + 1, 1);
  } else if (s[4] && !mixer && title_len <= 10) {
    for (let x = 0; x < 3; x++) rect(fb, 84 + x, 1 + x, 1, 5 - 2 * x, 1);
  }
  rect(fb, 96, 0, 15, 7, 1); rect(fb, 112, 0, 16, 7, 1);  // status boxes stay square in every layout
  const count = ((s[0] === 2 || s[0] >= 6) && s[39] >= 1 && s[39] <= 8 ? String(s[39]) : '-') + ':8';
  text(fb, 96, 1, count, 0, 4);
  number(fb, 119, 1, idiv(s[10] | (s[11] << 8), 10), 0);
  if (mixer) { mixer_bars(fb, s, view); return 0; }
  for (let i = 0; i < layout.count; i++) {
    const cx = L.x0 + 12 + (i % 4) * L.pitch, cy = i < 4 ? 20 : 48;
    let value = s[6] === i ? s[5] : s[28 + i]; if (value > 127) value = 127;
    let dial = value;
    const symbol = parameter_symbol(view, i);
    if (symbol >= 0) draw_dial(fb, cx - 12, cy - 9, symbol, value);
    else if (view >= V.FX) {
      const format = layout.formats ? layout.formats[i] : null;
      if (format && format.count > 1) dial = idiv(value * 127, format.count - 1);
      const bipolar = ((view === V.LFO1 || view === V.LFO2) && (i === 0 || i === 2 || i === 7)) || (view === V.COMPRESSOR && i === 6) || (view === V.DELAY && i === 2);
      let kind = bipolar ? K.BIPOLAR : K.REGULAR;
      if (view === V.FX && i === 1) kind = K.DRIVE;
      if (view === V.FX && i === 2) kind = K.CURVE;
      if (view === V.FX && i === 3) { kind = K.SWITCH3; dial = value; }
      if ((view === V.FX && i === 4) || (view === V.DELAY && i === 1)) { kind = K.SWITCH2; dial = value; }
      if ((view === V.DELAY || view === V.REVERB) && i === 4) {
        let upper = s[6] === 5 ? s[5] : s[33]; if (upper > 127) upper = 127;
        draw_frequency_pair(fb, cx - 12, cy - 9, value, upper);
      } else if (view === V.REVERB && i === 2) {
        let gain = s[6] === 3 ? s[5] : s[31]; if (gain > 127) gain = 127;
        draw_shelf(fb, cx - 12, cy - 9, value, gain);
      } else if (!((view === V.DELAY || view === V.REVERB) && i === 5) && !(view === V.REVERB && i === 3))
        draw_dial(fb, cx - 12, cy - 9, kind, dial > 127 ? 127 : dial);
    } else if (view === V.AMP) {
      const kinds = [K.ATTACK, K.DECAY, K.CURVE, K.SWITCH3, K.REGULAR, K.REGULAR, K.BIPOLAR, K.REGULAR];
      draw_dial(fb, cx - 12, cy - 9, kinds[i], value);
    } else if (view === V.FILTER) {
      const kinds = [K.ATTACK, K.DECAY, K.REGULAR, K.DRIVE, K.REGULAR, K.REGULAR, K.RESONANCE, K.BIPOLAR];
      if (i === 4) {
        draw_base_width(fb, cx - 12, cy - 9, value, s[6] === 5 ? s[5] : s[28 + 5]);
        if (L.v2) for (const [px, py] of [[1, 1], [48, 1], [1, 17], [48, 17]]) pixel(fb, cx - 12 + px, cy - 9 + py, 0);  // 1px corner radius
      }
      else if (i !== 5) draw_dial(fb, cx - 12, cy - 9, kinds[i], value);
    } else if (view === V.RESONATOR) {
      const kinds = [K.BIPOLAR, K.REGULAR, K.EXCITE, K.DECAY, K.MODEL, K.TONE, K.STRUCTURE, K.POSITION];
      if (i === 4) dial = value < 5 ? value : 0;
      if (i === 0) dial = value < 24 ? 0 : value > 96 ? 127 : value <= 60 ? idiv((value - 24) * 64, 36) : 64 + idiv((value - 60) * 63, 36);
      draw_dial(fb, cx - 12, cy - 9, kinds[i], dial);
    } else knob(fb, cx, cy, dial);
    const x = L.x0 + (i % 4) * L.pitch, y = i < 4 ? 31 : 59;
    let label = layout.labels[i];
    if (L.long && LONG[label]) label = LONG[label];
    if ((view === V.LFO1 || view === V.LFO2) && i === 5 && s[32] === 6) label = 'SLEW';
    const selected = s[6] === i;
    if (selected) box(fb, x, y - 1, 24, 6, 1);
    const format = layout.formats ? layout.formats[i] : null;
    if (format && format.choices && format.count) parameter_text(fb, cx, y, format.choices[value < format.count ? value : 0], !selected);
    else if (selected && view === V.AMP && i === 4) {
      const division = s[52] | (s[53] << 8);
      if (division) parameter_text(fb, cx, y, '1/' + division, !selected);
      else { const hz = s[50] | (s[51] << 8); if (hz < 10) parameter_text(fb, cx, y, hz + '.' + (s[41] % 10) + 'HZ', !selected); else frequency(fb, cx, y, hz, !selected); }
    } else if (selected && view === V.FILTER && (i === 4 || i === 5) && s[0] >= 5) {
      const offset = 50 + (i - 4) * 2, hz = s[offset] | (s[offset + 1] << 8);
      if (hz) frequency(fb, cx, y, hz, 0); else parameter_text(fb, cx, y, '--', 0);
    } else if (selected && ((view === V.FILTER && i === 7) || ((view === V.LFO1 || view === V.LFO2) && (i === 0 || i === 2 || i === 7)) || (view === V.COMPRESSOR && i === 6) || (view === V.DELAY && i === 2))) {
      const depth = s[5] - 64;
      number(fb, cx + (depth < 0 ? 2 : 0), y, depth < 0 ? -depth : depth, 0);
      if (depth < 0) rect(fb, cx - 8, y + 2, 3, 1, 0);
    } else if (selected && view === V.DELAY && i === 0) number(fb, cx, y, s[5], 0);
    else if (selected) number(fb, cx, y, s[5] > 127 ? 127 : s[5], 0);
    else parameter_text(fb, cx, y, label, 1);
    if (s[8] && (s[9] & (1 << i))) {
      const styled = view >= V.FILTER, left = styled ? cx - 12 : cx - 10, width = styled ? MD_DIAL_WIDTH : 21;
      invert(fb, left, cy - 9, width, 19);
    }
  }
  return 0;
}

/** The view without its windows (mute / storage / notice), so page overlays can be composed underneath them. */
export function renderBase(s, fb = createFb(), layout = 'firmware') {
  L = LAYOUTS[layout] || LAYOUTS.firmware;
  fb.fill(0);
  fb.result = render_view(s, fb);
  return fb;
}
export function renderState(s, fb = createFb(), layout = 'firmware') { return renderWindow(s, renderBase(s, fb, layout)); }
export function renderWindow(s, fb) {
  if (fb.result || !s[1] || s[0] < 4 || !s[45]) return fb;
  if (s[45] === 2) {
    const labels = ['SAVE PATTERN','SAVE KIT','SAVE SEQUENCE','RELOAD PATTERN','RELOAD KIT','RELOAD SEQUENCE'];
    const value = s[48], cursor = value & 7; if (cursor > 5) { fb.result = -4; return fb; }
    box(fb, 8, 3, 112, 59, 1); rect(fb, 9, 4, 110, 57, 0);
    if (value & 8) { text(fb, 18, 15, labels[cursor], 1, 5); text(fb, 18, 31, 'YES CONFIRM', 1, 5); text(fb, 18, 43, 'NO CANCEL', 1, 5); }
    else for (let i = 0; i < 6; ++i) { if (i === cursor) rect(fb, 11, 6 + i * 9, 106, 8, 1); text(fb, 14, 7 + i * 9, labels[i], i !== cursor, 5); }
    return fb;
  }
  if (s[45] === 3) {
    const labels = ['','SAVED','RELOADED','NO SAVED PATTERN','STORAGE ERROR'], code = s[48];
    if (code < 1 || code > 4) { fb.result = -4; return fb; }
    box(fb, 9, 20, 110, 25, 1); rect(fb, 10, 21, 108, 23, 0); text(fb, 15, 30, labels[code], 1, 5);
    return fb;
  }
  if (s[45] !== 1) { fb.result = -4; return fb; }
  rect(fb, 9, 12, 110, 41, 0); box(fb, 10, 13, 108, 39, 1); rect(fb, 11, 14, 106, 37, 0);
  text(fb, 54, 17, 'MUTE', 1, 5);
  const muted = s[46] | (s[47] << 8), pending = s[48] | (s[49] << 8);
  for (let i = 0; i < 16; i++) {
    const x = 16 + i * 6, y = 29, bit = 1 << i;
    if (pending & bit) { if (muted & bit) { rect(fb, x, y + 2, 5, 1, 1); rect(fb, x + 2, y, 1, 5, 1); } else for (let k = 0; k < 5; k++) { pixel(fb, x + k, y + k, 1); pixel(fb, x + 4 - k, y + k, 1); } }
    else if (muted & bit) rect(fb, x, y + 2, 4, 1, 1);
    else { rect(fb, x, y, 5, 5, 1); rect(fb, x + 1, y + 1, 3, 3, 0); }
    if (i % 4 === 0) number(fb, x + 2, 38, i + 1, 1);
  }
  return fb;
}

/** Friendly state object (same shape as simulator/display/fixtures.json) -> 87 bytes. */
export function packState(st) {
  const b = new Uint8Array(87);
  b.set([st.v ?? 6, +(st.connected ?? true), st.track ?? 1, st.machineId ?? 32, +(st.playing ?? false), st.selectedValue ?? 0, st.selectedParameter ?? 255, st.editStep ?? 255, +(st.locksEnabled ?? false), st.lockMask ?? 0]);
  const bpm = st.bpmTenths ?? 1200; b[10] = bpm & 255; b[11] = bpm >> 8;
  b.set(st.base ?? Array(8).fill(64), 12); b.set(st.stored ?? Array(8).fill(255), 20); b.set(st.effective ?? Array(8).fill(64), 28);
  b.set(st.levels ?? [255,255,255], 36);
  b[39] = st.loopBar ?? 255; b[40] = st.viewId ?? 0; b[41] = st.pickerFolder ?? 255; b[42] = st.pickerCursor ?? 0; b[43] = st.pickerFamily ?? 0; b[44] = st.pickerColumn ?? 0; b[45] = st.windowId ?? 0;
  b[46] = (st.muteMask ?? 0) & 255; b[47] = (st.muteMask ?? 0) >> 8; b[48] = (st.pendingMuteMask ?? 0) & 255; b[49] = (st.pendingMuteMask ?? 0) >> 8;
  for (let i = 0; i < 2; i++) { const hz = st.filterHz?.[i] ?? 0; b[50 + i * 2] = hz & 255; b[51 + i * 2] = hz >> 8; }
  const nm = st.patternName ?? ''; for (let i = 0; i < 32 && i < nm.length; i++) b[54 + i] = nm.charCodeAt(i);
  return b;
}

// Probe LED7 area: list pads, tracks, vias near LED7_2 and report nets.
const out = { pads: [], tracks: [], vias: [] };
const cx = 83.434, cy = 19.649; // LED7_2 mm
const R = 4.0;
function near(x, y) {
  const dx = x / 39.3700787 - cx, dy = y / 39.3700787 - cy;
  return Math.hypot(dx, dy) <= R;
}
const pads = await eda.pcb_PrimitivePad.getAll();
for (const p of pads) {
  const x = p.getState_X(), y = p.getState_Y();
  if (!near(x, y)) continue;
  out.pads.push({ id: p.getState_PrimitiveId(), num: p.getState_PadNumber(), net: p.getState_Net(), x, y, layer: p.getState_Layer() });
}
const tracks = await eda.pcb_PrimitiveLine.getAll();
for (const t of tracks) {
  const x1 = t.getState_StartX(), y1 = t.getState_StartY(), x2 = t.getState_EndX(), y2 = t.getState_EndY();
  if (near(x1, y1) || near(x2, y2)) {
    out.tracks.push({ id: t.getState_PrimitiveId(), net: t.getState_Net(), layer: t.getState_Layer(), x1, y1, x2, y2, width: t.getState_LineWidth() });
  }
}
const vias = await eda.pcb_PrimitiveVia.getAll();
for (const v of vias) {
  const x = v.getState_X(), y = v.getState_Y();
  if (near(x, y)) out.vias.push({ id: v.getState_PrimitiveId(), net: v.getState_Net(), x, y, drill: v.getState_HoleDiameter(), dia: v.getState_Diameter() });
}
return out;

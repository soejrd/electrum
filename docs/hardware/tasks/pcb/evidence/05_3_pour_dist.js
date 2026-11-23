// Distance from probe points to nearest BOTTOM pour fill polygon edge (mm).
const points = [
  { name: 'via_LED7', x: 83.317, y: 19.061 },
  { name: 'led7_pad', x: 83.434, y: 19.649 },
  { name: 'board_center', x: 101.6, y: 50.8 },
];
const pours = await eda.pcb_PrimitivePour.getAll();
function flatten(src) {
  const pts = [];
  if (typeof src[0] === 'string') {
    const mode = src[0];
    if (mode === 'R') { const [, x, y, w, h] = src; return [[x, y], [x + w, y], [x + w, y + h], [x, y + h]]; }
    if (mode === 'CIRCLE') { const [, cx, cy, r] = src; const a = []; for (let k = 0; k < 32; k++) { const t = k / 32 * Math.PI * 2; a.push([cx + r * Math.cos(t), cy + r * Math.sin(t)]); } return a; }
    return pts;
  }
  let x = src[0], y = src[1];
  pts.push([x, y]);
  let i = 2;
  while (i < src.length) {
    const tok = src[i];
    if (tok === 'L') { i++; while (i + 1 < src.length && typeof src[i] === 'number') { x = src[i]; y = src[i + 1]; pts.push([x, y]); i += 2; } }
    else if (tok === 'ARC' || tok === 'CARC') {
      const ex = src[i + 2], ey = src[i + 3];
      for (let k = 1; k <= 8; k++) { const t = k / 8; pts.push([x + (ex - x) * t, y + (ey - y) * t]); }
      x = ex; y = ey; i += 4;
    } else if (tok === 'C') { i++; while (i + 1 < src.length && typeof src[i] === 'number') { x = src[i]; y = src[i + 1]; pts.push([x, y]); i += 2; } }
    else { i++; }
  }
  return pts;
}
function segDist(px, py, ax, ay, bx, by) {
  const dx = bx - ax, dy = by - ay;
  const L = dx * dx + dy * dy;
  let t = L === 0 ? 0 : ((px - ax) * dx + (py - ay) * dy) / L;
  t = Math.max(0, Math.min(1, t));
  return Math.hypot(px - (ax + t * dx), py - (ay + t * dy));
}
const out = [];
for (const pour of pours) {
  const poured = await pour.getCopperRegion();
  const fills = poured ? poured.getState_PourFills() : [];
  const segs = [];
  for (const f of fills) for (const p of f.path.toPolygon()) {
    const poly = flatten(p.getSource());
    for (let i = 0; i < poly.length; i++) {
      const a = poly[i], b = poly[(i + 1) % poly.length];
      segs.push([a[0], a[1], b[0], b[1]]);
    }
  }
  const res = {};
  for (const pt of points) {
    let best = Infinity;
    for (const s of segs) { const d = segDist(pt.x, pt.y, s[0], s[1], s[2], s[3]); if (d < best) best = d; }
    res[pt.name] = Math.round(best * 1000) / 1000;
  }
  out.push({ id: pour.getState_PrimitiveId(), layer: pour.getState_Layer(), net: pour.getState_Net(), segs: segs.length, res });
}
return out;

// Validate pour point-in-polygon with control points (mm).
const points = [
  { name: 'via_LED7', x: 83.317, y: 19.061 },
  { name: 'outside_board', x: 0.5, y: 0.5 },
  { name: 'far_right', x: 300, y: 50 },
  { name: 'led7_pad', x: 83.434, y: 19.649 },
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
function inside(poly, x, y) {
  let c = false;
  for (let i = 0, j = poly.length - 1; i < poly.length; j = i++) {
    const [xi, yi] = poly[i], [xj, yj] = poly[j];
    if (((yi > y) !== (yj > y)) && (x < (xj - xi) * (y - yi) / (yj - yi) + xi)) c = !c;
  }
  return c;
}
const out = [];
for (const pour of pours) {
  const poured = await pour.getCopperRegion();
  const fills = poured ? poured.getState_PourFills() : [];
  const res = {};
  for (const pt of points) {
    let hit = false;
    for (const f of fills) {
      let fh = false;
      for (const p of f.path.toPolygon()) { const poly = flatten(p.getSource()); if (poly.length >= 3 && inside(poly, pt.x, pt.y)) fh = !fh; }
      if (fh) hit = true;
    }
    res[pt.name] = hit;
  }
  out.push({ id: pour.getState_PrimitiveId(), layer: pour.getState_Layer(), net: pour.getState_Net(), res });
}
return out;

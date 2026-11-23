const pours = await eda.pcb_PrimitivePour.getAll();
const pour = pours[0];
const poured = await pour.getCopperRegion();
const fills = poured.getState_PourFills();
const f = fills[0];
const polys = f.path.toPolygon();
const out = { fillCount: fills.length, polyCount: polys.length, samples: [] };
for (let i = 0; i < Math.min(3, polys.length); i++) {
  const src = polys[i].getSource();
  out.samples.push({ len: src.length, head: src.slice(0, 12), tail: src.slice(-6) });
}
return out;

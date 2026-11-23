// Remove the two GND stitch vias that landed on existing GND vias (hole-to-hole 0 mm)
// and their short pad-to-via tracks. Phase 5.3.
const board = '4f1e3261a2e5879a';
if ((await eda.dmt_SelectControl.getCurrentDocumentInfo())?.uuid !== board) throw Error('Wrong PCB');
const dupViaIds = ['8afbada2021f475e', 'f987485e01f35cba'];
const vias = await eda.pcb_PrimitiveVia.getAll();
const targets = vias.filter(v => dupViaIds.includes(v.getState_PrimitiveId()));
const positions = targets.map(v => [v.getState_X(), v.getState_Y()]);
const lines = await eda.pcb_PrimitiveLine.getAll();
const tol = 0.5; // mil
const trackIds = [];
for (const l of lines) {
  if (l.getState_Net() !== 'GND') continue;
  const x1 = l.getState_StartX(), y1 = l.getState_StartY(), x2 = l.getState_EndX(), y2 = l.getState_EndY();
  for (const [vx, vy] of positions) {
    if ((Math.abs(x1 - vx) < tol && Math.abs(y1 - vy) < tol) || (Math.abs(x2 - vx) < tol && Math.abs(y2 - vy) < tol)) {
      trackIds.push(l.getState_PrimitiveId());
      break;
    }
  }
}
const report = { vias_found: targets.length, positions, tracks_found: trackIds.length, errors: [] };
if (trackIds.length) {
  const ok = await eda.pcb_PrimitiveLine.delete(trackIds);
  if (!ok) report.errors.push('track delete failed');
}
if (targets.length) {
  const ok = await eda.pcb_PrimitiveVia.delete(dupViaIds);
  if (!ok) report.errors.push('via delete failed');
}
for (const p of await eda.pcb_PrimitivePour.getAll()) await p.rebuildCopperRegion();
const drc = await eda.pcb_Drc.check(true, false, true);
return { report, drcSummary: drc.map(c => ({ name: c.name, count: c.list.reduce((n, g) => n + g.list.length, 0) })) };

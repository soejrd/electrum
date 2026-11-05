const board = '4f1e3261a2e5879a';
if ((await eda.dmt_SelectControl.getCurrentDocumentInfo())?.uuid !== board) throw Error('Wrong PCB');
const baseline = JSON.parse(inputs.native).result;
const proposal = JSON.parse(inputs.candidate);
const fixed = new Set(proposal.fixed);
const all = await eda.pcb_PrimitiveComponent.getAll();
const errors = [];
let maxPadErrorMil = 0, padsChecked = 0, fixedChecked = 0, top = 0;
for (const c of all) {
  const name = c.getState_Designator();
  const old = baseline.find(c => c.designator === name);
  const wanted = proposal.poses[name];
  if (!old || !wanted) { errors.push({ name, error: 'Unexpected component' }); continue; }
  const current = { x: c.getState_X(), y: c.getState_Y(), rotation: c.getState_Rotation(), layer: c.getState_Layer() };
  if (current.layer === 1) top++;
  const angleError = Math.abs(((current.rotation - wanted.rot + 540) % 360) - 180);
  if (Math.abs(current.x * .0254 - wanted.x) > .0003 || Math.abs(current.y * .0254 - wanted.y) > .0003 || angleError > 1e-6 || current.layer !== 1) errors.push({ name, error: 'Unexpected pose', current });
  if (fixed.has(name)) {
    fixedChecked++;
    if (current.x !== old.x || current.y !== old.y || current.rotation !== old.rotation || c.getState_PrimitiveLock() !== old.locked) errors.push({ name, error: 'Fixed transform/lock changed' });
  }
  if (JSON.stringify(c.getState_Footprint()) !== JSON.stringify(old.footprint)) errors.push({ name, error: 'Footprint reference changed' });
  const pads = await c.getAllPins();
  if (pads.length !== old.pads.length) errors.push({ name, error: 'Pad count changed' });
  const angle = (current.rotation - old.rotation) * Math.PI / 180;
  for (const p of pads) {
    const previous = old.pads.find(q => q.pad === p.getState_PadNumber());
    if (!previous) { errors.push({ name, error: 'Unexpected pad number' }); continue; }
    const dx = previous.x - old.x, dy = previous.y - old.y;
    const x = current.x + dx * Math.cos(angle) - dy * Math.sin(angle);
    const y = current.y + dx * Math.sin(angle) + dy * Math.cos(angle);
    const error = Math.hypot(x - p.getState_X(), y - p.getState_Y());
    maxPadErrorMil = Math.max(error, maxPadErrorMil);
    if (error > .15) errors.push({ name, pad: previous.pad, error: 'Pad transform mismatch', distanceMil: error });
    if ((p.getState_Net() || '') !== (previous.net || '')) errors.push({ name, pad: previous.pad, error: 'Net changed' });
    padsChecked++;
  }
}
return { pcb: board, components: all.length, topComponents: top, fixedChecked, padsChecked, maxPadErrorMm: maxPadErrorMil * .0254, errors };

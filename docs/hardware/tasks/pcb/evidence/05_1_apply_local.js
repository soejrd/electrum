// One bounded, precondition-checked native placement batch. No routing/net edits.
const plan = JSON.parse(inputs.plan);
const board = '4f1e3261a2e5879a';
if ((await eda.dmt_SelectControl.getCurrentDocumentInfo())?.uuid !== board) throw Error('Wrong PCB');
const components = await eda.pcb_PrimitiveComponent.getAll();
if (components.length !== 277) throw Error('Component count changed');
const byName = new Map();
for (const c of components) {
  const name = c.getState_Designator();
  if (byName.has(name)) throw Error('Duplicate designator ' + name);
  byName.set(name, c);
}
const read = c => ({ id: c.getState_PrimitiveId(), x: c.getState_X(), y: c.getState_Y(), rotation: c.getState_Rotation(), layer: c.getState_Layer(), locked: c.getState_PrimitiveLock() });
const angleError = (a, b) => Math.abs(((a - b + 540) % 360) - 180);
for (const expected of plan.expected) {
  const c = byName.get(expected.designator);
  if (!c) throw Error('Missing ' + expected.designator);
  const now = read(c);
  if (now.id !== expected.id || Math.abs(now.x - expected.x) > .01 || Math.abs(now.y - expected.y) > .01 || angleError(now.rotation, expected.rotation) > 1e-6 || now.layer !== expected.layer || now.locked !== expected.locked) {
    throw Error('Changed precondition: ' + expected.designator + ' ' + JSON.stringify(now));
  }
}
const fixed = new Set(plan.fixed);
if (plan.moves.some(m => fixed.has(m.designator))) throw Error('Attempt to move fixed hardware');
const results = [];
for (const move of plan.moves) {
  if ((await eda.dmt_SelectControl.getCurrentDocumentInfo())?.uuid !== board) {
    results.push({ designator: move.designator, error: 'Document changed; stopped remaining moves' });
    break;
  }
  const c = byName.get(move.designator);
  try {
    const changed = await eda.pcb_PrimitiveComponent.modify(c, { x: move.x, y: move.y, rotation: move.rotation, layer: 1 });
    if (!changed) throw Error('modify returned no component');
    const now = read(changed);
    if (Math.abs(now.x - move.x) > .01 || Math.abs(now.y - move.y) > .01 || angleError(now.rotation, move.rotation) > 1e-6 || now.layer !== 1) throw Error('Pose readback mismatch');
    results.push({ designator: move.designator, applied: true });
  } catch (error) {
    results.push({ designator: move.designator, error: String(error) });
  }
}
return { batch: plan.batch, requested: plan.moves.length, applied: results.filter(r => r.applied).length, errors: results.filter(r => r.error), results };

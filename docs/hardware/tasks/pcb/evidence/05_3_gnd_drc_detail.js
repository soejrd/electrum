// Run native DRC and return GND connection-error groups with object details.
const res = await eda.pcb_Drc.check(true, false, true);
const out = { summary: [], gnd: [] };
function walk(node, path) {
  if (!node) return;
  if (Array.isArray(node)) { for (const n of node) walk(n, path); return; }
  if (node.list) { walk(node.list, path.concat(node.name || '')); return; }
  if (node.errorType) {
    const p = path.join('/');
    if (node.errorType === 'Connection Error') {
      const objs = (node.objs || []).map(o => String(o));
      const suf = [node.obj1 && node.obj1.suffix, node.obj2 && node.obj2.suffix].filter(Boolean);
      if (suf.some(s => /GND/.test(s)) || objs.length) {
        out.gnd.push({ group: p, objs, suf, pos: node.pos, idx: node.globalIndex });
      }
    }
  }
}
walk(res, []);
// summarize counts
function count(node, acc) {
  if (!node) return acc;
  if (Array.isArray(node)) { for (const n of node) count(n, acc); return acc; }
  if (node.list) { count(node.list, acc); return acc; }
  if (node.errorType) { acc[node.errorType] = (acc[node.errorType] || 0) + 1; }
  return acc;
}
out.summary = count(res, {});
out.gnd = out.gnd.filter(g => g.suf.some(s => /GND/.test(s)));
return out;

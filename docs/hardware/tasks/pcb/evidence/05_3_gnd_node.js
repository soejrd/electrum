// Return the full DRC connection-error node for LED7_2 and C71_2.
const res = await eda.pcb_Drc.check(true, false, true);
const out = [];
function walk(node) {
  if (!node) return;
  if (Array.isArray(node)) { for (const n of node) walk(n); return; }
  if (node.list) { walk(node.list); return; }
  if (node.errorType === 'Connection Error') {
    const suf = [node.obj1 && node.obj1.suffix, node.obj2 && node.obj2.suffix].filter(Boolean).join(' | ');
    if (/LED7_2|C71_2|e772/.test(suf)) out.push(node);
  }
}
walk(res);
return out;

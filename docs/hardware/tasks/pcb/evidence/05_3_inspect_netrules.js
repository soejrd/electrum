// Inspect current net rules structure (phase 5.3)
const expectedDocument = '4f1e3261a2e5879a';
const doc = await eda.dmt_SelectControl.getCurrentDocumentInfo();
if (doc?.uuid !== expectedDocument || doc?.documentType !== 3) throw new Error('Target PCB is not active');
const netRules = await eda.pcb_Drc.getNetRules();
const summary = netRules.map(r => ({
  type: r.type,
  name: r.name,
  keys: Object.keys(r),
  ruleKeyValue: r.ruleKeyValue,
  subCount: Array.isArray(r.sub) ? r.sub.length : undefined,
  subSample: Array.isArray(r.sub) ? r.sub.slice(0, 2).map(s => ({ name: s.name, keys: Object.keys(s), ruleKeyValue: s.ruleKeyValue })) : undefined,
}));
return { count: netRules.length, summary: summary.slice(0, 6), types: [...new Set(netRules.map(r => r.type))] };

// Reset router-added per-net DRC preset references back to "default" (phase 5.3)
// The 5.2 baseline had empty ruleKeyValue on every net selector; batch A's runAll()
// wrote copilot_router_* presets onto all 164 nets, which then flagged pre-existing
// 0.102 mm-spaced and 2 mm-wide copper as violations.
const expectedDocument = '4f1e3261a2e5879a';
const doc = await eda.dmt_SelectControl.getCurrentDocumentInfo();
if (doc?.uuid !== expectedDocument || doc?.documentType !== 3) throw new Error('Target PCB is not active');

const PRESET_FIELDS = [
  'Safe Spacing', 'Copper Safe Spacing', 'Plane Safe Spacing', 'Track',
  'Blind/Buried Via', 'Via Size', 'Plane Zone', 'Copper Zone',
  'Solder Mask Expansion', 'Paste Mask Expansion', 'Net Length Range',
  'Net Length Tolerance', 'Creepage Distance',
];

const netRules = await eda.pcb_Drc.getNetRules();
let changed = 0;
const touched = [];
function resetRule(rule, label) {
  let local = 0;
  for (const field of PRESET_FIELDS) {
    const value = rule[field];
    if (typeof value === 'string' && value.startsWith('copilot_router_')) {
      rule[field] = 'default';
      local++;
    }
  }
  if (local) { changed += local; touched.push({ label, fields: local }); }
}
for (const rule of netRules) {
  resetRule(rule, `${rule.type}:${rule.name}`);
  if (Array.isArray(rule.sub)) for (const sub of rule.sub) resetRule(sub, `${rule.type}:${rule.name}/${sub.name}`);
}
const ok = await eda.pcb_Drc.overwriteNetRules(netRules);
const after = await eda.pcb_Drc.getNetRules();
let remaining = 0;
for (const rule of after) {
  for (const field of PRESET_FIELDS) {
    if (typeof rule[field] === 'string' && rule[field].startsWith('copilot_router_')) remaining++;
  }
  if (Array.isArray(rule.sub)) for (const sub of rule.sub) {
    for (const field of PRESET_FIELDS) {
      if (typeof sub[field] === 'string' && sub[field].startsWith('copilot_router_')) remaining++;
    }
  }
}
return { overwrite_ok: ok, changed_fields: changed, touched_count: touched.length, remaining_router_refs: remaining, sample: touched.slice(0, 5) };

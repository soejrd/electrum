// Restore the saved baseline DRC rule configuration and net rules (phase 5.3)
// Used after a runAll() routing transaction, which rewrites the board's DRC presets.
const expectedDocument = '4f1e3261a2e5879a';
const doc = await eda.dmt_SelectControl.getCurrentDocumentInfo();
if (doc?.uuid !== expectedDocument || doc?.documentType !== 3) throw new Error('Target PCB is not active');
const baselineConfig = JSON.parse(inputs.ruleconfig);
const baselineNetRules = JSON.parse(inputs.netrules);
const configOk = await eda.pcb_Drc.overwriteCurrentRuleConfiguration(baselineConfig.config);
const netOk = await eda.pcb_Drc.overwriteNetRules(baselineNetRules);
const after = await eda.pcb_Drc.getCurrentRuleConfiguration();
const afterNets = await eda.pcb_Drc.getNetRules();
return {
  config_ok: configOk,
  net_ok: netOk,
  config_name: after?.name,
  net_rule_count: afterNets.length,
  global: after?.config ? {
    track: after.config.Physics?.Track,
    via: after.config.Physics?.['Via Size'],
  } : null,
};

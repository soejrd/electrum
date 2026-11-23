// Save the current (baseline) DRC rule configuration to a local file (phase 5.3)
import {writeFile} from 'node:fs/promises';
const expectedDocument = '4f1e3261a2e5879a';
const doc = await eda.dmt_SelectControl.getCurrentDocumentInfo();
if (doc?.uuid !== expectedDocument || doc?.documentType !== 3) throw new Error('Target PCB is not active');
const current = await eda.pcb_Drc.getCurrentRuleConfiguration();
const netRules = await eda.pcb_Drc.getNetRules();
await writeFile('A:/dev/md/md-controller/docs/hardware/tasks/pcb/evidence/05_3_baseline_ruleconfig.json', JSON.stringify(current, null, 2));
await writeFile('A:/dev/md/md-controller/docs/hardware/tasks/pcb/evidence/05_3_baseline_netrules.json', JSON.stringify(netRules, null, 2));
return { name: current?.name, configKeys: current?.config ? Object.keys(current.config) : null, netRuleCount: netRules.length };

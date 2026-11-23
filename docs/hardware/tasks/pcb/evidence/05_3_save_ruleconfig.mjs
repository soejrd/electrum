import {connect} from 'file:///C:/Users/Sjoerd/.dsh/mcp/easyeda-copilot/node_modules/easyeda-copilot-mcp/dist/lib/node/index.mjs';
import {writeFile} from 'node:fs/promises';
const session = await connect({instanceId: '2711314c-9504-47e7-86f2-af7922c2f919', documentUuid: '4f1e3261a2e5879a'});
try {
  const result = await session.eval(`
    const current = await eda.pcb_Drc.getCurrentRuleConfiguration();
    const netRules = await eda.pcb_Drc.getNetRules();
    return { current, netRules };
  `);
  await writeFile('A:/dev/md/md-controller/docs/hardware/tasks/pcb/evidence/05_3_baseline_ruleconfig.json', JSON.stringify(result.current, null, 2));
  await writeFile('A:/dev/md/md-controller/docs/hardware/tasks/pcb/evidence/05_3_baseline_netrules.json', JSON.stringify(result.netRules, null, 2));
  console.log(JSON.stringify({name: result.current?.name, configKeys: result.current?.config ? Object.keys(result.current.config) : null, netRuleCount: result.netRules.length}));
} finally { await session.close(); }

// Inspect GND net rule fields after edit (phase 5.3)
const expectedDocument = '4f1e3261a2e5879a';
const doc = await eda.dmt_SelectControl.getCurrentDocumentInfo();
if (doc?.uuid !== expectedDocument || doc?.documentType !== 3) throw new Error('Target PCB is not active');
const netRules = await eda.pcb_Drc.getNetRules();
const cls = netRules.find(r => r.type === 'netClass' && r.name === 'GND');
return { cls, allTypes: netRules.map(r => r.type + ':' + r.name).filter(n => n.includes('GND')) };

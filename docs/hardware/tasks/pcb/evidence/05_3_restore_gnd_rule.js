// Restore the 5.2 GND copper-zone rule on the GND net member rule (phase 5.3)
const expectedDocument = '4f1e3261a2e5879a';
const doc = await eda.dmt_SelectControl.getCurrentDocumentInfo();
if (doc?.uuid !== expectedDocument || doc?.documentType !== 3) throw new Error('Target PCB is not active');

const netRules = await eda.pcb_Drc.getNetRules();
const cls = netRules.find(r => r.type === 'netClass' && r.name === 'GND');
if (!cls || !Array.isArray(cls.sub)) throw new Error('No GND net class with sub rules');
const member = cls.sub.find(s => s.name === 'GND');
if (!member) throw new Error('No GND member rule');
member['Copper Zone'] = 'copilot_router_zone_0_copper';
member['Copper Safe Spacing'] = 'copilot_router_zone_0_spacing';
const ok = await eda.pcb_Drc.overwriteNetRules(netRules);
const after = await eda.pcb_Drc.getNetRules();
const cls2 = after.find(r => r.type === 'netClass' && r.name === 'GND');
const m2 = cls2.sub.find(s => s.name === 'GND');
return { overwrite_ok: ok, gnd: { copperZone: m2['Copper Zone'], copperSpacing: m2['Copper Safe Spacing'] } };

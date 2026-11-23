// Drop the leftover bridge stub: its far end dangles where the redundant via was.
// If the D47_2 island needs it, DRC will report D47_2 open again and a pour-safe
// via site will be planned instead.
const board='4f1e3261a2e5879a';
if((await eda.dmt_SelectControl.getCurrentDocumentInfo())?.uuid!==board)throw Error('Wrong PCB');
const del=['2126a6c5f4cb32ad'];
const report={deleted:[],errors:[],rebuilds:[]};
if(await eda.pcb_PrimitiveLine.delete(del))report.deleted=del;else report.errors.push('line delete failed');
for(const p of await eda.pcb_PrimitivePour.getAll())report.rebuilds.push(!!await p.rebuildCopperRegion());
const drc=await eda.pcb_Drc.check(true,false,true);
return {report,drcSummary:drc.map(c=>({name:c.name,count:c.list.reduce((n,g)=>n+g.list.length,0)}))};

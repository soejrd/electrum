// Remove the relocated GND via that landed in an L2 pour void (its island is
// already tied through the pre-existing GND via 0.06 mm from the old position).
// The short bridge track is left in place for now; the pour rebuild follows.
const board='4f1e3261a2e5879a';
if((await eda.dmt_SelectControl.getCurrentDocumentInfo())?.uuid!==board)throw Error('Wrong PCB');
const del=['1c074de29d6d925a'];
const report={deleted:[],errors:[],rebuilds:[]};
if(await eda.pcb_PrimitiveVia.delete(del))report.deleted=del;else report.errors.push('via delete failed');
for(const p of await eda.pcb_PrimitivePour.getAll())report.rebuilds.push(!!await p.rebuildCopperRegion());
const drc=await eda.pcb_Drc.check(true,false,true);
return {report,drcSummary:drc.map(c=>({name:c.name,count:c.list.reduce((n,g)=>n+g.list.length,0)}))};

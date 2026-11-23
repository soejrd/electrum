// Tie the D47_2 GND island to C59_2 (already pour-connected).
const board='4f1e3261a2e5879a';
if((await eda.dmt_SelectControl.getCurrentDocumentInfo())?.uuid!==board)throw Error('Wrong PCB');
const tracks=[];
const report={tracks:[],errors:[],rebuilds:[]};
for(const [layer,x1,y1,x2,y2,w] of tracks){try{const p=await eda.pcb_PrimitiveLine.create('GND',layer,x1,y1,x2,y2,w);if(p)report.tracks.push(p.getState_PrimitiveId());else report.errors.push('line null '+x1+','+y1);}catch(e){report.errors.push('line '+x1+','+y1+': '+e.message);}}
for(const p of await eda.pcb_PrimitivePour.getAll())report.rebuilds.push(!!await p.rebuildCopperRegion());
const drc=await eda.pcb_Drc.check(true,false,true);
const gnd=drc.find(c=>c.name==='Connection Error')?.list.find(g=>g.name==='GND');
return {report,gndOpen:gnd?gnd.list.map(i=>({obj:i.obj1.suffix,type:i.obj1.typeName,pos:[Math.round(i.pos.x*.254*100)/100,Math.round(i.pos.y*.254*100)/100]})):[]};

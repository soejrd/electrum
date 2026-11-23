// Correct the clearance errors from the first local-repair pass.
const board='4f1e3261a2e5879a';
if((await eda.dmt_SelectControl.getCurrentDocumentInfo())?.uuid!==board)throw Error('Wrong PCB');
const removeIds=["cc70b144ea3584f6", "44faafb17eae483f", "cd7ada55a461570f", "22ce63501b6a68e4", "e9430d02b79cc9c8", "cc0ae50d4bf8aac6", "e2b12744b602df32", "617337a445aea340", "3a4269c25c96a059", "14cb9abf50cee565"];
const target=[866.141732, 3346.456693];
const expectedC56=[929.134, 3314.961];
const all=await eda.pcb_PrimitiveComponent.getAll();
const c56=all.find(c=>c.getState_Designator()==='C56');
if(!c56)throw Error('C56 missing');
if(Math.abs(c56.getState_X()-expectedC56[0])>.1||Math.abs(c56.getState_Y()-expectedC56[1])>.1)throw Error('Unexpected C56 pose '+c56.getState_X()+','+c56.getState_Y());
const lineAll=await eda.pcb_PrimitiveLine.getAll();
const viaAll=await eda.pcb_PrimitiveVia.getAll();
const report={removed:[],moved:[],vias:[],tracks:[],errors:[],rebuilds:[]};
for(const id of removeIds){
 if(lineAll.some(p=>p.getState_PrimitiveId()===id)){if(await eda.pcb_PrimitiveLine.delete([id]))report.removed.push(id);else report.errors.push('line delete '+id);}
 else if(viaAll.some(p=>p.getState_PrimitiveId()===id)){if(await eda.pcb_PrimitiveVia.delete([id]))report.removed.push(id);else report.errors.push('via delete '+id);}}
if(!await eda.pcb_PrimitiveComponent.modify(c56.getState_PrimitiveId(),{x:target[0],y:target[1]}))report.errors.push('C56 move failed');else report.moved.push('C56');
const vias=[];
for(const [net,x,y] of vias){try{const v=await eda.pcb_PrimitiveVia.create(net,x,y,.305/.0254,.61/.0254);if(v)report.vias.push(v.getState_PrimitiveId());else report.errors.push('via null');}catch(e){report.errors.push('via '+e.message);}}
const tracks=[["EFUSE_DVDT", 1, 838.5827, 3346.4646, 838.5827, 3385.252, 393.700787], ["EFUSE_DVDT", 1, 838.5827, 3385.252, 843.1063, 3389.7756, 393.700787], ["5V_MAIN", 1, 817.5, 3425.200787, 817.5, 3501.968504, 393.700787], ["5V_MAIN", 1, 817.5, 3501.968504, 917.322835, 3501.968504, 393.700787], ["5V_MAIN", 1, 917.322835, 3501.968504, 917.322835, 3425.19685, 393.700787]];
for(const [net,layer,x1,y1,x2,y2,w] of tracks){try{const p=await eda.pcb_PrimitiveLine.create(net,layer,x1,y1,x2,y2,w);if(p)report.tracks.push(p.getState_PrimitiveId());else report.errors.push('line null '+net);}catch(e){report.errors.push('line '+net+' '+e.message);}}
for(const p of await eda.pcb_PrimitivePour.getAll())report.rebuilds.push(!!await p.rebuildCopperRegion());
const drc=await eda.pcb_Drc.check(true,false,true);
return {report,drcSummary:drc.map(c=>({name:c.name,count:c.list.reduce((n,g)=>n+g.list.length,0)}))};

const board='4f1e3261a2e5879a';
if((await eda.dmt_SelectControl.getCurrentDocumentInfo())?.uuid!==board)throw Error('Wrong PCB');
const all=await eda.pcb_PrimitiveComponent.getAll();
const changes=[{name:'R28',from:[20.5,89],to:[24,91]},{name:'C56',from:[22,85],to:[23,84.5]}];
for(const s of changes){s.c=all.find(c=>c.getState_Designator()===s.name);if(!s.c||Math.hypot(s.c.getState_X()*.0254-s.from[0],s.c.getState_Y()*.0254-s.from[1])>.003)throw Error('Changed '+s.name);}
const oldDVDT=(await eda.pcb_PrimitiveLine.getAll('EFUSE_DVDT')).map(p=>p.getState_PrimitiveId());
if(oldDVDT.length&&!await eda.pcb_PrimitiveLine.delete(oldDVDT))throw Error('DVDT delete failed');
for(const s of changes)await eda.pcb_PrimitiveComponent.modify(s.c.getState_PrimitiveId(),{x:s.to[0]/.0254,y:s.to[1]/.0254});
const added=[];
for(const [net,pts] of [['PWR_IN',[[20.265,88.8],[20.9,88.8]]],['5V_MAIN',[[20.875,85.33],[21.51,85.33]]]])
 for(const a of pts){const v=await eda.pcb_PrimitiveVia.create(net,...a.map(x=>x/.0254),.305/.0254,.61/.0254);if(!v)throw Error('Via failed');added.push(v.getState_PrimitiveId());}
const paths=[
 ['PWR_IN',1,.254,[[20.26412,87.00008],[20.26412,88.8],[20.9,88.8]]],
 ['PWR_IN',2,.5,[[20.265,88.8],[20.9,88.8]]],
 ['PWR_IN',2,1,[[20.265,88.8],[20.265,92],[15.5592,96.7058],[10.541,96.7058]]],
 ['PWR_IN',2,.5,[[18.5,86.8],[20.265,88.565],[20.265,88.8]]],
 ['5V_MAIN',1,.254,[[20.7645,87.00008],[20.7645,85.4405],[20.875,85.33],[21.51,85.33]]],
 ['5V_MAIN',2,.5,[[20.875,85.33],[21.51,85.33]]],
 ['5V_MAIN',2,1,[[20.875,85.33],[22.545,87],[23.3,87]]],
 ['EFUSE_DVDT',1,.127,[[21.41474,86.10092],[21.8,86.10092],[22.3,85.60092],[22.3,84.5]]]
];
for(const [net,layer,width,pts] of paths)for(let i=1;i<pts.length;i++){
 if((await eda.dmt_SelectControl.getCurrentDocumentInfo())?.uuid!==board)throw Error('Wrong PCB');
 const p=await eda.pcb_PrimitiveLine.create(net,layer,...pts[i-1].map(x=>x/.0254),...pts[i].map(x=>x/.0254),width/.0254);if(!p)throw Error('Line failed');added.push(p.getState_PrimitiveId());
}
const rebuilds=[];for(const p of await eda.pcb_PrimitivePour.getAll())rebuilds.push(!!await p.rebuildCopperRegion());
return {moved:changes.map(s=>({name:s.name,from:s.from,to:s.to})),deletedDVDT:oldDVDT,added,rebuilds};

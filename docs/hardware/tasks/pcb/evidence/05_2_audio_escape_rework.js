const board='4f1e3261a2e5879a';
if((await eda.dmt_SelectControl.getCurrentDocumentInfo())?.uuid!==board)throw Error('Wrong PCB');
const all=await eda.pcb_PrimitiveComponent.getAll();
const c=all.find(c=>c.getState_Designator()==='C63');
if(Math.abs(c.getState_X()*.0254-43)>.002||Math.abs(c.getState_Y()*.0254-81.5)>.002)throw Error('C63 changed');
const deleted=[];
for(const net of ['HEADPHONE_INL','HEADPHONE_INL_MINUS']){
 const lines=await eda.pcb_PrimitiveLine.getAll(net,1);
 for(const line of lines){deleted.push({id:line.getState_PrimitiveId(),net});if(!await eda.pcb_PrimitiveLine.delete(line))throw Error('Delete failed');}
}
for(const id of ['17506e4587805849','cd5b212739180f18']){
 const line=await eda.pcb_PrimitiveLine.get(id);
 if(!line||line.getState_Net()!=='EFUSE_OVLO')throw Error('Unexpected OVLO repair target');
 if(!await eda.pcb_PrimitiveLine.delete(line))throw Error('Delete failed');deleted.push({id,net:'EFUSE_OVLO'});
}
await eda.pcb_PrimitiveComponent.modify(c.getState_PrimitiveId(),{x:41/.0254,y:79/.0254});
const paths=[
 {net:'EFUSE_OVLO',w:.127,layer:1,p:[[19.2,87.22614],[19.2,87.5],[18.95,87.5]]},
 {net:'HEADPHONE_INL_MINUS',w:.254,layer:1,p:[[42.25036,82.55],[42.25036,81.2],[41.65036,80.6],[40.3,80.6],[40.3,79]]},
 {net:'HEADPHONE_INL',w:.254,layer:1,p:[[42.75074,82.55],[42.75074,80.44976],[43,80.2005]]},
 {net:'HEADPHONE_INR',w:.254,layer:1,p:[[43.25112,82.55],[43.25112,81.8],[43.5,81.55112],[43.5,81.2]]},
 {net:'HEADPHONE_INR',w:.254,layer:2,p:[[43.5,81.2],[44,81.7],[44,83.9],[46.2,83.9]]},
 {net:'HEADPHONE_INR',w:.254,layer:1,p:[[46.2,83.9],[45.79874,83.49874],[45.79874,82.99958]]}
];
const created=[];
for(const a of [[43.5,81.2],[46.2,83.9]]){
 const v=await eda.pcb_PrimitiveVia.create('HEADPHONE_INR',a[0]/.0254,a[1]/.0254,.305/.0254,.61/.0254);
 if(!v)throw Error('Via unconfirmed');created.push(v.getState_PrimitiveId());
}
for(const path of paths)for(let i=1;i<path.p.length;i++){
 if((await eda.dmt_SelectControl.getCurrentDocumentInfo())?.uuid!==board)throw Error('Wrong PCB');
 const [a,b]=[path.p[i-1],path.p[i]];
 const line=await eda.pcb_PrimitiveLine.create(path.net,path.layer,a[0]/.0254,a[1]/.0254,b[0]/.0254,b[1]/.0254,path.w/.0254);
 if(!line)throw Error('Line unconfirmed');created.push(line.getState_PrimitiveId());
}
return {moved:'C63',native_mm:[41,79],deleted,created};

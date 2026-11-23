const board='4f1e3261a2e5879a';
if((await eda.dmt_SelectControl.getCurrentDocumentInfo())?.uuid!==board)throw Error('Wrong PCB');
const paths=[
 {net:'EFUSE_ILM',width:.254,points:[[21.40458,87.22614],[22.49932,87.22614],[22.49932,88.24722]]},
 // Low-current sense escape through the C54 pad gap; process-compatible local width.
 {net:'EFUSE_OVLO',width:.127,points:[[19.5961,87.22614],[19.2,87.22614],[19.0,87.42614],[18.95,87.5],[16.952,87.5]]},
 {net:'HEADPHONE_INL',width:.254,points:[[42.75074,82.55],[42.75074,82.05],[43,81.80074],[43,80.2005]]}
];
const created=[];
for(const path of paths){
 for(let i=1;i<path.points.length;i++){
  if((await eda.dmt_SelectControl.getCurrentDocumentInfo())?.uuid!==board)throw Error('Wrong PCB');
  const [a,b]=[path.points[i-1],path.points[i]];
  const line=await eda.pcb_PrimitiveLine.create(path.net,1,a[0]/.0254,a[1]/.0254,b[0]/.0254,b[1]/.0254,path.width/.0254);
  if(!line)throw Error('Line creation unconfirmed');
  created.push({id:line.getState_PrimitiveId(),net:path.net,width:path.width});
 }
}
return {created};

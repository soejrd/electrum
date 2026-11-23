import {connect} from 'file:///C:/Users/Sjoerd/.dsh/mcp/easyeda-copilot/node_modules/easyeda-copilot-mcp/dist/lib/node/index.mjs';
import {writeFile} from 'node:fs/promises';
const prefix=process.argv[2] || '05_3_baseline';
const session=await connect({instanceId:'2711314c-9504-47e7-86f2-af7922c2f919',documentUuid:'4f1e3261a2e5879a'});
try {
  const result=await session.eval(`
    const components=[];
    for(const c of await eda.pcb_PrimitiveComponent.getAll()) components.push({
      designator:c.getState_Designator(),id:c.getState_PrimitiveId(),x:c.getState_X(),y:c.getState_Y(),rotation:c.getState_Rotation(),layer:c.getState_Layer(),locked:c.getState_PrimitiveLock(),footprint:c.getState_Footprint(),
      pads:(await c.getAllPins()).map(p=>({id:p.getState_PrimitiveId(),n:p.getState_PadNumber(),net:p.getState_Net(),x:p.getState_X(),y:p.getState_Y(),rot:p.getState_Rotation(),shape:p.getState_Pad(),layer:p.getState_Layer()}))
    });
    const tracks=(await eda.pcb_PrimitiveLine.getAll()).filter(p=>[1,2].includes(p.getState_Layer())).map(p=>({id:p.getState_PrimitiveId(),net:p.getState_Net(),layer:p.getState_Layer(),x1:p.getState_StartX(),y1:p.getState_StartY(),x2:p.getState_EndX(),y2:p.getState_EndY(),width:p.getState_LineWidth()}));
    const vias=(await eda.pcb_PrimitiveVia.getAll()).map(p=>({id:p.getState_PrimitiveId(),net:p.getState_Net(),x:p.getState_X(),y:p.getState_Y(),diameter:p.getState_Diameter(),drill:p.getState_HoleDiameter()}));
    const pours=(await eda.pcb_PrimitivePour.getAll()).map(p=>({id:p.getState_PrimitiveId(),net:p.getState_Net(),layer:p.getState_Layer(),polygon:p.getState_ComplexPolygon()}));
    const filled=(await eda.pcb_PrimitivePoured.getAll()).map(p=>({pour:p.getState_PourPrimitiveId(),fills:p.getState_PourFills()}));
    const drc=await eda.pcb_Drc.check(true,false,true);
    return {components,tracks,vias,pours,filled,drc,source:await eda.sys_FileManager.getDocumentSource()};
  `);
  await writeFile(new URL('./'+prefix+'_snapshot.json',import.meta.url),JSON.stringify({checkpoint:session.lastCheckpoint,...result},null,2));
  await writeFile(new URL('./'+prefix+'_source.txt',import.meta.url),result.source);
  console.log(JSON.stringify({checkpoint:session.lastCheckpoint,components:result.components.length,tracks:result.tracks.length,vias:result.vias.length,pours:result.pours.length}));
} finally {await session.close();}

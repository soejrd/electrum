// Native CC escape repair and a width-preserving local 3.3 V detour.
import {connect} from 'file:///C:/Users/Sjoerd/AppData/Roaming/npm/node_modules/easyeda-copilot-mcp/dist/lib/node/index.mjs';
import {readFile,writeFile} from 'node:fs/promises';
const load=async n=>JSON.parse(await readFile(new URL('./'+n,import.meta.url),'utf8'));
const p=await load('05_rework_CC_local_plan.json'),b=await load(p.baseline);
if(!p.local_geometry_checked||p.failed.length)throw Error('Unchecked plan');
const rec=s=>s.split(/\r?\n/).filter(l=>l.trim()&&JSON.parse(l.split('||')[0]).type!=='DOCHEAD').sort().join('\n');
const session=await connect({instanceId:'2711314c-9504-47e7-86f2-af7922c2f919',documentUuid:'4f1e3261a2e5879a',checkpointScope:'5 CC escapes and local rail detour'});
let report={checkpoint:session.lastCheckpoint,status:'started'};
try{
 const current=await session.eval(`if((await eda.dmt_SelectControl.getCurrentDocumentInfo())?.uuid!=='4f1e3261a2e5879a')throw Error('Wrong PCB');return await eda.sys_FileManager.getDocumentSource();`);
 if(rec(current)!==rec(b.source))throw Error('Board changed after planning');
 report.edits=await session.eval(`
  if((await eda.dmt_SelectControl.getCurrentDocumentInfo())?.uuid!=='4f1e3261a2e5879a')throw Error('Wrong PCB');
  const p=${JSON.stringify(p)},all=await eda.pcb_PrimitiveLine.getAll();
  for(const t of p.delete_lines){const l=all.find(l=>l.getState_PrimitiveId()===t.id);if(!l||l.getState_Net()!=='3V3_PANEL'||Math.max(Math.abs(l.getState_StartX()-t.x1),Math.abs(l.getState_EndY()-t.y2))>.01)throw Error('Changed branch');}
  if(!await eda.pcb_PrimitiveLine.delete(p.delete_lines.map(t=>t.id)))throw Error('Deletion unconfirmed');
  const created={power:[],escapes:[]};const path=p.power_detour.points_mm;
  for(let i=1;i<path.length;i++){const a=path[i-1],b=path[i];const t=await eda.pcb_PrimitiveLine.create('3V3_PANEL',1,a[0]/.0254,a[1]/.0254,b[0]/.0254,b[1]/.0254,.5/.0254);if(!t)throw Error('Power line failed');created.power.push(t.getState_PrimitiveId());}
  for(const s of p.plan){const v=await eda.pcb_PrimitiveVia.create(s.net,s.via_mm[0]/.0254,s.via_mm[1]/.0254,12,20);if(!v)throw Error('Via failed '+s.net);const t=await eda.pcb_PrimitiveLine.create(s.net,1,s.start_mm[0]/.0254,s.start_mm[1]/.0254,s.via_mm[0]/.0254,s.via_mm[1]/.0254,s.width_mm/.0254);if(!t)throw Error('Escape failed '+s.net);created.escapes.push({net:s.net,via:v.getState_PrimitiveId(),track:t.getState_PrimitiveId()});}
  return created;
 `);
 report.checks=await session.eval(await readFile(new URL('./05_3_refill_drc.js',import.meta.url),'utf8'));report.status='applied';
 console.log(JSON.stringify({checkpoint:report.checkpoint,status:report.status,drc:report.checks.summary}));
}catch(e){report.status='failed';report.error=String(e);throw e;}
finally{await writeFile(new URL('./05_rework_CC_apply.json',import.meta.url),JSON.stringify(report,null,2));await session.close();}

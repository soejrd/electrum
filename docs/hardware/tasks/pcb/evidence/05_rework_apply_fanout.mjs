// Apply the checked local U3 escape plan through the EasyEDA MCP SDK.
import {connect} from 'file:///C:/Users/Sjoerd/AppData/Roaming/npm/node_modules/easyeda-copilot-mcp/dist/lib/node/index.mjs';
import {readFile,writeFile} from 'node:fs/promises';
const read=async n=>JSON.parse(await readFile(new URL('./'+n,import.meta.url),'utf8'));
const plan=await read('05_rework_manual_fanout_plan.json');
if(plan.failed.length||plan.retained_copper_conflicts.length||plan.plan.length!==50)throw Error('Plan not verified');
const baseline=await read('05_rework_baseline_snapshot.json');
const records=s=>s.split(/\r?\n/).filter(l=>l.trim()&&JSON.parse(l.split('||')[0]).type!=='DOCHEAD').sort().join('\n');
const session=await connect({instanceId:'2711314c-9504-47e7-86f2-af7922c2f919',documentUuid:'4f1e3261a2e5879a',checkpointScope:'5 U3 native staggered escape repair'});
const report={checkpoint:null,deleted:null,batches:[],status:'started'};
try{
 report.checkpoint=session.lastCheckpoint;
 const current=await session.eval(`if((await eda.dmt_SelectControl.getCurrentDocumentInfo())?.uuid!=='4f1e3261a2e5879a')throw Error('Wrong PCB'); return await eda.sys_FileManager.getDocumentSource();`);
 if(records(current)!==records(baseline.source))throw Error('Board changed since planning');
 report.deleted=await session.eval(`
  if((await eda.dmt_SelectControl.getCurrentDocumentInfo())?.uuid!=='4f1e3261a2e5879a')throw Error('Wrong PCB');
  const expected=${JSON.stringify(plan)};
  const ls=await eda.pcb_PrimitiveLine.getAll(),vs=await eda.pcb_PrimitiveVia.getAll();
  for(const t of expected.deleted_line_preconditions){const l=ls.find(l=>l.getState_PrimitiveId()===t.id);if(!l||l.getState_Net()!==t.net||Math.max(Math.abs(l.getState_StartX()-t.x1),Math.abs(l.getState_StartY()-t.y1),Math.abs(l.getState_EndX()-t.x2),Math.abs(l.getState_EndY()-t.y2))>.01)throw Error('Changed line '+t.id);}
  for(const t of expected.deleted_via_preconditions){const v=vs.find(v=>v.getState_PrimitiveId()===t.id);if(!v||v.getState_Net()!==t.net||Math.max(Math.abs(v.getState_X()-t.x),Math.abs(v.getState_Y()-t.y))>.01)throw Error('Changed via '+t.id);}
  if(!await eda.pcb_PrimitiveLine.delete(expected.delete_lines))throw Error('Line deletion unconfirmed');
  if(!await eda.pcb_PrimitiveVia.delete(expected.delete_vias))throw Error('Via deletion unconfirmed');
  return {lines:expected.delete_lines.length,vias:expected.delete_vias.length};
 `);
 console.log(JSON.stringify({checkpoint:report.checkpoint,deleted:report.deleted}));
 for(let i=0;i<plan.plan.length;i+=10){
  const batch=plan.plan.slice(i,i+10);
  const result=await session.eval(`
   if((await eda.dmt_SelectControl.getCurrentDocumentInfo())?.uuid!=='4f1e3261a2e5879a')throw Error('Wrong PCB');
   const specs=${JSON.stringify(batch)},out=[];
   for(const s of specs){
    const v=await eda.pcb_PrimitiveVia.create(s.net,s.via_mm[0]/.0254,s.via_mm[1]/.0254,12,20);if(!v)throw Error('Via failed '+s.net);
    const t=await eda.pcb_PrimitiveLine.create(s.net,1,s.start_mm[0]/.0254,s.start_mm[1]/.0254,s.via_mm[0]/.0254,s.via_mm[1]/.0254,5);if(!t)throw Error('Track failed '+s.net);
    out.push({net:s.net,via:v.getState_PrimitiveId(),track:t.getState_PrimitiveId()});
   }return out;
  `);
  report.batches.push(result);console.log(JSON.stringify({created:Math.min(i+10,50)}));
 }
 report.checks=await session.eval(await readFile(new URL('./05_3_refill_drc.js',import.meta.url),'utf8'));
 report.status='applied';console.log(JSON.stringify({status:report.status,drc:report.checks.summary}));
}catch(e){report.status='failed';report.error=String(e);throw e;}
finally{await writeFile(new URL('./05_rework_manual_fanout_apply.json',import.meta.url),JSON.stringify(report,null,2));await session.close();}

// Apply the jointly planned Top/Bottom U3 escape field through the MCP SDK.
import {connect} from 'file:///C:/Users/Sjoerd/AppData/Roaming/npm/node_modules/easyeda-copilot-mcp/dist/lib/node/index.mjs';
import {readFile,writeFile} from 'node:fs/promises';
const load=async n=>JSON.parse(await readFile(new URL('./'+n,import.meta.url),'utf8'));
const p=await load('05_rework_exit_field_plan.json'),b=await load(p.baseline),orphans=await load('05_rework_signal_orphans.json');
if(p.failed.length||p.plan.length!==50)throw Error('Incomplete exit plan');
const delLines=[...new Set([...p.delete_lines,...orphans.filter(o=>o.kind==='track').map(o=>o.id)])];
const delVias=[...new Set([...p.delete_vias,...orphans.filter(o=>o.kind==='via').map(o=>o.id)])];
const record=s=>s.split(/\r?\n/).filter(l=>l.trim()&&JSON.parse(l.split('||')[0]).type!=='DOCHEAD').sort().join('\n');
const session=await connect({instanceId:'2711314c-9504-47e7-86f2-af7922c2f919',documentUuid:'4f1e3261a2e5879a',checkpointScope:'5 U3 complete two-layer escape field'});
const report={checkpoint:session.lastCheckpoint,status:'started',batches:[]};
try{
 const source=await session.eval(`if((await eda.dmt_SelectControl.getCurrentDocumentInfo())?.uuid!=='4f1e3261a2e5879a')throw Error('Wrong PCB');return await eda.sys_FileManager.getDocumentSource();`);
 if(record(source)!==record(b.source))throw Error('Board changed since the coupled plan');
 report.precheck=await session.eval(`
  const p=${JSON.stringify(p)},lines=await eda.pcb_PrimitiveLine.getAll(),vias=await eda.pcb_PrimitiveVia.getAll();
  for(const s of p.plan){const v=vias.find(v=>v.getState_PrimitiveId()===s.via_id),l=lines.find(l=>l.getState_PrimitiveId()===s.top_track_id);if(!v||!l||v.getState_Net()!==s.net||l.getState_Net()!==s.net)throw Error('Escape identity changed '+s.net);}
  const dl=${JSON.stringify(delLines)},dv=${JSON.stringify(delVias)};
  if(dl.some(id=>!lines.some(l=>l.getState_PrimitiveId()===id))||dv.some(id=>!vias.some(v=>v.getState_PrimitiveId()===id)))throw Error('Deletion target missing');
  if(dl.length&&!await eda.pcb_PrimitiveLine.delete(dl))throw Error('Line deletion unconfirmed');
  if(dv.length&&!await eda.pcb_PrimitiveVia.delete(dv))throw Error('Via deletion unconfirmed');
  return {deletedLines:dl.length,deletedVias:dv.length,escapes:p.plan.length};
 `);
 for(let i=0;i<p.plan.length;i+=10){
  const out=await session.eval(`
   if((await eda.dmt_SelectControl.getCurrentDocumentInfo())?.uuid!=='4f1e3261a2e5879a')throw Error('Wrong PCB');
   const specs=${JSON.stringify(p.plan.slice(i,i+10))},out=[];
   for(const s of specs){
    const v=await eda.pcb_PrimitiveVia.modify(s.via_id,{x:s.via_mm[0]/.0254,y:s.via_mm[1]/.0254});if(!v)throw Error('Via move failed '+s.net);
    const first=s.segments[0];const t=await eda.pcb_PrimitiveLine.modify(s.top_track_id,{startX:first.a[0]/.0254,startY:first.a[1]/.0254,endX:first.b[0]/.0254,endY:first.b[1]/.0254});if(!t)throw Error('Top escape failed '+s.net);
    const added=[];for(const q of s.segments.slice(1)){const line=await eda.pcb_PrimitiveLine.create(s.net,q.layer,q.a[0]/.0254,q.a[1]/.0254,q.b[0]/.0254,q.b[1]/.0254,q.width_mm/.0254);if(!line)throw Error('Exit failed '+s.net);added.push({id:line.getState_PrimitiveId(),layer:q.layer});}
    out.push({net:s.net,via:s.via_id,top:s.top_track_id,added});
   }return out;
  `);report.batches.push(out);console.log(JSON.stringify({escapesApplied:Math.min(i+10,50)}));
 }
 report.checks=await session.eval(await readFile(new URL('./05_3_refill_drc.js',import.meta.url),'utf8'));report.status='applied';console.log(JSON.stringify({checkpoint:report.checkpoint,status:report.status,drc:report.checks.summary}));
}catch(e){report.status='failed';report.error=String(e);throw e;}
finally{await writeFile(new URL('./05_rework_exit_field_apply.json',import.meta.url),JSON.stringify(report,null,2));await session.close();}

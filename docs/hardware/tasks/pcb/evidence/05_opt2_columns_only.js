// Run through EasyEDA Copilot execute_js with input_files.config containing
// 05_opt2_columns_config.json. No pin-query or DRC APIs are used.
const config=JSON.parse(inputs.config);
const expected=config.documentUuid;
if((await eda.dmt_SelectControl.getCurrentDocumentInfo())?.uuid!==expected)throw new Error('Wrong schematic: refusing edit');
const source=await eda.sys_FileManager.getDocumentSource();
if(!source)throw new Error('No current source');
const raw=source.split('\n');
const records=raw.map((text,index)=>{
 const sep=text.indexOf('||');if(sep<0)return null;
 let body=text.slice(sep+2).trimEnd();if(body.endsWith('|'))body=body.slice(0,-1);
 return {index,text,h:JSON.parse(text.slice(0,sep)),b:JSON.parse(body)};
}).filter(Boolean);
const attrs=new Map(),comps=new Map(),byDesignator=new Map();
for(const r of records){
 if(r.h.type==='COMPONENT')comps.set(r.h.id,r);
 if(r.h.type==='ATTR'){
  if(!attrs.has(r.b.parentId))attrs.set(r.b.parentId,new Map());
  if(attrs.get(r.b.parentId).has(r.b.key)&&['NET','Name','Global Net Name','Designator','Symbol'].includes(r.b.key))throw new Error('Duplicate attribute '+r.b.parentId+'/'+r.b.key);
  attrs.get(r.b.parentId).set(r.b.key,r);
  if(r.b.key==='Designator'&&r.b.value){
   if(byDesignator.has(r.b.value))throw new Error('Duplicate designator '+r.b.value);
   byDesignator.set(r.b.value,r.b.parentId);
  }
 }
}
const lines=records.filter(r=>r.h.type==='LINE'&&r.b.lineGroup);
function touch(x,y,l){return Math.min(l.startX,l.endX)-1e-5<=x&&x<=Math.max(l.startX,l.endX)+1e-5&&Math.min(l.startY,l.endY)-1e-5<=y&&y<=Math.max(l.startY,l.endY)+1e-5&&Math.abs((x-l.startX)*(l.endY-l.startY)-(y-l.startY)*(l.endX-l.startX))<1e-4;}
function groupsAt(x,y){return [...new Set(lines.filter(r=>touch(x,y,r.b)).map(r=>r.b.lineGroup))];}
function getAttr(id,key){return attrs.get(id)?.get(key);}
const members=new Map();
for(const [id,r] of comps){
 const symbol=getAttr(id,'Symbol')?.b.value,ps=config.symbolPins[symbol];
 if(!ps)continue;
 for(const [number,sx,sy] of ps){
  const angle=-r.b.rotation*Math.PI/180;
  let x=sx*Math.cos(angle)+sy*Math.sin(angle),y=sx*Math.sin(angle)-sy*Math.cos(angle);
  if(r.b.isMirror)x=-x;
  x+=r.b.x;y+=r.b.y;
  for(const g of groupsAt(x,y)){
   if(!members.has(g))members.set(g,[]);
   members.get(g).push({id,number,designator:getAttr(id,'Designator')?.b.value||'',isFlag:Boolean(getAttr(id,'Global Net Name'))});
  }
 }
}
const edits=new Map(),additions=[],summary=[];
let ticket=Math.max(...records.map(r=>r.h.ticket||0));
function setValue(r,value,allowed){
 if(!r)throw new Error('Missing attribute');
 if(!allowed.has(r.b.value))throw new Error('Unexpected label '+r.h.id+': '+r.b.value);
 if(r.b.value===value)return;
 if(edits.has(r.h.id)&&edits.get(r.h.id).value!==value)throw new Error('Conflicting edit');
 edits.set(r.h.id,{r,value});
}
for(const t of config.targets){
 const id=byDesignator.get(t.designator),c=comps.get(id)?.b;
 if(!c)throw new Error('Missing '+t.designator);
 for(const k of ['x','y','rotation','isMirror','partId'])if(c[k]!==t.pose[k])throw new Error('Changed component pose/type '+t.designator+'/'+k);
 const groups=groupsAt(t.x,t.y);
 if(groups.length!==1)throw new Error(t.designator+' column has '+groups.length+' wire groups');
 const g=groups[0],attached=members.get(g)||[];
 if(!attached.some(p=>p.id===id&&p.number===t.number))throw new Error('Pin geometry mismatch '+t.designator);
 for(const p of attached)if(!(p.id===id&&p.number===t.number)&&!p.isFlag)throw new Error('Shared column stub at '+t.designator+' with '+p.designator+'.'+p.number);
 const allowed=new Set([t.original,t.observed,t.target]);
 if([...allowed].some(n=>!/^MATRIX_COL[1-9]$/.test(n)&&!/^\$1N\d+$/.test(n)))throw new Error('Unexpected captured net at '+t.designator);
 const net=getAttr(g,'NET');
 if(!net)throw new Error('Missing wire NET attribute at '+t.designator);
 const before=net.b.value;setValue(net,t.target,allowed);
 for(const p of attached)if(p.isFlag){
  setValue(getAttr(p.id,'Global Net Name'),t.target,allowed);
  setValue(getAttr(p.id,'Name'),t.target,allowed);
 }
 summary.push({designator:t.designator,pin:t.number,before,target:t.target,alreadyCorrect:before===t.target,wire:g});
}
// Validate every change before the single source write. Only column-name
// attribute values and their tickets change; preserve all other records verbatim.
for(const {r,value} of edits.values()){
 if(r.h.type!=='ATTR'||!['NET','Name','Global Net Name'].includes(r.b.key)||!/^MATRIX_COL[1-9]$/.test(value))throw new Error('Out-of-scope change');
 const h={...r.h,ticket:++ticket},b={...r.b,value};
 raw[r.index]=JSON.stringify(h)+'||'+JSON.stringify(b)+'|';
}
if((await eda.dmt_SelectControl.getCurrentDocumentInfo())?.uuid!==expected)throw new Error('Active document changed');
let accepted=true,saved=true;
if(edits.size){
 accepted=await eda.sys_FileManager.setDocumentSource(raw.join('\n'));
 if(!accepted)throw new Error('Source edit rejected');
 if((await eda.dmt_SelectControl.getCurrentDocumentInfo())?.uuid!==expected)throw new Error('Document changed before save');
 saved=await eda.sch_Document.save();
}
return {documentUuid:expected,accepted,saved,changedAttributes:edits.size,summary,beforeSource:source};

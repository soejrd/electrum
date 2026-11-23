// Relocate the three GND tie vias that break native hole-to-hole spacing.
const board='4f1e3261a2e5879a';
if((await eda.dmt_SelectControl.getCurrentDocumentInfo())?.uuid!==board)throw Error('Wrong PCB');
const del=["ad217f0df90878fc", "d2385be03f66a964", "f428668c14243241"];
const vias=[[1250.956693, 3711.133858, 24.015748, 12.007874], [4362.901575, 2509.834646, 24.015748, 12.007874]];
const tracks=[[1, 1228.9803, 3695.1654, 1250.956693, 3711.133858, 11.811024], [1, 4365.248, 2532.1535, 4362.901575, 2509.834646, 11.811024]];
const report={deleted:[],vias:[],tracks:[],errors:[],rebuilds:[]};
if(del.length){if(await eda.pcb_PrimitiveVia.delete(del))report.deleted=del;else report.errors.push('via delete failed');}
for(const [x,y,d,drill] of vias){try{const v=await eda.pcb_PrimitiveVia.create('GND',x,y,drill,d);if(v)report.vias.push(v.getState_PrimitiveId());else report.errors.push('via null '+x+','+y);}catch(e){report.errors.push('via '+x+','+y+': '+e.message);}}
for(const [layer,x1,y1,x2,y2,w] of tracks){try{const p=await eda.pcb_PrimitiveLine.create('GND',layer,x1,y1,x2,y2,w);if(p)report.tracks.push(p.getState_PrimitiveId());else report.errors.push('line null '+x1+','+y1);}catch(e){report.errors.push('line '+x1+','+y1+': '+e.message);}}
for(const p of await eda.pcb_PrimitivePour.getAll())report.rebuilds.push(!!await p.rebuildCopperRegion());
const drc=await eda.pcb_Drc.check(true,false,true);
return {report,drcSummary:drc.map(c=>({name:c.name,count:c.list.reduce((n,g)=>n+g.list.length,0)}))};

// Focused local phase-5.2 repairs: eFuse escapes, U7 supply, GND return stitching.
// Planned and clearance-verified against the live copper; do not replay blindly.
const board='4f1e3261a2e5879a';
if((await eda.dmt_SelectControl.getCurrentDocumentInfo())?.uuid!==board)throw Error('Wrong PCB');
const moves={"R28": [137.795276, 78.740157], "C56": [62.992126, -31.496063]};
const expected={"C56": [866.142, 3346.457], "R28": [807.087, 3503.937]};
const all=await eda.pcb_PrimitiveComponent.getAll();
for(const [d,dv] of Object.entries(moves)){const c=all.find(x=>x.getState_Designator()===d);if(!c)throw Error('Missing '+d);const e=expected[d];if(Math.abs(c.getState_X()-e[0])>.1||Math.abs(c.getState_Y()-e[1])>.1)throw Error('Unexpected pose for '+d+': '+c.getState_X()+','+c.getState_Y());c.__delta=dv;}
const oldDVDT=["4091edb30625cb7d", "fe6485f913ddb547"];
const existing=new Set((await eda.pcb_PrimitiveLine.getAll()).map(p=>p.getState_PrimitiveId()));
const toDelete=oldDVDT.filter(id=>existing.has(id));
const vias=[["PWR_IN", 797.799213, 3484.610236], ["GND", 1142.07874, 3714.598425], ["GND", 1230.161417, 3697.212598], ["GND", 1325.984252, 3847.082677], ["GND", 3860.681102, 3675.200787], ["GND", 4103.051181, 1888.440945], ["GND", 4400.098425, 2744.098425], ["GND", 4362.007874, 2537.295276], ["GND", 4704.866142, 1870.098425]];
const tracks=[["EFUSE_DVDT", 1, 843.1, 3389.8, 885.826772, 3334.645669, 10.0], ["PWR_IN", 1, 797.8, 3425.2, 797.799213, 3484.610236, 10.0], ["PWR_IN", 2, 797.799213, 3484.610236, 744.094488, 3433.070866, 39.370079], ["5V_MAIN", 1, 817.5, 3425.2, 818.897638, 3370.07874, 10.0], ["5V_MAIN", 1, 818.897638, 3370.07874, 822.834646, 3366.141732, 10.0], ["5V_MAIN", 1, 822.834646, 3366.141732, 866.141732, 3366.141732, 10.0], ["5V_MAIN", 1, 866.141732, 3366.141732, 901.574803, 3409.448819, 10.0], ["GND", 1, 728.3, 3472.4, 787.362205, 3511.771654, 11.811024], ["GND", 1, 787.362205, 3511.771654, 870.03937, 3515.708661, 11.811024], ["GND", 1, 1043.3, 3690.8, 1000.0, 3647.480315, 11.811024], ["GND", 1, 1122.0, 3714.6, 1142.07874, 3714.598425, 11.811024], ["GND", 1, 1161.4, 3667.3, 1141.732283, 3702.716535, 11.811024], ["GND", 1, 1141.732283, 3702.716535, 1129.92126, 3702.716535, 11.811024], ["GND", 1, 1240.2, 3714.6, 1230.161417, 3697.212598, 11.811024], ["GND", 1, 1259.8, 3590.6, 1310.984252, 3590.590551, 11.811024], ["GND", 1, 1325.9825, 3812.595, 1325.984252, 3847.082677, 11.811024], ["GND", 1, 1555.1, 3287.4, 1500.0, 3236.220472, 11.811024], ["GND", 1, 1500.0, 3236.220472, 1507.874016, 3208.661417, 11.811024], ["GND", 1, 1507.874016, 3208.661417, 1519.685039, 3200.787402, 11.811024], ["GND", 1, 1519.685039, 3200.787402, 1574.80315, 3204.724409, 11.811024], ["GND", 1, 1635.8, 3297.2, 1659.409449, 3297.204724, 11.811024], ["GND", 1, 3832.1, 3675.2, 3860.681102, 3675.200787, 11.811024], ["GND", 1, 3956.7, 3767.7, 3909.448819, 3811.023622, 11.811024], ["GND", 1, 4094.5, 1870.1, 4103.051181, 1888.440945, 11.811024], ["GND", 1, 4133.9, 1803.1, 4173.267717, 1787.362205, 11.811024], ["GND", 1, 4370.1, 2744.1, 4400.098425, 2744.098425, 11.811024], ["GND", 1, 4381.9, 2561.0, 4362.007874, 2537.295276, 11.811024], ["GND", 1, 4448.8, 1803.1, 4409.448819, 1787.362205, 11.811024], ["GND", 1, 4675.3, 1870.1, 4704.866142, 1870.098425, 11.811024], ["GND", 1, 4692.9, 2165.4, 4767.716535, 2157.519685, 11.811024], ["5V_MAIN", 1, 1635.8, 3316.9, 1620.03937, 3316.889764, 15.748031]];
const report={deletedDVDT:[],moved:[],vias:[],tracks:[],errors:[],rebuilds:[]};
if(toDelete.length&&!await eda.pcb_PrimitiveLine.delete(toDelete))report.errors.push('old dVdt delete failed');
else report.deletedDVDT=toDelete;
for(const c of all){if(!c.__delta)continue;
 const nx=c.getState_X()+c.__delta[0], ny=c.getState_Y()+c.__delta[1];
 if(!await eda.pcb_PrimitiveComponent.modify(c.getState_PrimitiveId(),{x:nx,y:ny}))report.errors.push('move failed '+c.getState_Designator());
 else report.moved.push(c.getState_Designator());}
for(const [net,x,y] of vias){
 try{const v=await eda.pcb_PrimitiveVia.create(net,x,y,.305/.0254,.61/.0254);
  if(v)report.vias.push(v.getState_PrimitiveId()); else report.errors.push('via null '+net+' '+x+','+y);}
 catch(e){report.errors.push('via '+net+' '+x+','+y+': '+e.message);}}
for(const [net,layer,x1,y1,x2,y2,w] of tracks){
 try{const p=await eda.pcb_PrimitiveLine.create(net,layer,x1,y1,x2,y2,w);
  if(p)report.tracks.push(p.getState_PrimitiveId()); else report.errors.push('line null '+net+' '+x1+','+y1);}
 catch(e){report.errors.push('line '+net+' '+x1+','+y1+': '+e.message);}}
for(const p of await eda.pcb_PrimitivePour.getAll())report.rebuilds.push(!!await p.rebuildCopperRegion());
const drc=await eda.pcb_Drc.check(true,false,true);
return {report,drcSummary:drc.map(c=>({name:c.name,count:c.list.reduce((n,g)=>n+g.list.length,0)}))};

// Physical coordinates in the untouched artwork's 2150 × 1110 space.
export const geometry = {width:2150,height:1110,display:{x:313,y:110,width:585,height:355}};
const round=(id,label,x,y,size=90)=>({id,label,x:x-size/2,y:y-size/2,width:size,height:size,kind:'button'});
export const controls=[
 ...Array.from({length:16},(_,i)=>round(`step-${i+1}`,`Step ${i+1}`,115.2+128*i,946.2)),
 ...['shift','track','pattern','swing','perform'].map((id,i)=>round(id,id.toUpperCase(),115.2+128*i,640.2)),
 ...['trigger','source','filter','fx','mod','setting'].map((id,i)=>round(id,id==='source'?'SYNTH':id.toUpperCase(),1395.2+128*i,640.2)),
 round('yes','Y',883.2,621.2),round('no','N',1139.2,621.2),
 round('up','Up',1011.2,621.2),
 ...['left','down','right'].map((id,i)=>round(id,id.toUpperCase(),883.2+128*i,749.2)),
 ...['record','play','stop'].map((id,i)=>({id,label:id.toUpperCase(),kind:'button',x:974,y:170+95*i,width:96,height:47,rect:true})),
 ...'abcdefgh'.split('').map((id,i)=>({...round(`encoder-${id}`,`Encoder ${id.toUpperCase()}`,1315+230*(i%4),i<4?155:385,112),kind:'encoder'})),
 {...round('encoder-level','LEVEL / DATA',146,388,112),kind:'encoder'},
 {...round('master','MASTER (analog potentiometer)',146,155,112),kind:'analog'}
];
export const leds=[
 ...Array.from({length:16},(_,i)=>({id:`led-step-${i+1}`,x:115+128*i,y:866})),
 ...Array.from({length:5},(_,i)=>({id:`led-page-${i+1}`,x:1395+128*i,y:560})),
 {id:'led-record',x:1022,y:131},
 ...Array.from({length:4},(_,i)=>({id:`led-bank-${i+1}`,x:1982+35*i,y:560}))
];

export const pageLed = page => ({trigger:'led-page-1',source:'led-page-2',picker:'led-page-2',presets:'led-page-2',filter:'led-page-3',resonator:'led-page-3',amp:'led-page-3',fx:'led-page-4',delay:'led-page-4',reverb:'led-page-4',lfo1:'led-page-5',lfo2:'led-page-5',mixer1:'led-page-5',mixer2:'led-page-5',master:'led-page-5',compressor:'led-page-5'})[page];

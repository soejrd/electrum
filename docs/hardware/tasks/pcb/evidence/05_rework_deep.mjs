// Offline upstream KRT calculation with a larger documented search budget.
// Preserves pre-existing copper; the native PCB is not touched.
import {readFile,writeFile,mkdir,copyFile} from 'node:fs/promises';
import {spawn} from 'node:child_process';
import {fileURLToPath} from 'node:url';
const base=new URL('./05_rework_completion/native-auto-full/remaining/',import.meta.url);
const inv=JSON.parse(await readFile(new URL('main/ordinary-02/krt-remaining-invocation.json',base),'utf8'));
const input=JSON.parse(await readFile(new URL('./05_rework_completion_input.json',import.meta.url),'utf8'));
const dir=new URL('./05_rework_deep/',import.meta.url);await mkdir(dir,{recursive:true});
const path=n=>fileURLToPath(new URL(n,dir));
await copyFile(new URL('routing-board.kicad_pcb',base),path('input.kicad_pcb'));
await copyFile(new URL('routing-board.kicad_pro',base),path('input.kicad_pro'));
await copyFile(new URL('routing-board.kicad_pro',base),path('output.kicad_pro'));
const nets=[...new Set([...input.board.copper.editable.tracks.map(t=>t.net),...input.board.copper.editable.vias.map(v=>v.net)])].sort();
const selectors={schemaVersion:1,netSelection:nets,ripSelection:[],ripAuthorization:[],diffPairs:[],selectorTokens:nets.map((n,i)=>['__COPILOT_ROUTER_EXACT_NAME_V1_0_'+i+'__',n]),netSentinel:'__COPILOT_ROUTER_EXACT_NET_SCOPE_V1__',ripSentinel:'__COPILOT_ROUTER_EXACT_RIP_SCOPE_V1__'};
await writeFile(path('selectors.json'),JSON.stringify(selectors,null,2));
const fab=(await readFile(new URL('05-main-02-fab.txt',base),'utf8')).replace('hole_to_hole = 0.17','hole_to_hole = 0.3').replace('pad_hole_to_hole = 0.17','pad_hole_to_hole = 0.3');await writeFile(path('fab.txt'),fab);
const args=[...inv.toolArgs];args[0]=path('input.kicad_pcb');args[1]=path('output.kicad_pcb');
const set=(k,v)=>{const i=args.indexOf(k);if(i<0)throw Error('Missing verified option '+k);args[i+1]=String(v);};
set('--max-iterations',2000000);set('--hole-to-hole-clearance',.3);set('--fab-overrides',path('fab.txt'));set('--json-out',path('summary.json'));
args.push('--track-width','0.254','--max-probe-iterations','50000');
await writeFile(path('args.json'),JSON.stringify(args,null,2));
const call=[...inv.args];call[call.length-1]=path('args.json');
const env={...process.env,...inv.environment,KICAD_RIP_PREEXISTING:'0',KICAD_DYNAMIC_ITERATIONS:'0',KICAD_DYNAMIC_ITERATIONS_CLAMP:'2000000',COPILOT_ROUTER_EXACT_SELECTORS_FILE:path('selectors.json')};
await writeFile(path('invocation.json'),JSON.stringify({executable:inv.executable,args:call,toolArgs:args,cwd:inv.cwd,environment:{...inv.environment,KICAD_RIP_PREEXISTING:"0",KICAD_DYNAMIC_ITERATIONS_CLAMP:"2000000",COPILOT_ROUTER_EXACT_SELECTORS_FILE:path("selectors.json")}},null,2));
const child=spawn(inv.executable,call,{cwd:inv.cwd,env,windowsHide:true,stdio:['ignore','pipe','pipe']});
let stdout='',stderr='';child.stdout.on('data',d=>{stdout+=d;});child.stderr.on('data',d=>{stderr+=d;});
const logTimer=setInterval(async()=>{await writeFile(path('stdout.log'),stdout);await writeFile(path('stderr.log'),stderr);},2000);
try{const code=await new Promise((resolve,reject)=>{child.on('error',reject);child.on('close',resolve);});console.log(JSON.stringify({code,tail:stdout.slice(-2500),stderr:stderr.slice(-1500)}));}
finally{clearInterval(logTimer);await writeFile(path('stdout.log'),stdout);await writeFile(path('stderr.log'),stderr);}

// Offline KRT calculation. No connection to the editor; application is separate.
import {run,createKrtBackend} from 'file:///C:/Users/Sjoerd/AppData/Roaming/npm/node_modules/easyeda-copilot-mcp/node_modules/eda-copilot-router/package-dist/index.js';
import {readFile,writeFile,mkdir} from 'node:fs/promises';
import {fileURLToPath} from 'node:url';
const input=JSON.parse(await readFile('C:/Users/Sjoerd/AppData/Local/Temp/easyeda-copilot-mcp/copilot-router/pcb-dsl-9faa424f/copilot-router-input.json','utf8'));
const dir=fileURLToPath(new URL('./05_rework_krt_U3_fine_vias/',import.meta.url));await mkdir(dir,{recursive:true});
const backend=createKrtBackend({artifactsDirectory:dir,keepArtifacts:true});
input.dsl=await readFile(new URL('./05_rework_U3_fine_vias.js',import.meta.url),'utf8');
const started=new Date().toISOString();
const result=await run({board:input.board,dsl:input.dsl,backend});
await writeFile(new URL('./05_rework_krt_U3_fine_vias_result.json',import.meta.url),JSON.stringify({started,finished:new Date().toISOString(),...result},null,2));
console.log(JSON.stringify({status:result.status,metrics:result.metrics,copper:{tracks:result.copper?.tracks?.length,vias:result.copper?.vias?.length},diagnostics:result.diagnostics}));


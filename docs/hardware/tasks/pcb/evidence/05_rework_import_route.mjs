import {importKiCadRoutingBoard} from 'file:///C:/Users/Sjoerd/AppData/Roaming/npm/node_modules/easyeda-copilot-mcp/node_modules/eda-copilot-router/package-dist/index.js';
import {readFile,writeFile} from 'node:fs/promises';
import {fileURLToPath} from 'node:url';
const r=await importKiCadRoutingBoard(fileURLToPath(new URL('./05_rework_exit_deep/output.kicad_pcb',import.meta.url)),{existingCopper:'editable'});
const log=await readFile(new URL('./05_rework_exit_deep/stdout.log',import.meta.url),'utf8');const gates=[...log.matchAll(/JSON_IMPROVEMENT_GATE: (\{[^\r\n]+\})/g)].map(x=>JSON.parse(x[1]));
const out={copper:r.board?.copper,improvement:gates.at(-1),diagnostic_count:r.diagnostics.length};
await writeFile(new URL('./05_rework_route_candidate.json',import.meta.url),JSON.stringify(out,null,2));
console.log(JSON.stringify({improvement:out.improvement,copper:Object.fromEntries(Object.entries(out.copper??{}).map(([k,v])=>[k,{tracks:v.tracks.length,vias:v.vias.length}]))}));

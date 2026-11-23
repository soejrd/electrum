import {importKiCadRoutingBoard} from 'file:///C:/Users/Sjoerd/AppData/Roaming/npm/node_modules/easyeda-copilot-mcp/node_modules/eda-copilot-router/package-dist/index.js';
import {writeFile} from 'node:fs/promises';
import {fileURLToPath} from 'node:url';
const f=fileURLToPath(new URL('./05_rework_krt_U3_fanout/native-auto-full/remaining/01-fanout-01-U3.kicad_pcb',import.meta.url));
const r=await importKiCadRoutingBoard(f,{existingCopper:'editable'});
await writeFile(new URL('./05_rework_underpad_candidate.json',import.meta.url),JSON.stringify({copper:r.board?.copper,diagnostics:r.diagnostics},null,2));
console.log(JSON.stringify({diagnostics:r.diagnostics,copper:Object.fromEntries(Object.entries(r.board?.copper??{}).map(([k,v])=>[k,{tracks:v.tracks.length,vias:v.vias.length}]))}));

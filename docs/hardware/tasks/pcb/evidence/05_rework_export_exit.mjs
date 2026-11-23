// Refresh only editable copper in the offline KRT board. No EasyEDA connection.
import {importKiCadRoutingBoard,applyKiCadRoutingResult} from 'file:///C:/Users/Sjoerd/AppData/Roaming/npm/node_modules/easyeda-copilot-mcp/node_modules/eda-copilot-router/package-dist/index.js';
import {readFile,mkdir,copyFile,writeFile} from 'node:fs/promises';
import {fileURLToPath} from 'node:url';
const original=new URL('./05_rework_completion/native-auto-full/remaining/routing-board.kicad_pcb',import.meta.url);
const ctx=await importKiCadRoutingBoard(fileURLToPath(original),{existingCopper:'editable'});
if(!ctx.context||!ctx.board||ctx.board.copper.fixed.tracks.length!==1145)throw Error('Fixed copper import mismatch');
const c=JSON.parse(await readFile(new URL('./05_rework_exit_copper.json',import.meta.url),'utf8'));
const dir=new URL('./05_rework_exit_deep/',import.meta.url);await mkdir(dir,{recursive:true});
const result={status:'partial',operation:'route',rules:ctx.board.rules,copper:c,diagnostics:[],requiresNativeVerification:true};
const applied=await applyKiCadRoutingResult(ctx.context,result,fileURLToPath(new URL('input.kicad_pcb',dir)));
if(!applied.outputPath)throw Error(JSON.stringify(applied));
const check=await importKiCadRoutingBoard(applied.outputPath,{existingCopper:'editable'});
if(check.board.copper.fixed.tracks.length!==1145||check.board.copper.editable.tracks.length!==c.tracks.length)throw Error('Copper refresh failed readback');
await copyFile(new URL('input.kicad_pro',dir),new URL('output.kicad_pro',dir));
await writeFile(new URL('export_check.json',dir),JSON.stringify({fixedTracks:check.board.copper.fixed.tracks.length,editableTracks:check.board.copper.editable.tracks.length,editableVias:check.board.copper.editable.vias.length},null,2));
console.log(JSON.stringify({fixedTracks:check.board.copper.fixed.tracks.length,editableTracks:check.board.copper.editable.tracks.length,editableVias:check.board.copper.editable.vias.length}));

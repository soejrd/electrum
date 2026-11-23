import {connect} from 'file:///C:/Users/Sjoerd/AppData/Roaming/npm/node_modules/easyeda-copilot-mcp/dist/lib/node/index.mjs';
import {readFile,writeFile} from 'node:fs/promises';
const prefix=process.argv[2]; if(!prefix||!/^[a-zA-Z0-9_]+$/.test(prefix))throw Error('Evidence prefix required');
const session=await connect({instanceId:'2711314c-9504-47e7-86f2-af7922c2f919',documentUuid:'4f1e3261a2e5879a'});
try{
 const code=await readFile(new URL('./05_3_resume_capture.js',import.meta.url),'utf8');
 const r=await session.eval(code);
 const out={checkpoint:session.lastCheckpoint,...r};
 await writeFile(new URL('./'+prefix+'_snapshot.json',import.meta.url),JSON.stringify(out,null,2));
 await writeFile(new URL('./'+prefix+'_source.txt',import.meta.url),r.source);
 console.log(JSON.stringify({checkpoint:session.lastCheckpoint,tracks:r.tracks.length,vias:r.vias.length,drc:r.drc.map(c=>({name:c.name,count:c.list.reduce((n,g)=>n+g.list.length,0)}))}));
}finally{await session.close();}

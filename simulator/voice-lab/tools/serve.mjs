// Zero-dependency dev server for the voice lab: `npm run dev` -> http://localhost:5174/simulator/voice-lab/
// Serves the repository root (the page reads firmware/machines.json), local only, no caching.
import {createServer} from 'node:http';
import {readFile, stat} from 'node:fs/promises';
import {join, extname, normalize} from 'node:path';
import {fileURLToPath} from 'node:url';

const root = fileURLToPath(new URL('../../..', import.meta.url));
const port = +(process.env.PORT || 5174);
const types = {'.html': 'text/html', '.js': 'text/javascript', '.mjs': 'text/javascript', '.css': 'text/css', '.json': 'application/json', '.wasm': 'application/wasm'};

createServer(async (req, res) => {
  const path = normalize(decodeURIComponent(new URL(req.url, 'http://x').pathname)).replace(/^(\.\.[/\\])+/, '');
  let file = join(root, path);
  try {
    if ((await stat(file)).isDirectory()) file = join(file, 'index.html');
    const body = await readFile(file);
    res.writeHead(200, {'content-type': types[extname(file)] || 'application/octet-stream', 'cache-control': 'no-store'});
    res.end(body);
  } catch { res.writeHead(404, {'content-type': 'text/plain'}); res.end('not found: ' + path); }
}).listen(port, '127.0.0.1', () => console.log(`Voice lab: http://localhost:${port}/simulator/voice-lab/`));

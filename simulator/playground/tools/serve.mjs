// Zero-dependency dev server for the OLED playground: `npm run dev` -> http://localhost:5173
// Serves this folder with no caching, so a browser reload always picks up the latest edits.
import {createServer} from 'node:http';
import {readFile, stat} from 'node:fs/promises';
import {join, extname, normalize} from 'node:path';
import {fileURLToPath} from 'node:url';

const root = fileURLToPath(new URL('..', import.meta.url));
const port = +(process.env.PORT || 5173);
const types = {'.html': 'text/html', '.js': 'text/javascript', '.mjs': 'text/javascript', '.css': 'text/css', '.json': 'application/json', '.png': 'image/png', '.svg': 'image/svg+xml', '.wasm': 'application/wasm'};

createServer(async (req, res) => {
  let path = normalize(decodeURIComponent(new URL(req.url, 'http://x').pathname)).replace(/^(\.\.[/\\])+/, '');
  let file = join(root, path);
  try { if ((await stat(file)).isDirectory()) file = join(file, 'index.html');
    const body = await readFile(file);
    res.writeHead(200, {'content-type': types[extname(file)] || 'application/octet-stream', 'cache-control': 'no-store'}); res.end(body);
  } catch { res.writeHead(404, {'content-type': 'text/plain'}); res.end('not found: ' + path); }
}).listen(port, '127.0.0.1', () => console.log(`OLED playground: http://localhost:${port}/   (LFO dials: http://localhost:${port}/#lfo)`));

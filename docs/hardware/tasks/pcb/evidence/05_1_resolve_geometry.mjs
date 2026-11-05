// Resolve the same public footprint data used by the placement backend.
// U5 comes from the already checked native export. No editor actions.
import { readFile, writeFile } from 'node:fs/promises';
import { fileURLToPath } from 'node:url';
import { dirname, join } from 'node:path';
import { requireResolvedComponentFootprint } from 'file:///C:/Users/Sjoerd/AppData/Roaming/npm/node_modules/easyeda-copilot-mcp/node_modules/eda-copilot-backend/dist/chunk-MBUIJYRR.js';
const root = dirname(fileURLToPath(import.meta.url));
const circuit = JSON.parse(await readFile(join(root, '05_1_after_owner_ground_schematic.json'), 'utf8'));
const local = JSON.parse(await readFile(join(root, '05_1_refined_floorplan.js.footprints.json'), 'utf8'));
const cache = new Map();
const result = {};
// Shared promise cache prevents repeated device/footprint requests.
await Promise.all(circuit.components.map(async component => {
  result[component.designator] = component.designator === 'U5' ? local.U5
    : await requireResolvedComponentFootprint(component, cache, undefined, 'easyeda');
}));
await writeFile(join(root, '05_1_resolved_geometry.json'), JSON.stringify(result, null, 2) + '\n');
console.log(JSON.stringify({ resolved: Object.keys(result).length, uniqueLookups: cache.size }));

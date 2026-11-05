"""Reserve main routing corridors geometrically; never generates CAD copper.

Endpoint escape zones and all real electrical/return-path checks belong to 5.2.
"""
import contextlib
import heapq
import io
import json
import math
import runpy
from pathlib import Path
from PIL import Image, ImageDraw

root = Path(__file__).parent
with contextlib.redirect_stdout(io.StringIO()):
    m = runpy.run_path(str(root / '05_1_place_local.py'))
poses, local = m['poses'], m['local']
point = lambda n, p: m['pad_point'](n, str(p), poses[n])
middle = lambda *points: tuple(sum(p[i] for p in points) / len(points) for i in (0, 1))
jobs = [
    ('USB pair', 'USB', 3.0, middle(point('D49', 1), point('D49', 3)), middle(point('J2', 2), point('J2', 3)), ['USB_DP', 'USB_DN']),
    ('VBUS to switch', 'VBUS_PORT', 2.5, point('J1', 'A4B9'), point('SW29', 3), ['VBUS_PORT']),
    ('Switched return', 'PWR_IN', 2.5, point('SW29', 2), point('U2', 5), ['PWR_IN']),
    ('LED supply branch', '5V_MAIN', 2.0, point('U2', 6), point('C73', 1), ['5V_MAIN']),
    ('Seed supply branch', '5V_MAIN', 1.5, point('U2', 6), point('J2', 1), ['5V_MAIN']),
    ('Headphone supply', '5V_MAIN', 1.2, point('U2', 6), point('U7', 14), ['5V_MAIN']),
    ('Panel supply', '3V3_PANEL', 1.2, point('U4', 3), point('U3', 8), ['3V3_PANEL']),
    ('Audio input', 'AUDIO_IN', 1.5, point('D51', 1), point('R43', 1), ['AUDIO_IN_TIP']),
    # Stop the paired main corridor before the two protection parts diverge around CN2.
    # The two final connector escapes are separate phase-5.2 route jobs.
    ('Stereo line output', 'AUDIO_OUT', 1.4, middle(point('U5', 18), point('U5', 19)), (55, 87), ['AUDIO_OUT_L', 'AUDIO_OUT_R']),
    ('Stereo amp feed', 'AUDIO_OUT', 1.4, middle(point('U5', 18), point('U5', 19)), middle(point('C64', 1), point('C65', 1)), ['AUDIO_OUT_L', 'AUDIO_OUT_R']),
]
width, height, step = 417, 207, .5
reserved = []

def plan(layer, group, corridor_width, start, end, nets):
    mask = Image.new('1', (width, height), 0)
    draw = ImageDraw.Draw(mask)
    inflation = corridor_width / 2 + .152
    for n in poses:
        pads = [b for b in m['boxes'](n, poses[n], via=False) if b[4] == 'pad']
        assert len(pads) == len(local[n])
        for p, b in zip(local[n], pads):
            if p.get('net') in nets:
                continue
            if layer == 'BOTTOM' and p['layer'] == 1:
                continue
            draw.rectangle((math.floor((b[0] - inflation) / step), math.floor((b[1] - inflation) / step), math.ceil((b[2] + inflation) / step), math.ceil((b[3] + inflation) / step)), fill=1)
    for previous in reserved:
        if previous['layer'] != layer or previous['group'] == group:
            continue
        # Envelopes already contain conductor-to-conductor clearance and margin.
        radius = (corridor_width + previous['width_mm']) / 2
        points = [(x / step, y / step) for x, y in previous['path_native_mm']]
        draw.line(points, fill=1, width=math.ceil(radius * 2 / step), joint='curve')
    # These are explicitly UNPROVEN local pad escape regions, not routed connections.
    for x, y in (start, end):
        draw.ellipse(((x - 4) / step, (y - 4) / step, (x + 4) / step, (y + 4) / step), fill=0)
    start_grid = tuple(round(v / step) for v in start)
    end_grid = tuple(round(v / step) for v in end)
    pixels = mask.load()
    margin = corridor_width / 2 + .3
    def valid(x, y):
        return 0 <= x < width and 0 <= y < height and margin <= x * step <= 208 - margin and margin <= y * step <= 103 - margin and not pixels[x, y]
    # Terminal escape regions can reach edge-mounted pads inside the board.
    def endpoint_zone(x, y):
        return min(math.hypot(x - start_grid[0], y - start_grid[1]), math.hypot(x - end_grid[0], y - end_grid[1])) <= 8
    def allowed(x, y):
        return valid(x, y) or (0 <= x < width and 0 <= y < height and endpoint_zone(x, y) and not pixels[x, y])
    queue = [(0, 0, start_grid)]
    costs = {start_grid: 0}
    parents = {}
    while queue:
        _, cost, current = heapq.heappop(queue)
        if cost != costs[current]:
            continue
        if current == end_grid:
            path = [current]
            while path[-1] != start_grid:
                path.append(parents[path[-1]])
            return [(x * step, y * step) for x, y in reversed(path)]
        for dx, dy in ((1, 0), (-1, 0), (0, 1), (0, -1), (1, 1), (1, -1), (-1, 1), (-1, -1)):
            x, y = current[0] + dx, current[1] + dy
            if not allowed(x, y) or (dx and dy and (not allowed(current[0] + dx, current[1]) or not allowed(current[0], current[1] + dy))):
                continue
            new = cost + math.hypot(dx, dy)
            if new < costs.get((x, y), math.inf):
                costs[(x, y)] = new
                parents[(x, y)] = current
                estimate = math.hypot(x - end_grid[0], y - end_grid[1])
                heapq.heappush(queue, (new + estimate, new, (x, y)))
    return None

for name, group, corridor_width, start, end, nets in jobs:
    path, layer = None, None
    for trial in ('TOP', 'BOTTOM'):
        path = plan(trial, group, corridor_width, start, end, nets)
        if path:
            layer = trial
            break
    entry = {'name': name, 'group': group, 'width_mm': corridor_width, 'layer': layer,
             'status': 'MAIN_CORRIDOR_FOUND' if path else 'BLOCKED', 'start_native_mm': start, 'end_native_mm': end,
             'path_native_mm': path or [], 'terminal_escape_radius_mm': 4, 'terminal_escapes_proven': False}
    if path:
        entry['length_mm'] = sum(math.dist(a, b) for a, b in zip(path, path[1:]))
        if layer == 'BOTTOM':
            entry['transition_note'] = 'Via-array landing and return-plane effect still require phase-5.2 routing proof.'
    reserved.append(entry)
result = {'pcb_uuid': '4f1e3261a2e5879a', 'grid_mm': step, 'routing_applied': False,
          'main_corridors': reserved,
          'notes': ['Widths are reserved envelopes, not trace widths.', 'Existing copper is absent; no DRC-compliant route is claimed.',
                    'Pad escape zones are excluded from the main-corridor screen and require real routing proof.',
                    'Body overhangs do not block copper; actual pads/holes do. Through-hole obstacles apply on both layers.',
                    'Power envelopes: 2 mm conductor + 2 x 0.152 mm clearance + 0.196 mm margin; via arrays need separate 3.2 mm landings.',
                    'Stereo envelopes: two 0.254 mm traces + 0.152 mm separation + 2 x 0.152 mm clearance + 0.436 mm margin.',
                    'The stereo main corridor ends at native (55,87), before fan-out to D54/D55; both final escapes remain unproven.',
                    'USB width/gap/impedance and bottom return continuity are not established by this plan.']}
(root / '05_1_corridor_reservations.json').write_text(json.dumps(result, indent=2) + '\n')
image = Image.open(root / '05_1_local_candidate.png').convert('RGBA')
overlay = Image.new('RGBA', image.size)
draw = ImageDraw.Draw(overlay)
colors = ['#57c7ff', '#ff6873', '#ffc36b', '#79d38b', '#79d38b', '#79d38b', '#b6a1ff', '#f5a7db', '#e1cf87', '#e1cf87']
xy = lambda p: (20 + p[0] * 10, 1050 - p[1] * 10)
for i, job in enumerate(reserved):
    if not job['path_native_mm']:
        continue
    color = colors[i]
    rgba = tuple(int(color[k:k + 2], 16) for k in (1, 3, 5)) + (90,)
    draw.line([xy(p) for p in job['path_native_mm']], fill=rgba, width=round(job['width_mm'] * 10), joint='curve')
    draw.text(xy(job['path_native_mm'][len(job['path_native_mm']) // 2]), str(i + 1), fill='white')
groups = {
    'G0 support': ['U3'] + [f'C{i}' for i in range(27, 33)] + ['C50', 'C60', 'C61', 'R19', 'R21', 'R24', 'R33', 'R38', 'R39', 'R40', 'R41'] + [f'R{i}' for i in range(3, 19)] + ['R22', 'R23'] + [f'R{i}' for i in range(53, 62)],
    'USB entry': ['U6', 'C59', 'D46', 'D47', 'D48', 'D49', 'R34', 'R35', 'R36', 'R37', 'C53', 'R26', 'R27'],
    'eFuse': ['U2', 'C54', 'C55', 'C56', 'R28', 'R29', 'R30', 'R31', 'R32'],
    'LDO': ['U4', 'C57', 'C58'],
    'LED head': ['U1', 'C33', 'R1', 'R2'],
    'Seed/local': ['U5', 'R20', 'R43', 'R44', 'C62'],
    'Headphones': ['U7'] + [f'C{i}' for i in range(63, 72)] + ['R45', 'R46'],
    'MIDI in': ['U8', 'C72', 'D52', 'R47', 'R48'],
    'MIDI out': ['Q1', 'R49', 'R50', 'R51', 'R52'],
    'Status': ['D50', 'R42'],
    'Pigtail pins': ['J2'],
    'LED bulk': ['C73'],
}
envelopes = []
for name, members in groups.items():
    bounds = [b for n in members for b in m['boxes'](n, poses[n], via=False)]
    left, low = min(b[0] for b in bounds), min(b[1] for b in bounds)
    right, high = max(b[2] for b in bounds), max(b[3] for b in bounds)
    envelopes.append({'name': name, 'components': members, 'native_bbox_mm': {'left': left, 'bottom': low, 'right': right, 'top': high}, 'width_mm': right - left, 'height_mm': high - low})
    draw.rectangle([xy((left, high)), xy((right, low))], outline=(115, 172, 205, 170), width=1)
    draw.text(xy((left, high + .5)), f'{name} {right-left:.1f}x{high-low:.1f}', fill=(165, 205, 230, 230))
(root / '05_1_cluster_envelopes.json').write_text(json.dumps({'clusters': envelopes, 'note': 'Outer body/pad bounds, not solid occupancy or copper keepouts. Distributed LED capacitors and matrix diodes remain at their individual owners.'}, indent=2) + '\n')
image = Image.alpha_composite(image, overlay).convert('RGB')
canvas = Image.new('RGB', (image.width, image.height + 300), '#101720')
canvas.paste(image, (0, 0))
draw = ImageDraw.Draw(canvas)
for i, job in enumerate(reserved):
    draw.text((20 + (i // 5) * 1030, 1120 + (i % 5) * 26), f"{i + 1}. {job['name']}: {job['width_mm']} mm envelope, {job['layer'] or 'BLOCKED'}", fill=colors[i])
draw.text((20, 1270), 'PROVISIONAL: 4 mm terminal escape zones unproven. Native DRC currently has no clearance errors; 738 unrouted connections remain.', fill='white')
draw.text((20, 1290), 'Service: remove OLED to reach covered circuitry; unplug pigtail, then lift Seed for underside/header work. 30 mm height assumption; fasteners/cable fit require confirmation.', fill='white')
draw.text((20, 1310), 'G0 SWDIO / SWCLK / NRST / 3V3_P / GND probes are top-side near U3. Rail-reference pads are measurement references, not power inputs.', fill='white')
canvas.save(root / '05_1_annotated_floorplan.png')
print(json.dumps([{k: j.get(k) for k in ('name', 'status', 'layer', 'width_mm', 'length_mm')} for j in reserved]))

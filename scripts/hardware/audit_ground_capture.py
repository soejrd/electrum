"""Offline geometry screening, no CAD access. Requires Shapely 2.x.

Usage: python scripts/hardware/audit_ground_capture.py CAPTURE OUTPUT_PREFIX [PAD_CAPTURE]
Install: python -m pip install --target .tmp-ground-audit shapely Pillow
Requires Pillow for PNG output. No editor/MCP access; writes only local output artifacts.
The historical capture omits pad geometry and fill flags. Width-zero records
are treated as filled, positive-width records as stroked. Results are candidates,
not proof of isolation or electrical/EMC suitability. Native XY, millimetres.
Specific to PCB1_2: clips to documented 208 x 103 mm rectangular board.
Fill scale 0.254 mm/unit is consistent with board extent and via alignment;
primitive scale 0.0254 mm/unit. Scale is not rechecked against live CAD here.
"""
import sys, json
from pathlib import Path
sys.path.insert(0, str(Path(__file__).resolve().parents[2] / '.tmp-ground-audit'))
from ground_audit_geometry import source_geometry, pad_geometry
from shapely import STRtree
from shapely.geometry import Point, LineString, box
from shapely.ops import unary_union
from shapely.affinity import rotate, translate

PAD_BRIDGES=[]

def pad_copper(p):
    if p['shape'][0]=='POLYGON':
        g=source_geometry(p['shape'][1],mm_per_unit=.0254,max_error_mm=.002)
        assert g.distance(Point(p['x']*.0254,p['y']*.0254))<.01, 'Custom pad is not in native absolute coordinates'
    else:g=pad_geometry(p['shape'],p['x'],p['y'],p['rot'],mm_per_unit=.0254,max_error_mm=.002)
    if p['hole']:
        h=p['hole'];radius=h[1]*.0254/2
        if h[0]=='ROUND':hole=Point(0,0).buffer(radius)
        elif h[0]=='SLOT':
            delta=(h[2]-h[1])*.0254/2
            hole=rotate(LineString([(-delta,0),(delta,0)]).buffer(radius),p['hr'])
        else:raise ValueError('Unsupported hole')
        hole=translate(hole,p['x']*.0254+p['hx']*.254,p['y']*.0254+p['hy']*.254)
        g=g.difference(hole)
    return g

def parts(g):
    if g.is_empty: return []
    if g.geom_type == 'Polygon': return [g]
    return [p for c in g.geoms for p in parts(c)]

def graph(layers, vias, tolerance=0):
    nodes=[(l,p) for l,g in layers.items() for p in parts(g)]
    parent=list(range(len(nodes)))
    def root(i):
        while parent[i]!=i:
            parent[i]=parent[parent[i]];i=parent[i]
        return i
    def join(a,b): parent[root(a)]=root(b)
    tree=STRtree([p for l,p in nodes]); via_hits=[]
    for v in vias:
        disk=Point(v['x']*.0254,v['y']*.0254).buffer(v['diameter']*.0254/2+tolerance)
        hits=[int(i) for i in tree.query(disk,predicate='intersects')]
        for i in hits[1:]:join(hits[0],i)
        via_hits.append(hits)
    for copper in PAD_BRIDGES:
        hits=[int(i) for i in tree.query(copper,predicate='intersects')]
        for i in hits[1:]:join(hits[0],i)
    groups={}
    for i,n in enumerate(nodes):groups.setdefault(root(i),[]).append(i)
    return nodes,list(groups.values()),via_hits

def main(capture,prefix,pad_capture=None):
    saved=json.loads(Path(capture).read_text());d=saved['result']; diagnostics=[]
    pad_saved=json.loads(Path(pad_capture).read_text()) if pad_capture else None
    pads=pad_saved['result']['pads'] if pad_saved else []
    if pad_saved:assert pad_saved['result']['doc']['uuid']==d['doc']['uuid']
    pad_shapes=[(p,pad_copper(p)) for p in pads]
    PAD_BRIDGES[:]=[g for p,g in pad_shapes if p['layer']==12 and p['plated'] and p['hole']]
    layers={}; without_vias={}; thermal_geometry={}
    for p in d['pours']:
        geometry=[]
        for f in p['fills']:
            geometry.append(source_geometry(f['polys'],mm_per_unit=.254,
                filled=f['width']==0,line_width=f['width'],max_error_mm=.002,
                repair_invalid=True,diagnostics=diagnostics))
        thermal_geometry[p['layer']]=unary_union([g for f,g in zip(p['fills'],geometry) if f['width']>0])
        geometry += [LineString([(t['x1']*.0254,t['y1']*.0254),(t['x2']*.0254,t['y2']*.0254)]).buffer(t['width']*.0254/2)
                     for t in d['tracks'] if t['layer']==p['layer']]
        without_vias[p['layer']]=unary_union(geometry)
        geometry += [g for pad,g in pad_shapes if pad['layer'] in [p['layer'],12]]
        geometry += [Point(v['x']*.0254,v['y']*.0254).buffer(v['diameter']*.0254/2).difference(
                     Point(v['x']*.0254,v['y']*.0254).buffer(v['drill']*.0254/2)) for v in d['vias']]
        # Clip to independently documented rectangular 208 x 103 mm board.
        layers[p['layer']]=unary_union(geometry).intersection(box(0,0,208,103))
    nodes,groups,hits=graph(layers,d['vias'])
    biggest=max(groups,key=lambda g:sum(nodes[i][1].area for i in g))
    candidates=[]
    for group in groups:
        if group==biggest:continue
        g=unary_union([nodes[i][1] for i in group])
        candidates.append({'area_mm2':g.area,'bounds_mm':list(g.bounds),
            'captured_vias':sum(bool(set(group).intersection(h)) for h in hits),
            'layers':sorted(set(nodes[i][0] for i in group)),
            'distance_to_main_mm':min(nodes[i][1].distance(nodes[j][1]) for i in group for j in biggest if nodes[i][0]==nodes[j][0])})
    numerical_residuals=[c for c in candidates if c['area_mm2']<1e-10]
    candidates=[c for c in candidates if c['area_mm2']>=1e-10]
    candidates.sort(key=lambda c:-c['area_mm2'])
    # Morphological opening: identify sizeable lobes cut off by removing narrow
    # passages. Avoid calling all thin remnants necks. Layer-local screening only.
    necks=[]; cuts={}
    for width in [.3,.5,1.0]:
        opened={l:g.buffer(-width/2).buffer(width/2).intersection(g) for l,g in layers.items()}
        onodes,ogroups,_=graph(opened,d['vias'])
        omain=max(ogroups,key=lambda group:sum(onodes[i][1].area for i in group))
        robust=unary_union([onodes[i][1] for i in omain])
        thermal_opened={l:unary_union([g,thermal_geometry[l],*[gpad for pad,gpad in pad_shapes if pad['layer'] in [l,12]]]) for l,g in opened.items()}
        tnodes,tgroups,_=graph(thermal_opened,d['vias'])
        tmain=max(tgroups,key=lambda group:sum(tnodes[i][1].area for i in group))
        for l,g in layers.items():
            lobes=parts(g.buffer(-width/2))
            lobes=[p for p in lobes if p.area>=1.0]
            cuts[f'{l}:{width}']=len(lobes)
            for base in parts(g):
                if not any(nodes[i][0]==l and nodes[i][1].intersects(base) for i in biggest):continue
                children=[p for p in lobes if base.covers(p.representative_point())]
                if len(children)<2:continue
                children.sort(key=lambda p:-p.area)
                for child in children[1:]:
                    grown=child.buffer(width/2).intersection(base)
                    necks.append({'layer':l,'screen_width_mm':width,'lobe_area_mm2':grown.area,
                                  'bounds_mm':list(grown.bounds),
                                  'connected_with_thermal_and_pad_paths':any(tnodes[i][0]==l and tnodes[i][1].intersects(child) for i in tmain),
                                  'connected_to_main_after_screen':any(onodes[i][0]==l and onodes[i][1].intersects(child) for i in omain)})
    sensitivity={str(e):len(graph({l:g.buffer(e) for l,g in layers.items()},d['vias'])[1]) for e in [.002,.005]}
    report={'document':d['doc']['uuid'],'checkpoint':saved['checkpoint'],
        'physical_copper_groups':len(groups)-len(numerical_residuals),
        'numerical_residuals':numerical_residuals,
        'pad_checkpoint':pad_saved['checkpoint'] if pad_saved else None,
        'gnd_pads':len(pads),'plated_pad_bridges':len(PAD_BRIDGES),
        'cross_layer_groups_after_expansion_mm':sensitivity,
        'native_drc':d['drc'],'gnd_vias':len(d['vias']),
        'layer_area_mm2':{l:g.area for l,g in layers.items()},
        'cross_layer_groups':len(groups),'isolation_candidates':candidates,
        'via_disks_contact_captured_copper_both_layers':sum(all(
            Point(v['x']*.0254,v['y']*.0254).buffer(v['diameter']*.0254/2+.002).intersects(g)
            for g in without_vias.values()) for v in d['vias']),
        'bottleneck_lobes':necks,'eroded_lobes_over_1mm2':cuts,'geometry_repairs':diagnostics,
        'limitations':[('Pads captured separately from pours; no atomic revision comparison.' if pads else 'Pad geometry absent; disconnected groups may be joined by omitted pads.'),
        'Fill flags absent: width=0 interpreted as filled, width>0 as stroked.',
        'Arc approximation 0.002 mm; exact touching and sub-tolerance gaps are uncertain.',
        'Opening screen includes via/other-layer bypasses but also removes ordinary thermal spokes; findings are not defects.',
        'Three invalid contours were repaired offline; any discarded zero-area paths may affect exact touching connectivity.',
        'No impedance, return-current, current-capacity or EMC simulation.']}
    if pads:report['limitations'].append('Nonzero pad-hole offsets use observed 0.254 mm/unit convention (max offset 0.00127 mm), not independently checked. Slot orientation follows captured hole rotation; polygon pads use native absolute coordinates.')
    Path(prefix+'.json').write_text(json.dumps(report,indent=2))
    svg=['<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 440 250" width="1760" height="1000">',
         '<rect width="440" height="250" fill="white"/>']
    for l,g in layers.items():
        x=8 if l==1 else 224
        svg.append(f'<text x="{x}" y="12" font-size="5">{"TOP" if l==1 else "BOTTOM"} GND — native XY, mm</text>')
        svg.append(f'<g transform="translate({x},125) scale(1,-1)">')
        svg.append(g.svg(scale_factor=.12,fill_color='#cbd5e1').replace('opacity="0.6"','opacity="1"'))
        for v in d['vias']:
            svg.append(f'<circle cx="{v["x"]*.0254}" cy="{v["y"]*.0254}" r=".32" fill="#16803c"/>')
        for k,c in enumerate(candidates,1):
            if l not in c['layers'] or c['area_mm2']<.05:continue
            a,b,cx,dy=c['bounds_mm'];svg.append(f'<rect x="{a-.3}" y="{b-.3}" width="{cx-a+.6}" height="{dy-b+.6}" fill="none" stroke="#dc2626" stroke-width=".2"/>')
        for n in necks:
            if n['layer']!=l or n['screen_width_mm']!=.5 or n['connected_with_thermal_and_pad_paths'] or n['lobe_area_mm2']<5:continue
            a,b,cx,dy=n['bounds_mm'];svg.append(f'<rect x="{a}" y="{b}" width="{cx-a}" height="{dy-b}" fill="none" stroke="#d97706" stroke-width=".2"/>')
        svg.append('</g>')
    svg+=['<text x="8" y="140" font-size="4">Green: all captured GND vias. Red: disconnected-in-model regions ≥0.05 mm².</text>',
        '<text x="8" y="147" font-size="4">Orange: lobes ≥5 mm² losing main connection in 0.5 mm opening screen, including via bypasses.</text>',
        '<text x="8" y="154" font-size="4">Geometric screening only. See JSON for pad capture and model limitations.</text>','</svg>']
    Path(prefix+'.svg').write_text('\n'.join(svg),encoding='utf-8')
    from PIL import Image, ImageDraw, ImageFont
    im=Image.new('RGB',(1760,1120),'white');draw=ImageDraw.Draw(im)
    font=ImageFont.truetype('C:/Windows/Fonts/arial.ttf',18)
    small=ImageFont.truetype('C:/Windows/Fonts/arial.ttf',14)
    for l,g in layers.items():
        offset=25 if l==1 else 900;scale=3.9
        def xy(x,y):return (offset+x*scale,65+(103-y)*scale)
        draw.text((offset,20),'TOP GND' if l==1 else 'BOTTOM GND',font=font,fill='black')
        for poly in parts(g):
            draw.polygon([xy(x,y) for x,y in poly.exterior.coords],fill='#cbd5e1')
            for hole in poly.interiors:draw.polygon([xy(x,y) for x,y in hole.coords],fill='white')
        for v in d['vias']:
            x,y=xy(v['x']*.0254,v['y']*.0254);draw.ellipse((x-1,y-1,x+1,y+1),fill='#16803c')
        for k,c in enumerate(candidates,1):
            if l not in c['layers']:continue
            a,b,cx,dy=c['bounds_mm'];a,b=xy(a,b);cx,dy=xy(cx,dy)
            draw.rectangle((a,dy,cx,b),outline='#dc2626',width=2)
            draw.text((cx+3,dy),f'I{k}',fill='#dc2626',font=small)
        selected=sorted([n for n in necks if n['layer']==l and n['screen_width_mm']==.5 and not n['connected_with_thermal_and_pad_paths'] and n['lobe_area_mm2']>=5],key=lambda n:-n['lobe_area_mm2'])[:5]
        for k,n in enumerate(selected,1):
            a,b,cx,dy=n['bounds_mm'];a,b=xy(a,b);cx,dy=xy(cx,dy)
            draw.rectangle((a,dy,cx,b),outline='#d97706',width=2)
            draw.text((a,dy-16),f'B{k}',fill='#a55b00',font=small)
        for k,n in enumerate(selected,1):
            a,b,cx,dy=n['bounds_mm']
            draw.text((offset,590+k*28),f'B{k}: x={a:.1f}–{cx:.1f}, y={b:.1f}–{dy:.1f} mm; lobe {n["lobe_area_mm2"]:.1f} mm²',font=small,fill='#a55b00')
    for k,c in enumerate(candidates,1):
        a,b,cx,dy=c['bounds_mm']
        draw.text((25,810+k*28),f'I{k}: {"TOP" if c["layers"]==[1] else "BOTTOM"}; x={a:.1f}–{cx:.1f}, y={b:.1f}–{dy:.1f} mm; {c["area_mm2"]:.2f} mm²',font=small,fill='#dc2626')
    draw.text((25,500),f'Green: {len(d["vias"])} GND vias. Model includes {len(pads)} GND pads, {len(PAD_BRIDGES)} plated-pad bridges. Physical island candidates: {len(candidates)}.',font=font,fill='black')
    draw.text((25,530),'Orange B: five largest lobes per layer losing main connection in 0.5 mm screen, with thermal/pad paths restored.',font=font,fill='black')
    draw.text((25,560),'Native XY, mm. Geometric restrictions, not proof of electrical failure. Pads/pours are separate captures. No CAD edits.',font=font,fill='black')
    im.save(prefix+'.png')
    print(json.dumps({k:v for k,v in report.items() if k not in ['bottleneck_lobes','isolation_candidates','geometry_repairs']}))
    print('largest isolation candidates',candidates[:8]);print('neck count',len(necks),'repairs',len(diagnostics))

if __name__=='__main__':main(*sys.argv[1:])

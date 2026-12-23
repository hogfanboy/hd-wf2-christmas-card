#!/usr/bin/env python3
"""Makes the radar map's data (docs/map/*.json) from Natural Earth 1:10m (public domain, naturalearthdata.com).

  python3 tools/make-mapdata.py <folder with the ne_10m_*.geojson files>     (needs: pip install shapely)

Files (github.com/nvkelso/natural-earth-vector, geojson/): land, minor_islands, lakes, lakes_north_america,
lakes_europe, admin_1_states_provinces_lines, admin_0_boundary_lines_land, populated_places_simple.
One file per 10x10 degree square, named by its south-west corner ("-90_40.json"); all sea = no file (see index.json).
Each: land / lakes = rings (fill even-odd: sea, then land, then lakes), state / country = lines, city = [name, lat,
lon, people in thousands]. A ring or line is [x, y, dx, dy, dx, dy ...] in 1/200 degree from the corner.
The app draws it (web/app/3-weather.js buildRadarMap)."""
import json, math, os, sys
from shapely.geometry import shape, box
from shapely.strtree import STRtree
from shapely.validation import make_valid

SRC, OUT = sys.argv[1], os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'docs', 'map')
STEP, Q, TOL = 10, 200, 0.004                # square size (degrees), units per degree, simplify (degrees, under half an LED up close)
MIN_LAKE = 0.0004                            # square degrees (about 4 LEDs up close); smaller ones are only specks

def load(name): return json.load(open(f'{SRC}/ne_10m_{name}.geojson'))['features']
def geoms(*names, simplify=True, keep=lambda p: True):
    out = []
    for n in names:
        for f in load(n):
            if not f['geometry'] or not keep(f['properties']): continue
            g = shape(f['geometry'])
            if simplify: g = g.simplify(TOL)
            if not g.is_valid: g = make_valid(g)
            out += [p for p in getattr(g, 'geoms', [g]) if not p.is_empty]
    return out

def enc(coords, x0, y0):
    pts = []
    for x, y in ((round((c[0] - x0) * Q), round((c[1] - y0) * Q)) for c in coords):
        if not pts or pts[-1] != (x, y): pts.append((x, y))
    if len(pts) < 2: return None
    r = [*pts[0]]
    for a, b in zip(pts, pts[1:]): r += [b[0] - a[0], b[1] - a[1]]
    return r

def parts(g, kind):
    if g.geom_type == kind: yield g
    for p in getattr(g, 'geoms', []): yield from parts(p, kind)

land = geoms('land', 'minor_islands')
lakes = [g for g in geoms('lakes', 'lakes_north_america', 'lakes_europe') if g.area >= MIN_LAKE]
# state lines only where states are big and people know them; elsewhere (counties, departments) they are only clutter
BIG = {'USA', 'CAN', 'MEX', 'AUS', 'BRA', 'ARG', 'IND', 'CHN', 'RUS', 'ZAF', 'DEU', 'ESP'}
state = geoms('admin_1_states_provinces_lines', keep=lambda p: (p.get('ADM0_A3') or p.get('adm0_a3')) in BIG)
country = geoms('admin_0_boundary_lines_land')
cities = sorted(([p['properties'], *p['geometry']['coordinates'][:2]] for p in load('populated_places_simple')), key=lambda c: -(c[0]['pop_max'] or 0))
trees = {k: (v, STRtree(v)) for k, v in dict(land=land, lakes=lakes, state=state, country=country).items()}

os.makedirs(OUT, exist_ok=True)
for f in os.listdir(OUT): os.remove(os.path.join(OUT, f))
names, total = [], 0
for x0 in range(-180, 180, STEP):
    for y0 in range(-90, 90, STEP):
        sq, t = box(x0, y0, x0 + STEP, y0 + STEP), {}
        for k, (gs, tree) in trees.items():
            rows, lake_seen = [], None
            for i in tree.query(sq):
                c = gs[i].intersection(sq)
                if k == 'lakes':                          # the same lake can be in two files: draw it once (even-odd)
                    if lake_seen is not None: c = c.difference(lake_seen)
                    lake_seen = c if lake_seen is None else lake_seen.union(c)
                if k in ('land', 'lakes'):
                    for p in parts(c, 'Polygon'):
                        if p.area < (MIN_LAKE if k == 'lakes' else 0.00002): continue
                        rows += [enc(r.coords, x0, y0) for r in (p.exterior, *p.interiors)]
                else:
                    rows += [enc(p.coords, x0, y0) for p in parts(c, 'LineString')]
            t[k] = [r for r in rows if r]
        t['city'] = [[p['nameascii'], round(la, 3), round(lo, 3), round((p['pop_max'] or 0) / 1000)] for p, lo, la in cities if x0 <= lo < x0 + STEP and y0 <= la < y0 + STEP]
        if not t['land']: continue
        s = json.dumps(t, separators=(',', ':'), ensure_ascii=True)
        open(f'{OUT}/{x0}_{y0}.json', 'w').write(s)
        names.append(f'{x0}_{y0}'); total += len(s)
json.dump(names, open(f'{OUT}/index.json', 'w'), separators=(',', ':'))
print(len(names), 'squares', total // 1024, 'KB')

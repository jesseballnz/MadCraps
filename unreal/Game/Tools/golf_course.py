#!/usr/bin/env python3
"""Bake real golf holes into Content/Golf/*.golf (stdlib only).
Layout: OpenStreetMap contributors, ODbL 1.0 (Overpass API). Terrain: USGS 3DEP elevation, public domain.
Run from the repository root: python3 unreal/Game/Tools/golf_course.py   (raw downloads are cached in build/golf)."""
import json, math, struct, subprocess, pathlib
ROOT = pathlib.Path(__file__).resolve().parents[3]
CACHE = ROOT / 'build' / 'golf'; OUT = ROOT / 'unreal/Game/Content/Golf'
BBOX = (36.558, -121.955, 36.578, -121.920)
# (hole, par, OSM way id, published championship yards)
HOLES = [(7, 3, 697017033, 107), (8, 4, 697017034, 416), (18, 5, 671717507, 541)]
# Surface classes, shared with GolfCore.h
ROUGH, FAIRWAY, GREEN, FRINGE, TEE, BUNKER, WATER, DEEP, PATH, OUT_ = range(10)

def curl(args, dest):
    if not dest.exists() or dest.stat().st_size < 100:
        subprocess.run(['curl', '-fsS', '--max-time', '120', '-A', 'MadCraps-golf/1.0', '-o', str(dest)] + args, check=True)
    return dest

def osm():
    b = ','.join(map(str, BBOX))
    q = (f'[out:json][timeout:60];(way["golf"]({b});way["natural"~"wood|coastline|beach|scrub|water|tree_row"]({b});'
         f'node["natural"="tree"]({b});way["building"]({b});way["landuse"="forest"]({b}););out geom;')
    return json.loads(curl(['https://overpass-api.de/api/interpreter', '--data-urlencode', 'data=' + q], CACHE / 'pebble_osm.json').read_text())['elements']

class Frame:
    """Local metres: f along tee->green, s to the golfer's right."""
    def __init__(self, a, b):
        self.lat, self.lon = a; self.kx = 111320 * math.cos(math.radians(a[0])); self.ky = 110950
        e, n = self.en(b); L = math.hypot(e, n); self.fe, self.fn = e / L, n / L
    def en(self, p): return (p[1] - self.lon) * self.kx, (p[0] - self.lat) * self.ky
    def fs(self, p):
        e, n = self.en(p); return e * self.fe + n * self.fn, e * self.fn - n * self.fe
    def latlon(self, f, s):
        e = f * self.fe + s * self.fn; n = f * self.fn - s * self.fe
        return self.lat + n / self.ky, self.lon + e / self.kx

def inside(poly, f, s):
    hit = False
    for (af, as_), (bf, bs) in zip(poly, poly[1:] + poly[:1]):
        if (as_ > s) != (bs > s) and f < af + (s - as_) / (bs - as_) * (bf - af): hit = not hit
    return hit

def fill(grid, nf, ns, f0, s0, cell, poly, value, only=None):
    """Scanline fill of a polygon into the class grid."""
    for j in range(ns):
        s = s0 + (j + .5) * cell
        xs = sorted(af + (s - as_) / (bs - as_) * (bf - af) for (af, as_), (bf, bs) in zip(poly, poly[1:] + poly[:1]) if (as_ > s) != (bs > s))
        for a, b in zip(xs[::2], xs[1::2]):
            for i in range(max(0, int((a - f0) / cell + .5)), min(nf, int((b - f0) / cell + .5))):
                if only is None or grid[j * nf + i] in only: grid[j * nf + i] = value

def segdist(p, a, b):
    df, ds = b[0] - a[0], b[1] - a[1]; L = df * df + ds * ds or 1e-9
    t = max(0, min(1, ((p[0] - a[0]) * df + (p[1] - a[1]) * ds) / L))
    return math.hypot(p[0] - a[0] - df * t, p[1] - a[1] - ds * t), (df * (p[1] - a[1] - ds * t) - ds * (p[0] - a[0] - df * t))

def dem(frame, f0, s0, f1, s1, step, name):
    corners = [frame.latlon(f, s) for f in (f0, f1) for s in (s0, s1)]
    la0, la1 = min(c[0] for c in corners), max(c[0] for c in corners); lo0, lo1 = min(c[1] for c in corners), max(c[1] for c in corners)
    w = int((lo1 - lo0) * frame.kx / step) + 1; h = int((la1 - la0) * frame.ky / step) + 1
    url = ('https://elevation.nationalmap.gov/arcgis/rest/services/3DEPElevation/ImageServer/exportImage?'
           f'bbox={lo0},{la0},{lo1},{la1}&bboxSR=4326&imageSR=4326&size={w},{h}&adjustAspectRatio=false&format=bsq&pixelType=F32&interpolation=RSP_BilinearInterpolation&f=image')
    raw = curl([url], CACHE / f'dem_{name}.bin').read_bytes(); v = struct.unpack(f'<{w*h}f', raw[:w * h * 4])
    def at(lat, lon):
        x = max(0, min(w - 1.001, (lon - lo0) / (lo1 - lo0) * w - .5)); y = max(0, min(h - 1.001, (la1 - lat) / (la1 - la0) * h - .5))
        i, j = int(x), int(y); u, t = x - i, y - j
        q = [v[j * w + i], v[j * w + i + 1], v[(j + 1) * w + i], v[(j + 1) * w + i + 1]]
        q = [z if -5 < z < 500 else 0 for z in q]
        return (q[0] * (1 - u) + q[1] * u) * (1 - t) + (q[2] * (1 - u) + q[3] * u) * t
    return at

def main():
    CACHE.mkdir(parents=True, exist_ok=True); OUT.mkdir(parents=True, exist_ok=True)
    els = osm()
    ll = lambda e: [(g['lat'], g['lon']) for g in e['geometry']]
    for hole, par, wid, yards in HOLES:
        way = next(e for e in els if e['id'] == wid); line_ll = ll(way)
        frame = Frame(line_ll[0], line_ll[-1]); line = [frame.fs(p) for p in line_ll]
        cell = 1.0
        f0 = min(p[0] for p in line) - 60; f1 = max(p[0] for p in line) + 110
        s0 = min(p[1] for p in line) - 120; s1 = max(p[1] for p in line) + 120
        nf, ns = int((f1 - f0) / cell), int((s1 - s0) / cell)
        poly = lambda e: [frame.fs(p) for p in ll(e)]
        near = lambda P: any(f0 - 60 < f < f1 + 60 and s0 - 60 < s < s1 + 60 for f, s in P)
        golf = lambda k: [poly(e) for e in els if e.get('tags', {}).get('golf') == k and 'geometry' in e and near(poly(e))]
        greens = golf('green'); green = min(greens, key=lambda P: math.dist((sum(p[0] for p in P) / len(P), sum(p[1] for p in P) / len(P)), line[-1]))
        pin = (sum(p[0] for p in green) / len(green), sum(p[1] for p in green) / len(green))
        grid = bytearray([ROUGH]) * (nf * ns)
        # Deep rough: everything far from the line of play.
        for j in range(ns):
            for i in range(0, nf):
                p = (f0 + (i + .5) * cell, s0 + (j + .5) * cell)
                d = min(segdist(p, a, b)[0] for a, b in zip(line, line[1:]))
                if d > 48: grid[j * nf + i] = DEEP
                if d > 95: grid[j * nf + i] = OUT_
        F = lambda P, v, only=None: fill(grid, nf, ns, f0, s0, cell, P, v, only)
        for P in golf('fairway') + golf('green;fairway'): F(P, FAIRWAY)
        for P in golf('tee'): F(P, TEE)
        for e in els:
            if e.get('tags', {}).get('golf') in ('cartpath', 'path') and 'geometry' in e:
                P = poly(e)
                if not near(P): continue
                for a, b in zip(P, P[1:]):
                    n = int(math.dist(a, b) / .5) + 1
                    for k in range(n + 1):
                        f = a[0] + (b[0] - a[0]) * k / n; s = a[1] + (b[1] - a[1]) * k / n
                        for di in (-1, 0, 1):
                            for dj in (-1, 0):
                                i = int((f - f0) / cell) + di; j = int((s - s0) / cell) + dj
                                if 0 <= i < nf and 0 <= j < ns: grid[j * nf + i] = PATH
        for P in greens:  # collar: a 2.5 m ring round each green
            for dx in (-2.5, 0, 2.5):
                for dy in (-2.5, 0, 2.5): F([(f + dx, s + dy) for f, s in P], FRINGE, (ROUGH, FAIRWAY, DEEP))
        for P in greens: F(P, GREEN)
        for P in golf('bunker'): F(P, BUNKER)
        for e in els:
            if e.get('tags', {}).get('natural') == 'beach' and near(poly(e)): F(poly(e), BUNKER, (ROUGH, DEEP, OUT_))
        # Ocean: OSM coastlines have water on the right of the way's direction.
        coast = []
        for e in els:
            if e.get('tags', {}).get('natural') == 'coastline':
                P = poly(e); coast += list(zip(P, P[1:]))
        height = dem(frame, f0, s0, f1, s1, 1.0, str(hole))
        hz = lambda f, s: height(*frame.latlon(f, s))
        sea = bytearray(nf * ns)
        for j in range(0, ns):
            for i in range(0, nf):
                p = (f0 + (i + .5) * cell, s0 + (j + .5) * cell)
                if hz(*p) > 6: continue
                # nearest segment decides which side; ties at shared vertices use the larger cross magnitude
                best = min((segdist(p, a, b) for a, b in coast), key=lambda r: (round(r[0], 3), -abs(r[1])))
                # s is mirrored relative to east/north, so "right of travel" is a positive cross here
                if best[1] > 0 or hz(*p) < .15: sea[j * nf + i] = 1; grid[j * nf + i] = WATER
        hc = 2.0; hf, hs = int((f1 - f0) / hc) + 2, int((s1 - s0) / hc) + 2
        H = []
        for j in range(hs):
            for i in range(hf):
                f = f0 + i * hc; s = s0 + j * hc; z = hz(f, s)
                ci, cj = min(nf - 1, max(0, int((f - f0) / cell))), min(ns - 1, max(0, int((s - s0) / cell)))
                c = grid[cj * nf + ci]
                if c == WATER: z = min(z, -.8)
                H.append(z)
        trees = []
        def add(f, s, seed):
            if not (f0 < f < f1 and s0 < s < s1): return
            if grid[int((s - s0) / cell) * nf + int((f - f0) / cell)] not in (ROUGH, DEEP, OUT_): return
            k = .8 + (seed * 7919 % 100) / 200
            trees.append((f, s, 4.2 * k, 10.5 * k))
        for e in els:
            t = e.get('tags', {})
            if t.get('natural') == 'tree': add(*frame.fs((e['lat'], e['lon'])), e['id'] % 1000)
            elif (t.get('natural') == 'wood' or t.get('landuse') == 'forest') and 'geometry' in e:
                P = poly(e)
                if not near(P): continue
                lo = (min(p[0] for p in P), min(p[1] for p in P)); hi = (max(p[0] for p in P), max(p[1] for p in P))
                for a in range(int((hi[0] - lo[0]) / 8)):
                    for b in range(int((hi[1] - lo[1]) / 8)):
                        f = lo[0] + a * 8 + (a * 37 + b * 11) % 5; s = lo[1] + b * 8 + (a * 13 + b * 29) % 5
                        if inside(P, f, s): add(f, s, a * 31 + b)
        builds = []
        for e in els:
            if 'building' in e.get('tags', {}) and 'geometry' in e:
                P = poly(e)[:-1]
                if 2 < len(P) < 40 and any(f0 < f < f1 and s0 < s < s1 for f, s in P): builds.append(P)
        name = f'PEBBLE BEACH  HOLE {hole}'
        length = sum(math.dist(a, b) for a, b in zip(line, line[1:])) / .9144
        with open(OUT / f'pebble{hole}.golf', 'wb') as o:
            w = lambda fmt, *v: o.write(struct.pack('<' + fmt, *v))
            w('4s3i', b'GLF1', hole, par, yards); w('32s', name.encode())
            w('2f', *pin); w('i', len(line))
            for p in line: w('2f', *p)
            w('2f f 2i', f0, s0, cell, nf, ns); o.write(bytes(grid))
            w('f 2i', hc, hf, hs); w(f'{len(H)}f', *H)
            w('i', len(trees))
            for t in trees: w('4f', *t)
            w('i', len(builds))
            for P in builds:
                w('i', len(P))
                for p in P: w('2f', *p)
        counts = {k: grid.count(v) for k, v in [('fair', FAIRWAY), ('green', GREEN), ('bunker', BUNKER), ('sea', WATER)]}
        print(f'hole {hole} par {par}: card {yards} yd, OSM line {length:.0f} yd, grid {nf}x{ns}, trees {len(trees)}, buildings {len(builds)}, tee {hz(0,0):.1f} m, green {hz(*pin):.1f} m, {counts}')

if __name__ == '__main__': main()

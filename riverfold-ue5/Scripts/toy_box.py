#!/usr/bin/env python3
"""Makes the models and the sound of AddOns/toy-box, an example of an add-on with looks of its own. python3 -I Scripts/toy_box.py
Any program that writes .glb does the same, such as Blender: see Docs/own-looks.md. Metres, y is up, and the front looks along z."""
import json, math, os, random, struct, zlib

HERE = os.path.join(os.path.dirname(os.path.dirname(os.path.abspath(__file__))), 'AddOns', 'toy-box')

def png(wide, high, colour):
    rows = b''.join(b'\0' + b''.join(bytes(colour(x, y)) for x in range(wide)) for y in range(high))
    part = lambda kind, data: struct.pack('>I', len(data)) + kind + data + struct.pack('>I', zlib.crc32(kind + data))
    return b'\x89PNG\r\n\x1a\n' + part(b'IHDR', struct.pack('>IIBBBBB', wide, high, 8, 2, 0, 0, 0)) + part(b'IDAT', zlib.compress(rows, 9)) + part(b'IEND', b'')

class Model:
    def __init__(self): self.parts, self.turning = {}, [] # Turning: a model and where it stands. It is called "wheel", so it turns in the game.
    def quad(self, paint, a, b, c, d, uv=((0, 1), (1, 1), (1, 0), (0, 0))):
        """The corners turn left, seen from outside."""
        u, v = [b[i] - a[i] for i in range(3)], [d[i] - a[i] for i in range(3)]
        n = [u[1] * v[2] - u[2] * v[1], u[2] * v[0] - u[0] * v[2], u[0] * v[1] - u[1] * v[0]]
        l = math.sqrt(sum(x * x for x in n)); n = [x / l for x in n]
        p = self.parts.setdefault(paint, ([], [], [], [])); k = len(p[0])
        p[0].extend((a, b, c, d)); p[1].extend([n] * 4); p[2].extend(uv); p[3].extend((k, k + 1, k + 2, k, k + 2, k + 3))
    def box(self, paint, x0, y0, z0, x1, y1, z1):
        P = lambda x, y, z: (x1 if x else x0, y1 if y else y0, z1 if z else z0)
        for f in (((0,0,1),(1,0,1),(1,1,1),(0,1,1)), ((1,0,0),(0,0,0),(0,1,0),(1,1,0)), ((1,0,1),(1,0,0),(1,1,0),(1,1,1)), ((0,0,0),(0,0,1),(0,1,1),(0,1,0)), ((0,1,1),(1,1,1),(1,1,0),(0,1,0)), ((0,0,0),(1,0,0),(1,0,1),(0,0,1))): self.quad(paint, *[P(*c) for c in f])
    def wheel(self, paint, x0, x1, y, z, r, sides=16):
        at = lambda x, i: (x, y + r * math.sin(i * 2 * math.pi / sides), z + r * math.cos(i * 2 * math.pi / sides))
        for i in range(sides):
            self.quad(paint, at(x0, i), at(x1, i), at(x1, i + 1), at(x0, i + 1))
            if i % 2 == 0:
                self.quad(paint, (x1, y, z), at(x1, i + 2), at(x1, i + 1), at(x1, i)); self.quad(paint, (x0, y, z), at(x0, i), at(x0, i + 1), at(x0, i + 2))
    def smooth(self, paint, rows, out):
        """A sheet of points in rows, with the way that the surface looks in each. From outside, the next point is to the right and the next row above."""
        p = self.parts.setdefault(paint, ([], [], [], [])); k, w = len(p[0]), len(rows[0])
        for r, o in zip(rows, out): p[0].extend(tuple(q) for q in r); p[1].extend(o); p[2].extend([(0, 0)] * w)
        for i in range(len(rows) - 1):
            for j in range(w - 1): a = k + i * w + j; p[3].extend((a, a + 1, a + w + 1, a, a + w + 1, a + w))
    def lathe(self, paint, at, axis, rings, sides=18):
        """Turned round an axis of length 1: rings of (radius, how far along it)."""
        u = (0, 1, 0) if not axis[1] else (0, 0, 1); v = [axis[1] * u[2] - axis[2] * u[1], axis[2] * u[0] - axis[0] * u[2], axis[0] * u[1] - axis[1] * u[0]]
        for (r, a), (q, b) in zip(rings, rings[1:]):
            l = math.hypot(b - a, r - q) or 1; e, f = (b - a) / l, (r - q) / l # Each ring of its own, with edges between them.
            round_ = [(math.cos(2 * math.pi * i / sides), math.sin(2 * math.pi * i / sides)) for i in range(sides + 1)]
            ring = lambda R, A: [[at[i] + axis[i] * A + R * (c * u[i] + s * v[i]) for i in range(3)] for c, s in round_]
            n = [[axis[i] * f + e * (c * u[i] + s * v[i]) for i in range(3)] for c, s in round_]
            self.smooth(paint, [ring(r, a), ring(q, b)], [n, n])
    def tube(self, paint, line, r, sides=8):
        """A round bar along points."""
        rows, out, side = [], [], None
        for i, p in enumerate(line):
            a, b = line[max(0, i - 1)], line[min(len(line) - 1, i + 1)]; l = math.dist(a, b); d = [(b[k] - a[k]) / l for k in range(3)]
            side = side or ((1, 0, 0) if abs(d[0]) < .7 else (0, 1, 0)); k = sum(x * y for x, y in zip(side, d)); u = [x - k * y for x, y in zip(side, d)]; l = math.hypot(*u); u = [x / l for x in u]; side = u
            v = [d[1] * u[2] - d[2] * u[1], d[2] * u[0] - d[0] * u[2], d[0] * u[1] - d[1] * u[0]]
            n = [[math.cos(t) * u[k] + math.sin(t) * v[k] for k in range(3)] for t in [2 * math.pi * j / sides for j in range(sides + 1)]]
            rows.append([[p[k] + r * q[k] for k in range(3)] for q in n]); out.append(n)
        self.smooth(paint, rows, out)
    def beam(self, paint, a, b, half, z0, z1):
        """A bar from a to b, both (x, y), seen from the front."""
        l = math.hypot(b[0] - a[0], b[1] - a[1]); ox, oy = -(b[1] - a[1]) / l * half, (b[0] - a[0]) / l * half
        P = lambda q, s, z: (q[0] + s * ox, q[1] + s * oy, z)
        for f in (((a,-1,z1),(b,-1,z1),(b,1,z1),(a,1,z1)), ((b,-1,z0),(a,-1,z0),(a,1,z0),(b,1,z0)), ((a,1,z1),(b,1,z1),(b,1,z0),(a,1,z0)), ((a,-1,z0),(b,-1,z0),(b,-1,z1),(a,-1,z1)), ((b,-1,z1),(b,-1,z0),(b,1,z0),(b,1,z1)), ((a,-1,z0),(a,-1,z1),(a,1,z1),(a,1,z0))): self.quad(paint, *[P(*c) for c in f])
    def write(self, path, paints, picture=None):
        data, views, accessors, meshes, materials, nodes = b'', [], [], [], [], []
        def view(b):
            nonlocal data
            data += b'\0' * (-len(data) % 4); views.append({'buffer': 0, 'byteOffset': len(data), 'byteLength': len(b)}); data += b; return len(views) - 1
        def floats(rows, kind):
            a = {'bufferView': view(b''.join(struct.pack('<%df' % len(r), *r) for r in rows)), 'componentType': 5126, 'count': len(rows), 'type': kind}
            if kind == 'VEC3': a['min'], a['max'] = [min(r[i] for r in rows) for i in range(3)], [max(r[i] for r in rows) for i in range(3)]
            accessors.append(a); return len(accessors) - 1
        for which, (model, places) in enumerate([(self, [(0, 0, 0)])] + self.turning):
            primitives = []
            for name, (p, n, uv, corners) in model.parts.items():
                colour, rough, metal, covered = paints[name]
                m = {'name': name, 'pbrMetallicRoughness': {'baseColorFactor': [*(((colour >> s & 255) / 255) ** 2.2 for s in (16, 8, 0)), 1], 'metallicFactor': metal, 'roughnessFactor': rough}}
                if covered: m['pbrMetallicRoughness']['baseColorTexture'] = {'index': 0}
                materials.append(m)
                has = {'POSITION': floats(p, 'VEC3'), 'NORMAL': floats(n, 'VEC3'), 'TEXCOORD_0': floats(uv, 'VEC2')}
                accessors.append({'bufferView': view(struct.pack('<%dH' % len(corners), *corners)), 'componentType': 5123, 'count': len(corners), 'type': 'SCALAR'})
                primitives.append({'attributes': has, 'indices': len(accessors) - 1, 'material': len(materials) - 1})
            meshes.append({'primitives': primitives})
            nodes += [{'mesh': which, 'name': 'wheel.%03d' % i if which else 'body', 'translation': list(at)} for i, at in enumerate(places)]
        doc = {'asset': {'version': '2.0', 'generator': 'Riverfold toy_box.py'}, 'scene': 0, 'scenes': [{'nodes': list(range(len(nodes)))}], 'nodes': nodes, 'meshes': meshes, 'materials': materials, 'accessors': accessors}
        if picture: doc['images'] = [{'bufferView': view(picture), 'mimeType': 'image/png'}]; doc['textures'] = [{'source': 0}]
        data += b'\0' * (-len(data) % 4)
        doc['bufferViews'] = views; doc['buffers'] = [{'byteLength': len(data)}]
        words = json.dumps(doc, separators=(',', ':')).encode(); words += b' ' * (-len(words) % 4)
        os.makedirs(os.path.dirname(path), exist_ok=True)
        with open(path, 'wb') as f: f.write(struct.pack('<4sIIII', b'glTF', 2, 28 + len(words) + len(data), len(words), 0x4E4F534A) + words + struct.pack('<II', len(data), 0x004E4942) + data)
        print(os.path.relpath(path, HERE), sum(len(c) * len(places) for m, places in [(self, [0])] + self.turning for _, _, _, c in m.parts.values()) // 3, 'triangles')

class Hull:
    """A body with round corners. A place on it is how far along its outline, from the middle of the front over the left side, and how high. 0.01 `out` is a centimetre before it."""
    WIDE, LONG, ROUND = 1.2, 3.25, .78
    PROFILE = [(.38, .10), (.44, .04), (.56, .0), (1.45, .0), (1.9, .03), (2.25, .09), (2.45, .17), (2.60, .30), (2.69, .46), (2.74, .66), (2.77, .9), (2.78, 1.2)] # Height, and how far inwards.
    def __init__(self): self.round = 2 * (2 * self.WIDE + 2 * self.LONG - 4 * self.ROUND) + 2 * math.pi * self.ROUND
    def place(self, s, y, inwards=None, out=0):
        k = 0
        while k < len(self.PROFILE) - 2 and y > self.PROFILE[k + 1][0]: k += 1
        (a, i), (b, j) = self.PROFILE[k:k + 2]
        if inwards is None: inwards = i + (j - i) * (y - a) / (b - a)
        inwards -= out
        w, l, r, side = self.WIDE - self.ROUND, self.LONG - self.ROUND, self.ROUND, 1
        s = (s + self.round / 2) % self.round - self.round / 2
        if s < 0: s, side = -s, -1
        q = math.pi / 2 * r; shrink = max(0, inwards - r); r2 = max(0, r - inwards)
        if s < w: p = (s, l + r2)
        elif s < w + q: t = (s - w) / r; p = (w + r2 * math.sin(t), l + r2 * math.cos(t))
        elif s < w + q + 2 * l: p = (w + r2, l - (s - w - q))
        elif s < w + 2 * q + 2 * l: t = (s - w - q - 2 * l) / r; p = (w + r2 * math.cos(t), -l - r2 * math.sin(t))
        else: p = (w - (s - w - 2 * q - 2 * l), -l - r2)
        return (side * max(0, p[0] - shrink), y, math.copysign(max(0, abs(p[1]) - shrink), p[1]))
    def outwards(self, s, y):
        a, b, c, d = self.place(s - .03, y), self.place(s + .03, y), self.place(s, max(.381, y - .03)), self.place(s, min(2.779, y + .03))
        u, v = [b[i] - a[i] for i in range(3)], [d[i] - c[i] for i in range(3)]
        n = [u[2] * v[1] - u[1] * v[2], u[0] * v[2] - u[2] * v[0], u[1] * v[0] - u[0] * v[1]]
        l = math.sqrt(sum(x * x for x in n)) or 1
        return [-x / l for x in n] if l > 1e-6 else [0, 1, 0]
    def patch(self, m, paint, s0, s1, y0, y1, out=.0, corner=0, step=.25):
        """A part of the outside between two places, such as a window with round corners."""
        ys = {y0, y1} | {h for h, _ in self.PROFILE if y0 < h < y1}
        for i in range(4 if corner else 0): d = corner * (1 - math.cos(math.pi / 6 * i)); ys |= {y0 + d, y1 - d}
        ys = sorted(ys); n = max(2, math.ceil((s1 - s0) / step)); rows = []
        for y in ys:
            d = corner - min(corner, y - y0, y1 - y); cut = corner - math.sqrt(max(0, corner * corner - d * d))
            rows.append([(s0 + cut + (s1 - s0 - 2 * cut) * i / n, y) for i in range(n + 1)])
        self.sheet(m, paint, rows, out)
    def sheet(self, m, paint, rows, out):
        m.smooth(paint, [[self.place(s, y, None, out) for s, y in r] for r in rows], [[self.outwards(s, y) for s, y in r] for r in rows])
    def disc(self, m, paint, s, y, r, out, low=0, sides=14):
        """Round, but nothing below `low`."""
        rows = []
        for i in range(sides + 1):
            h = max(low, y - r * math.cos(math.pi * i / sides)); w = math.sqrt(max(0, r * r - (h - y) ** 2)); rows.append([(s + w * (k / 4 - 1), h) for k in range(9)])
        self.sheet(m, paint, rows, out)
    def at(self, z): return self.WIDE - self.ROUND + math.pi / 2 * self.ROUND + self.LONG - self.ROUND - z # Along the left side. The right side has a minus.

def bus():
    """A tin bus with round corners and a key to wind it up."""
    m, h = Model(), Hull()
    for paint, a, b in (('company skirt', .38, 1.30), ('company second', 1.30, 2.45), ('company roof', 2.45, 2.78)): h.patch(m, paint, -h.round / 2, h.round / 2, a, b, step=.3)
    h.patch(m, 'chrome', -h.round / 2, h.round / 2, 1.27, 1.33, .025, step=.3); h.patch(m, 'chrome', -h.round / 2, h.round / 2, 2.42, 2.46, .02, step=.3)
    def window(s0, s1, y0=1.48, y1=2.2, r=.14, out=.012):
        h.patch(m, 'chrome', s0 - .035, s1 + .035, y0 - .035, y1 + .035, out, r + .035, .3); h.patch(m, 'window', s0, s1, y0, y1, out + .01, r, .3)
    for s in (-1, 1): # Two panes in front that go round the corner.
        window(*sorted((s * .035, s * 1.42)), 1.46, 2.24);
        for i in range(5):
            if s < 0 and i == 2: continue
            z = 1.98 - i * .98; window(*sorted((s * (h.at(z) - .41), s * (h.at(z) + .41))))
    window(h.round / 2 - .7, h.round / 2 + .7, 1.5, 2.15)
    for k in (0, 1): a = -h.at(.02) - .41 + k * .43; window(a, a + .39, .50, 2.2, .08, .035) # The door.
    h.patch(m, 'sign', -.5, .5, 2.29, 2.40, .03, .04); h.patch(m, 'letters', -.36, -.06, 2.325, 2.365, .036, .01); h.patch(m, 'letters', .02, .34, 2.325, 2.365, .036, .01)
    h.patch(m, 'dark', -.40, .40, .68, 1.16, .012, .12)
    for i in range(5): h.patch(m, 'chrome', -.37, .37, .73 + i * .085, .765 + i * .085, .035, .016)
    for s in (-1, 1):
        x = s * .68; m.lathe('company skirt', (x, .92, 3.05), (0, 0, 1), [(.20, 0), (.20, .20), (.17, .24)]); m.lathe('chrome', (x, .92, 3.05), (0, 0, 1), [(.19, .22), (.18, .27), (.145, .28)]); m.lathe('lamp', (x, .92, 3.05), (0, 0, 1), [(.15, .26), (.11, .30), (0, .32)])
        m.lathe('red', (s * .82, .86, -3.02), (0, 0, -1), [(.09, .1), (.09, .17), (.05, .2), (0, .21)])
        m.lathe('orange', (s * .84, 1.2, 3.02), (0, 0, 1), [(.05, .05), (.05, .14), (0, .17)])
        for z in (-1.98, 1.95):
            q = s * h.at(z); h.disc(m, 'dark', q, .46, .55, .008, .385)
            m.tube('company skirt', [(s * 1.20, .44 + .57 * math.sin(a), z + .57 * math.cos(a)) for a in [math.pi * i / 12 for i in range(13)]], .065, 6)
        m.tube('chrome', [(s * .98, 1.40, 2.98), (s * 1.30, 1.50, 3.16), (s * 1.34, 1.70, 3.18)], .02); m.lathe('chrome', (s * 1.34, 1.78, 3.19), (0, 0, -1), [(0, -.05), (.10, -.03), (.12, .0), (0, .0)])
    for a, b in ((-1.5, 1.5), (h.round / 2 - 1.5, h.round / 2 + 1.5)): m.tube('chrome', [h.place(a + (b - a) * i / 14, .5, None, .1) for i in range(15)], .06, 6)
    for z in (-1.7, -.2, 1.3): m.lathe('company second', (0, 2.74, z), (0, 1, 0), [(.26, 0), (.26, .07), (.2, .11), (0, .12)])
    # The key.
    m.tube('brass', [(0, 1.05, -3.2), (0, 1.05, -3.72)], .05); m.lathe('brass', (0, 1.05, -3.2), (0, 0, -1), [(.15, 0), (.15, .05), (.1, .09), (.05, .1)])
    for s in (-1, 1): m.tube('brass', [(s * (.24 - .2 * math.cos(a)), 1.05 + .2 * math.sin(a), -3.72) for a in [2 * math.pi * i / 14 for i in range(15)]], .05, 6)
    for s in (-1, 1):
        w = Model(); w.lathe('tyre', (0, 0, 0), (s, 0, 0), [(0, -.12), (.43, -.12), (.45, -.08), (.45, .08), (.43, .12), (.31, .145)], 24); w.lathe('company second', (0, 0, 0), (s, 0, 0), [(.32, .14), (.30, .15), (.24, .11), (.12, .12)], 24)
        w.lathe('chrome', (0, 0, 0), (s, 0, 0), [(.13, .11), (.12, .17), (.07, .20), (0, .21)], 12)
        for i in range(6): a = math.pi / 3 * i; w.lathe('dark', (0, .19 * math.sin(a), .19 * math.cos(a)), (s, 0, 0), [(.035, .11), (.035, .124), (0, .124)], 6)
        m.turning.append((w, [(s * 1.12, .45, z) for z in (-1.98, 1.95)]))
    white, chrome = (0xFFFFFF, .28, 0, 0), (0xD9DCDD, .22, .6, 0)
    m.write(os.path.join(HERE, 'models', 'bus.glb'), {'company skirt': white, 'company roof': white, 'company second': (0xF6EBD2, .35, 0, 0), 'chrome': chrome, 'window': (0x2C4254, .1, 0, 0), 'dark': (0x1E2124, .7, 0, 0), 'sign': (0x23272B, .4, 0, 0), 'letters': (0xF7D774, .5, 0, 0),
        'lamp': (0xFFF3CF, .2, 0, 0), 'red': (0xC9342B, .25, 0, 0), 'orange': (0xF09A2E, .25, 0, 0), 'brass': (0xE0AC48, .3, .5, 0), 'tyre': (0x232220, .85, 0, 0)})

def house():
    """Blocks of wood with letters, to try a picture: each side shows a row of four painted blocks."""
    colours = [(196, 72, 58), (62, 118, 160), (222, 172, 62), (92, 140, 78)]
    grain = random.Random(7)
    lines = [grain.randint(-9, 9) for _ in range(128)]
    def dot(x, y):
        block, u, v = x // 64, x % 64, y % 64
        if min(u, v, 63 - u, 63 - v) < 3: return (120, 86, 52)
        if min(u, v, 63 - u, 63 - v) < 8: return tuple(max(0, min(255, c + lines[y])) for c in colours[(block + y // 64) % 4])
        letter = 18 < u < 26 or 38 < u < 46 or (28 < v < 36 and 18 < u < 46)
        return tuple(max(0, min(255, c + lines[y])) for c in (colours[(block + y // 64) % 4] if letter else (226, 196, 148)))
    m = Model()
    for a, b in (((-4, 3), (4, 3)), ((4, 3), (4, -3)), ((4, -3), (-4, -3)), ((-4, -3), (-4, 3))):
        m.quad('blocks', (a[0], -1.5, a[1]), (b[0], -1.5, b[1]), (b[0], 4, b[1]), (a[0], 4, a[1]))
    for s in (1, -1):
        m.quad('company roof', *(((-4.4, 3.8, 3.4), (4.4, 3.8, 3.4), (4.4, 6.2, 0), (-4.4, 6.2, 0)) if s > 0 else ((4.4, 3.8, -3.4), (-4.4, 3.8, -3.4), (-4.4, 6.2, 0), (4.4, 6.2, 0))))
        m.quad('roof below', *(((4.4, 3.7, 3.4), (-4.4, 3.7, 3.4), (-4.4, 6.1, 0), (4.4, 6.1, 0)) if s > 0 else ((-4.4, 3.7, -3.4), (4.4, 3.7, -3.4), (4.4, 6.1, 0), (-4.4, 6.1, 0))))
        x = 4 * s
        m.quad('gable', *(((x, 4, 3), (x, 4, -3), (x, 6.1, 0), (x, 6.1, 0)) if s > 0 else ((x, 4, -3), (x, 4, 3), (x, 6.1, 0), (x, 6.1, 0))))
    m.box('door', -.6, 0, 3, .6, 2.1, 3.08)
    for x in (-2.9, 1.7): m.box('window', x, 1.1, 3, x + 1.2, 2.3, 3.06)
    m.box('chimney', 1.8, 4.5, -1.4, 2.5, 7, -.7)
    m.write(os.path.join(HERE, 'models', 'house.glb'), {'blocks': (0xFFFFFF, .7, 0, 1), 'company roof': (0xB5533C, .7, 0, 0), 'roof below': (0x8A6B48, .8, 0, 0), 'gable': (0xE2C494, .7, 0, 0), 'door': (0x3E76A0, .5, 0, 0), 'window': (0x2A3640, .1, 0, 0), 'chimney': (0xC4483A, .8, 0, 0)}, png(256, 128, dot))

def tower():
    """Blocks on top of each other, for an object in the landscape."""
    m = Model(); y = 0; dice = random.Random(11)
    for i, (half, paint) in enumerate(((1.5, 'red'), (1.3, 'blue'), (1.1, 'yellow'), (.9, 'green'))):
        x, z = [dice.uniform(-.2, .2) if i else 0 for _ in '12']
        m.box(paint, x - half, y - (.8 if not i else 0), z - half, x + half, y + half * 2, z + half)
        m.box('wood', x - half * .55, y + half * .45, z - half - .03, x + half * .55, y + half * 1.55, z + half + .03)
        y += half * 2
    m.box('lamp', x - .3, y, z - .3, x + .3, y + .3, z + .3)
    m.write(os.path.join(HERE, 'models', 'tower.glb'), {'red': (0xC4483A, .7, 0, 0), 'blue': (0x3E76A0, .7, 0, 0), 'yellow': (0xDEAC3E, .7, 0, 0), 'green': (0x5C8C4E, .7, 0, 0), 'wood': (0xE2C494, .7, 0, 0), 'lamp': (0xFFF0C0, .3, 0, 0)})

TOY = {'red': (0xC4483A, .7, 0, 0), 'blue': (0x3E76A0, .7, 0, 0), 'yellow': (0xDEAC3E, .7, 0, 0), 'green': (0x5C8C4E, .7, 0, 0), 'wood': (0xE2C494, .7, 0, 0), 'lamp': (0xFFF0C0, .3, 0, 0), 'window': (0x2A3640, .1, 0, 0), 'company roof': (0xFFFFFF, .7, 0, 0), 'white': (0xF6EFE0, .6, 0, 0), 'dark': (0x33302C, .7, 0, 0)}
def finish(m, name): m.write(os.path.join(HERE, 'models', name), {k: TOY[k] for k in m.parts})

def station():
    """The building only: the street is in front, and the platform behind."""
    m = Model(); row = ('red', 'yellow', 'blue', 'green')
    for i in range(6):                      # Two layers of large blocks, with a tower in the middle.
        x = -9 + i * 3
        m.box(row[i % 4], x + .02, -1.5, -3, x + 2.98, 2.7, 3)
        m.box(row[(i + 2) % 4], x + .02, 2.7, -2.9, x + 2.98, 4.4, 2.9)
        if i not in (2, 3):
            for z0, z1 in ((3, 3.06), (-3.06, -3)): m.box('white', x + .7, .8, z0, x + 2.3, 2.5, z1); m.box('window', x + .85, .95, z0 - .03, x + 2.15, 2.35, z1 + .03)
    m.box('wood', -9.3, 4.4, -3.3, 9.3, 4.7, 3.3)
    for s in (1, -1): m.beam('company roof', (9.2 * s, 4.75), (2.4 * s, 6.3), .15, -3.2, 3.2)
    for s in (1, -1):
        for z in (3, -3):
            low, end, top = (2.4 * s, 4.7, z), (9.1 * s, 4.7, z), (2.4 * s, 6.2, z)
            m.quad('white', *((low, end, top, top) if (s > 0) == (z > 0) else (end, low, top, top)))
    m.box('white', -2.4, 4.7, -2.6, 2.4, 7.6, 2.6)
    m.box('wood', -2.7, 7.6, -2.9, 2.7, 7.9, 2.9)
    for i in range(3): m.box(('red', 'yellow', 'red')[i], -2 + i * .65, 7.9 + i * .8, -2 + i * .65, 2 - i * .65, 8.7 + i * .8, 2 - i * .65)
    for z, d in ((3, .06), (-3, -.06)):     # A door to both sides, and a clock above it.
        a, b = sorted((z, z + d)); m.box('white', -1.5, 0, a, 1.5, 2.6, b); a, b = sorted((z, z + 2 * d)); m.box('window', -1.3, 0, a, -.05, 2.4, b); m.box('window', .05, 0, a, 1.3, 2.4, b)
        for x in (-1.9, 1.7): m.box('lamp', x, 2.2, a, x + .2, 2.5, b)
    for s in (1, -1):
        for y0, y1, x0, x1, out, paint in ((5.2, 7.2, -1, 1, .06, 'dark'), (5.35, 7.05, -.85, .85, .1, 'wood'), (6.15, 6.95, -.06, .06, .14, 'dark'), (6.14, 6.26, -.06, .6, .14, 'dark')):
            a, b = sorted((2.6 * s, (2.6 + out) * s)); m.box(paint, x0, y0, a, x1, y1, b)
    finish(m, 'station.glb')

def bridge():
    """One side of a field of 12 m, seen from outside. The game repeats it along both sides."""
    m = Model(); row = ('red', 'yellow', 'blue', 'green')
    for i in range(6): m.box(row[i % 4], -6 + i * 2 + .02, -1.3, .02, -4 + i * 2 - .02, .1, .4)
    m.box('wood', -6, 1, .1, 6, 1.15, .3)
    at = lambda i: (-5.8 + i * 1.16, .2 + 3.6 * math.sin(math.pi * i / 10))
    for i in range(10): m.beam('company roof', at(i), at(i + 1), .16, .06, .36)
    for i in range(1, 10): m.box('white', at(i)[0] - .07, .1, .14, at(i)[0] + .07, at(i)[1], .28)
    for x in (-6, 5.8): m.box('wood', x, .1, .02, x + .2, 1.5, .4)
    finish(m, 'bridge.glb')

def track():
    """Four sleepers. The rails and the stones below are those of the game."""
    m = Model()
    for i, paint in enumerate(('red', 'yellow', 'blue', 'green')): z = -.975 + i * .65; m.box(paint, -1.3, -.15, z - .13, 1.3, 0, z + .13)
    for x in (-.75, .75):
        for i in range(4): z = -.975 + i * .65; m.box('dark', x - .16, 0, z - .1, x + .16, .03, z + .1)
    m.box('white', -.06, -.13, -1.3, .06, -.05, 1.3)
    finish(m, 'track.glb')

def click():
    """Two blocks of wood."""
    rate, dice = 22050, random.Random(3)
    s = [math.exp(-t / rate * 60) * (.6 * math.sin(2 * math.pi * 900 * t / rate) + .3 * math.sin(2 * math.pi * 2130 * t / rate) + .1 * dice.uniform(-1, 1)) for t in range(rate // 7)]
    data = b''.join(struct.pack('<h', int(26000 * x)) for x in s)
    os.makedirs(os.path.join(HERE, 'sounds'), exist_ok=True)
    with open(os.path.join(HERE, 'sounds', 'wood.wav'), 'wb') as f: f.write(b'RIFF' + struct.pack('<I', 36 + len(data)) + b'WAVEfmt ' + struct.pack('<IHHIIHH', 16, 1, 1, rate, rate * 2, 2, 16) + b'data' + struct.pack('<I', len(data)) + data)

bus(); house(); tower(); station(); bridge(); track(); click()

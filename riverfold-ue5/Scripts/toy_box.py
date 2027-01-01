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

def bus():
    m = Model()
    m.box('company body', -1.2, .45, -3.2, 1.2, 1.5, 3.2)
    m.box('company top', -1.2, 2.45, -3.2, 1.2, 2.6, 3.2)
    m.box('window all round', -1.15, 1.5, -3.15, 1.15, 2.45, 3.15)
    for z in (-3.2, -1.62, -.06, 1.5, 3.08):
        for x in (-1.2, 1.08): m.box('company post', x, 1.5, z, x + .12, 2.45, z + .12)
    m.box('roof', -1.05, 2.6, -3, 1.05, 2.72, 3)
    m.box('company nose', -.75, .45, 3.2, .75, 1.3, 3.3)
    for x in (-.95, .7): m.box('lamp', x, .7, 3.2, x + .25, .95, 3.29)
    w = Model(); w.wheel('tyre', -.15, .15, 0, 0, .45)
    for a, b in ((.3, .07), (.07, .3)): w.box('hub', -.17, -a, -b, .17, a, b)
    m.turning.append((w, [(x, .45, z) for z in (-2, 2) for x in (-1.1, 1.1)]))
    m.write(os.path.join(HERE, 'models', 'bus.glb'), {'company body': (0xFFFFFF, .35, 0, 0), 'company top': (0xFFFFFF, .35, 0, 0), 'company post': (0xFFFFFF, .35, 0, 0), 'company nose': (0xD8D8D8, .4, 0, 0), 'window all round': (0x2A3640, .1, 0, 0), 'roof': (0xF2E6C8, .5, 0, 0), 'lamp': (0xFFF0C0, .3, 0, 0), 'tyre': (0x22201E, .9, 0, 0), 'hub': (0xF0B030, .5, 0, 0)})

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

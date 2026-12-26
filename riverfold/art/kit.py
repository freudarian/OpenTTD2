# This file is part of Riverfold, a game derived from OpenTTD. Licence: GNU GPL version 2, see COPYING.md.
"""Parts to build models with: walls with real window openings, roofs, chimneys and so on.

Metres. Models stand on z = 0, face the street at -y, and have their middle at the origin.
Detail: 0 nearby, 1 further away (flat windows, no small parts), 2 in the distance (walls, roof, panes).
"""
import math
import os
import random

import bpy
import numpy as np
from mathutils import Vector as V

from textures import SIZE

UP = V((0, 0, 1))
BASE_DEPTH = 4.0  # The base goes this far below the floor, for ground that slopes.


class Look:
    """What differs between the two looks, besides the textures."""
    def __init__(self, name):
        mini = name == "miniature"
        self.name, self.mini = name, mini
        self.frame = 0.11 if mini else 0.06      # Width of window frames.
        self.bar = 0.07 if mini else 0.035       # Width of glazing bars.
        self.eaves = 0.55 if mini else 0.32
        self.roof = 0.24 if mini else 0.13       # Thickness.
        self.trim = 1.5 if mini else 1.0         # Size of ledges and surrounds.
        self.white = (.97, .95, .89) if mini else (.82, .80, .74)
        self.dark = (.20, .23, .27) if mini else (.06, .065, .07)
        self.stone = (.95, .88, .76) if mini else (.70, .65, .56)
        self.doors = [(.16, .42, .50), (.80, .26, .20), (.95, .70, .25), (.28, .46, .30)] if mini else [(.05, .13, .11), (.26, .04, .035), (.05, .08, .17), (.13, .10, .08)]
        self.timbers = [(.50, .35, .25), (.40, .29, .23), (.62, .45, .32)] if mini else [(.17, .11, .07), (.10, .075, .055), (.26, .19, .13)]
        self.blossoms = [(.98, .45, .50), (1.0, .78, .32), (.97, .95, .90), (.72, .52, .88), (.95, .33, .25)] if mini else [(.66, .10, .16), (.80, .52, .08), (.82, .80, .74), (.36, .18, .50), (.60, .06, .03)]
        self.paints = [(.33, .60, .62), (.88, .45, .36), (.96, .77, .42), (.50, .64, .45), (.40, .50, .70), (.97, .95, .89)] if mini else [(.10, .22, .22), (.28, .07, .05), (.16, .22, .13), (.10, .15, .25), (.72, .70, .64), (.20, .13, .08)]
        self.plasters = [(.99, .90, .74), (.98, .78, .66), (.77, .87, .86)] if mini else [(.80, .75, .64), (.74, .64, .50), (.66, .69, .66)]


def linear(c):
    return tuple(x / 12.92 if x <= 0.04045 else ((x + 0.055) / 1.055) ** 2.4 for x in c)


class Mesh:
    """Collects polygons with a material, a colour and texture coordinates in metres."""
    def __init__(self, look, detail=0, seed=1):
        self.look, self.detail, self.rng = look, detail, random.Random(seed)
        self.v, self.f, self.mat, self.col, self.uv, self.nrm = [], [], [], [], [], []
        self.names = []
        self.flat_leaves = True  # Cycles draws black spots when the normals of a card are bent. A game engine does not.
        self.posts = set()
        self.flowers, self.shutters = 0.0, None  # Chance of a flower box at each window, and the colour of shutters.

    def poly(self, pts, mat, tint=(1, 1, 1), uv=None, normals=None):
        pts = [V(p) for p in pts]
        if uv is None:
            n = (pts[1] - pts[0]).cross(pts[2] - pts[0])
            if n.length < 1e-9: n = (pts[2] - pts[0]).cross(pts[-1] - pts[0])
            n.normalize()
            u = V((1, 0, 0)) if abs(n.z) > 0.999 else UP.cross(n).normalized()
            w = n.cross(u)
            s = SIZE.get(mat, 1.0)
            uv = [(p.dot(u) / s, p.dot(w) / s) for p in pts]
        if mat not in self.names: self.names.append(mat)
        first = len(self.v)
        self.v += pts
        self.f.append(tuple(range(first, first + len(pts))))
        self.mat.append(self.names.index(mat))
        self.col += [(*linear(tint), 1)] * len(pts)
        self.uv += uv
        self.nrm += normals if normals is not None and not (self.flat_leaves and mat == "leaves") else [None] * len(pts)

    def box(self, lo, hi, mat, tint=(1, 1, 1), skip="", o=V((0, 0, 0)), u=V((1, 0, 0)), n=V((0, -1, 0))):
        """Box in a frame: x along u, y along n (out of a wall), z up. Skip: any of l r b f d t."""
        p = lambda x, y, z: o + u * x + n * y + UP * z
        (x0, y0, z0), (x1, y1, z1) = lo, hi
        sides = {"f": [(x0, y1, z0), (x1, y1, z0), (x1, y1, z1), (x0, y1, z1)], "b": [(x1, y0, z0), (x0, y0, z0), (x0, y0, z1), (x1, y0, z1)],
                 "l": [(x0, y0, z0), (x0, y1, z0), (x0, y1, z1), (x0, y0, z1)], "r": [(x1, y1, z0), (x1, y0, z0), (x1, y0, z1), (x1, y1, z1)],
                 "t": [(x0, y1, z1), (x1, y1, z1), (x1, y0, z1), (x0, y0, z1)], "d": [(x0, y0, z0), (x1, y0, z0), (x1, y1, z0), (x0, y1, z0)]}
        for k, q in sides.items():
            if k not in skip: self.poly([p(*c) for c in q], mat, tint)

    def cylinder(self, a, b, r0, r1, sides, mat, tint=(1, 1, 1), cap=True):
        a, b = V(a), V(b)
        d = (b - a).normalized()
        x = d.orthogonal().normalized()
        y = d.cross(x)
        ring = [(x * math.cos(2 * math.pi * i / sides) + y * math.sin(2 * math.pi * i / sides)) for i in range(sides + 1)]
        s = SIZE.get(mat, 1)
        long = (b - a).length / s
        for i in range(sides):
            c, e = ring[i], ring[i + 1]
            w = 2 * math.pi * max(r0, r1) / s / sides
            self.poly([a + c * r0, a + e * r0, b + e * r1, b + c * r1], mat, tint, [(i * w, 0), (i * w + w, 0), (i * w + w, long), (i * w, long)], [c, e, e, c])
        if cap and r1 > 0.01: self.poly([b + c * r1 for c in ring[:-1]], mat, tint)

    # ---- Parts of a house. ----

    def pane(self, pts, dark=False):
        i = self.rng.choice([0, 5, 10, 15] if dark else range(16))
        x, y, e = i % 4 / 4, 1 - (i // 4 + 1) / 4, 0.004
        self.poly(pts, "window", uv=[(x + e, y + e), (x + .25 - e, y + e), (x + .25 - e, y + .25 - e), (x + e, y + .25 - e)])

    def wall(self, o, u, width, z0, z1, mat, tint=(1, 1, 1), openings=(), trim=None):
        """Wall from o along u, seen from outside from left to right. An opening is (x, z, width, height, kind, options)."""
        o, u = V(o), V(u)
        n = u.cross(UP)
        p = lambda x, z, d=0.0: o + u * x + UP * z + n * d
        flat = self.detail > 0
        holes = [] if flat else openings
        zs = sorted({z0, z1, *(h[1] for h in holes), *(h[1] + h[3] for h in holes)})
        for a, b in zip(zs, zs[1:]):
            x = 0.0
            for h in sorted((h for h in holes if h[1] <= a + 1e-6 and h[1] + h[3] >= b - 1e-6), key=lambda h: h[0]):
                if h[0] > x + 1e-6: self.poly([p(x, a), p(h[0], a), p(h[0], b), p(x, b)], mat, tint)
                x = h[0] + h[2]
            if x < width - 1e-6: self.poly([p(x, a), p(width, a), p(width, b), p(x, b)], mat, tint)
        for h in openings: self.opening(o, u, n, p, *h[:5], h[5] if len(h) > 5 else {}, mat, tint, trim)

    def opening(self, o, u, n, p, x, z, w, h, kind, opt, mat, tint, trim):
        L = self.look
        trim = opt.get("trim", trim) or L.white
        frame = opt.get("frame", L.white)
        flat = self.detail > 0
        d = 0.03 if flat else -opt.get("deep", 0.13)
        q = lambda x0, z0, x1, z1, e: [p(x0, z0, e), p(x1, z0, e), p(x1, z1, e), p(x0, z1, e)]
        if self.detail == 2:
            if kind == "door": self.poly(q(x, z, x + w, z + h, d), "paint", opt.get("door", L.doors[0]))
            else: self.pane(q(x, z, x + w, z + h, d))
            return
        if not flat:
            shade = tuple(c * 0.9 for c in tint)
            self.poly([p(x, z), p(x, z, d), p(x, z + h, d), p(x, z + h)], mat, shade)
            self.poly([p(x + w, z, d), p(x + w, z), p(x + w, z + h), p(x + w, z + h, d)], mat, shade)
            self.poly([p(x, z + h, d), p(x + w, z + h, d), p(x + w, z + h), p(x, z + h)], mat, shade)
            if kind != "door": self.poly([p(x, z), p(x + w, z), p(x + w, z, d), p(x, z, d)], mat, shade)
        f = opt.get("fw", L.frame)
        if flat:
            self.poly(q(x - .04, z - .06, x + w + .04, z + h + .04, d - .01), "paint", frame)
        else:
            for a in (q(x, z, x + f, z + h, d + .03), q(x + w - f, z, x + w, z + h, d + .03), q(x + f, z + h - f, x + w - f, z + h, d + .03)): self.poly(a, "paint", frame)
        if kind == "door":
            light = opt.get("light", 0.38) if h > 2.3 else 0
            top = z + h - f - light
            c = opt.get("door", L.doors[0])
            self.poly(q(x + f, z, x + w - f, top, d + .01), "paint", c)
            if light: self.pane(q(x + f, top + f, x + w - f, z + h - f, d + .012), True)
            if not flat:
                a, m = x + f, (w - 2 * f)
                for px in (0.14, 0.56):
                    for pz, ph in ((0.12, 0.30), (0.50, 0.40)):
                        self.box((a + px * m, d + .01, z + (top - z) * pz), (a + (px + .30) * m, d + .035, z + (top - z) * (pz + ph)), "paint", tuple(min(1, k * 1.25 + .01) for k in c), "b", o, u, n)
                self.box((x - .1, 0, z - .16), (x + w + .1, .34, z), "stone", (1, 1, 1), "bd", o, u, n)
            return
        self.pane(q(x + f * .5, z + f * .5, x + w - f * .5, z + h - f * .5, d + (.012 if flat else 0)), opt.get("dark", False))
        self.dress(o, u, n, x, z, w, h, opt)
        if flat: return
        self.poly(q(x + f, z, x + w - f, z + f, d + .03), "paint", frame)
        if opt.get("arch"):  # The wall comes down in both corners, and the head is a ring of stones.
            r, c, top = w / 2, x + w / 2, z + h
            rise = min(r, opt["arch"] * w)
            arc = [(c - r * math.cos(math.pi * i / 8), top - rise + rise * math.sin(math.pi * i / 8)) for i in range(9)]
            for (ax, az), (bx, bz) in zip(arc, arc[1:]):
                self.poly([p(ax, az), p(bx, bz), p(bx, top), p(ax, top)], mat, tint)
                self.poly([p(ax, az, d), p(bx, bz, d), p(bx, bz), p(ax, az)], mat, tuple(k * .8 for k in tint))
                g = lambda a, b, e=1.0: ((a - c) * (1 + .22 / r) + c, top - rise + (b - top + rise) * (1 + .22 / rise))
                (gx, gz), (hx, hz) = g(ax, az), g(bx, bz)
                self.poly([p(ax, az, .035), p(bx, bz, .035), p(hx, hz, .035), p(gx, gz, .035)], "plaster", trim)
                self.poly([p(gx, gz, .035), p(hx, hz, .035), p(hx, hz), p(gx, gz)], "plaster", trim)
        columns, rows = opt.get("bars", (2, 2))
        b = L.bar
        for i in range(1, columns):
            c = x + w * i / columns
            self.poly(q(c - b / 2, z + f, c + b / 2, z + h - f, d + .025), "paint", frame)
        for i in range(1, rows):
            c = z + h * i / rows
            self.poly(q(x + f, c - b * .6, x + w - f, c + b * .6, d + .028), "paint", frame)
        t = L.trim
        if opt.get("sill", True): self.box((x - .08, 0, z - .10 * t), (x + w + .08, .09 * t, z), "plaster", trim, "b", o, u, n)
        if opt.get("head", True) and not opt.get("arch"): self.box((x - .10, 0, z + h), (x + w + .10, .03 * t, z + h + .20 * t), "plaster", trim, "b", o, u, n)
        if opt.get("surround"):
            for a in (x - .13 * t, x + w): self.box((a, 0, z), (a + .13 * t, .04 * t, z + h), "plaster", trim, "bdt", o, u, n)

    def dress(self, o, u, n, x, z, w, h, opt):
        """Shutters and boxes with flowers. Each window gets its own luck from the seed."""
        r = self.rng
        colour = opt.get("shutters", self.shutters if r.random() < .94 else None)
        if opt.get("dress", True) and colour and w < 1.45:
            s = w * .48
            for a in (x - s - .05, x + w + .05):
                self.box((a, .0, z - .03), (a + s, .05, z + h + .03), "paint", colour, "b", o, u, n)
                if self.detail: continue
                shade = tuple(c * .78 for c in colour)
                for k in (.08, .53): self.box((a + .07, .05, z + h * k), (a + s - .07, .056, z + h * (k + .39)), "paint", shade, "blrdt", o, u, n)
        if opt.get("dress", True) and r.random() < self.flowers and self.detail < 2:
            self.flower_box(o + u * (x + w / 2) + UP * (z - .08), u, n, w * .95)

    def flower_box(self, at, u, n, w):
        r, L = self.rng, self.look
        self.box((-w / 2, .02, -.2), (w / 2, .27, .02), "paint", r.choice(L.timbers), "b", at, u, n)
        for i in range(max(2, round(w / .3)) if self.detail == 0 else 1):
            c = at + u * ((r.random() - .5) * w * .8) + n * .15 + UP * .1
            self.leaf(c, (n + UP * .6).normalized(), .24 if self.detail == 0 else w / 2.4)
        colour = r.choice(L.blossoms)
        for i in range(round(w * 9) if self.detail == 0 else 3):
            c = at + u * ((r.random() - .5) * w) + n * r.uniform(.2, .36) + UP * r.uniform(-.02, .28)
            self.flower(c, (n + UP * r.uniform(.2, 1.2)).normalized(), r.uniform(.05, .08) if self.detail == 0 else .11, colour)

    def leaf(self, at, d, half, tint=(.95, 1, .9), lean=.35):
        """Card with leaves that looks along d."""
        r = self.rng
        d2 = (d + V((r.gauss(0, lean), r.gauss(0, lean), r.gauss(0, lean)))).normalized()
        u = d2.cross(V((r.gauss(0, 1), r.gauss(0, 1), r.gauss(0, 1)))).normalized()
        q = d2.cross(u)
        k = r.uniform(.8, 1.0)
        self.poly([at - u * half - q * half, at + u * half - q * half, at + u * half + q * half, at - u * half + q * half], "leaves", [c * k for c in tint], [(0, 0), (1, 0), (1, 1), (0, 1)], [d] * 4)

    def flower(self, at, d, r, colour):
        u = d.orthogonal().normalized()
        q = d.cross(u)
        self.poly([at + u * (r * math.cos(a)) + q * (r * math.sin(a)) for a in (0, 1.257, 2.513, 3.77, 5.027)], "paint", colour)

    def beam(self, a, b, w, h, mat, tint=(1, 1, 1), up=None, skip="d"):
        """Beam from a to b, with its width sideways."""
        a, b = V(a), V(b)
        n = (b - a).normalized()
        up = V(up) if up else (UP if abs(n.z) < .95 else V((0, 1, 0)))
        u = n.cross(up).normalized()
        t = u.cross(n)
        c = [u * (-w / 2) - t * (h / 2), u * (w / 2) - t * (h / 2), u * (w / 2) + t * (h / 2), u * (-w / 2) + t * (h / 2)]
        for i in range(4):
            j = (i + 1) % 4
            self.poly([a + c[j], a + c[i], b + c[i], b + c[j]][::-1], mat, tint)
        self.poly([b + k for k in c][::-1], mat, tint), self.poly([a + k for k in c], mat, tint)

    def slab(self, pts, thick, mat, edge, tint=(1, 1, 1)):
        """Roof slope. The points go around it, seen from above, with the eaves first."""
        pts = [V(p) for p in pts]
        self.poly(pts, mat, tint)
        if self.detail == 2: return
        n = (pts[1] - pts[0]).cross(pts[2] - pts[0]).normalized()
        low = [p - UP * (thick / max(.3, n.z)) for p in pts]  # Straight down, so that two slopes meet at the ridge.
        self.poly(low[::-1], "paint", edge)
        for i in range(len(pts)):
            j = (i + 1) % len(pts)
            self.poly([low[i], low[j], pts[j], pts[i]], "paint", edge)

    def ridge(self, a, b, mat, r=0.13):
        """Rounded tiles on a ridge or hip."""
        if self.detail > 0: return
        a, b = V(a), V(b)
        r *= self.look.trim
        d = (b - a).normalized()
        side = d.cross(UP).normalized()
        up = side.cross(d)
        arc = [side * math.cos(t) * r + up * (math.sin(t) * r * .9 - .02) for t in (0, math.pi / 3, 2 * math.pi / 3, math.pi)]
        for p, q in zip(arc, arc[1:]): self.poly([a + p, a + q, b + q, b + p][::-1], mat, (.92, .92, .92))
        for e, s in ((a, 1), (b, -1)): self.poly([e + p for p in arc][::s], mat, (.8, .8, .8))

    def gutter(self, a, b, out, pipe=None):
        """Gutter along the eaves, with a pipe down to z = 0 at a share of the way."""
        if self.detail > 0: return
        a, b, out = V(a), V(b), V(out)
        u = (b - a).normalized()
        long = (b - a).length
        c = self.look.dark
        self.box((0, 0, -.12), (long, .12, 0), "paint", c, "", a, u, out)
        if pipe is not None: self.box((long * pipe - .04, pipe_back(self) , -a.z), (long * pipe + .04, pipe_back(self) + .08, -.1), "paint", c, "dt", a, u, out)

    def gable(self, x0, x1, y0, y1, eaves, pitch, wall, roof, tint=(1, 1, 1), along="x", ends=(True, True), over=None, verge=None):
        """Roof with two slopes. Returns the height of the ridge."""
        L = self.look
        e = L.eaves if over is None else over
        g = 0.22 * L.trim if over is None else over
        half = ((y1 - y0) if along == "x" else (x1 - x0)) / 2
        rise = math.tan(math.radians(pitch))
        top, low = eaves + half * rise, eaves - e * rise
        k = L.roof
        edge = verge or L.white
        if along == "x":
            m = (y0 + y1) / 2
            a, b = x0 - (g if ends[0] else 0), x1 + (g if ends[1] else 0)
            self.slab([(a, y0 - e, low + k), (b, y0 - e, low + k), (b, m, top + k), (a, m, top + k)], k, roof, edge)
            self.slab([(b, y1 + e, low + k), (a, y1 + e, low + k), (a, m, top + k), (b, m, top + k)], k, roof, edge)
            if ends[0]: self.poly([(x0, y1, eaves), (x0, y0, eaves), (x0, m, top)], wall, tint)
            if ends[1]: self.poly([(x1, y0, eaves), (x1, y1, eaves), (x1, m, top)], wall, tint)
            self.ridge((a, m, top + k), (b, m, top + k), roof)
        else:
            m = (x0 + x1) / 2
            a, b = y0 - (g if ends[0] else 0), y1 + (g if ends[1] else 0)
            self.slab([(x0 - e, b, low + k), (x0 - e, a, low + k), (m, a, top + k), (m, b, top + k)], k, roof, edge)
            self.slab([(x1 + e, a, low + k), (x1 + e, b, low + k), (m, b, top + k), (m, a, top + k)], k, roof, edge)
            if ends[0]: self.poly([(x0, y0, eaves), (x1, y0, eaves), (m, y0, top)], wall, tint)
            if ends[1]: self.poly([(x1, y1, eaves), (x0, y1, eaves), (m, y1, top)], wall, tint)
            self.ridge((m, a, top + k), (m, b, top + k), roof)
        return top

    def hip(self, x0, x1, y0, y1, eaves, pitch, roof):
        """Roof with four slopes, longest along x."""
        L = self.look
        e, k = L.eaves, L.roof
        x0, x1, y0, y1 = x0 - e, x1 + e, y0 - e, y1 + e
        rise = math.tan(math.radians(pitch))
        half = (y1 - y0) / 2
        z, m = eaves - e * rise * .35 + k, (y0 + y1) / 2
        top = z + half * rise
        a, b = V((x0 + half, m, top)), V((x1 - half, m, top))
        c = [V((x0, y0, z)), V((x1, y0, z)), V((x1, y1, z)), V((x0, y1, z))]
        for q in ([c[0], c[1], b, a], [c[1], c[2], b], [c[2], c[3], a, b], [c[3], c[0], a]): self.poly(q, roof)
        if self.detail < 2:
            for i in range(4):
                p, q = c[i], c[(i + 1) % 4]
                self.poly([p - UP * k, q - UP * k, q, p], "paint", L.white)
            self.poly([p - UP * k for p in c[::-1]], "paint", L.white)
        self.ridge(a, b, roof)
        for p, q in ((c[0], a), (c[3], a), (c[1], b), (c[2], b)): self.ridge(p, q, roof, .10)
        return top

    def chimney(self, x, y, z0, z1, mat, w=.62, d=.95, pots=2):
        self.block((x - w / 2, y - d / 2, z0), (x + w / 2, y + d / 2, z1), mat, (.92, .92, .92), "d")
        if self.detail > 0: return
        t = .07 * self.look.trim
        self.block((x - w / 2 - t, y - d / 2 - t, z1 - .28), (x + w / 2 + t, y + d / 2 + t, z1 - .12), mat, (.85, .85, .85))
        self.block((x - w / 2 - t * .4, y - d / 2 - t * .4, z1), (x + w / 2 + t * .4, y + d / 2 + t * .4, z1 + .06), "plaster", self.look.stone, "d")
        for i in range(pots):
            c = y - d / 2 + d * (i + .5) / pots
            self.cylinder((x, c, z1), (x, c, z1 + .42), .13, .10, 8, "plaster", (.62, .32, .21) if not self.look.mini else (.85, .45, .30))

    def block(self, lo, hi, mat, tint=(1, 1, 1), skip=""):
        """Box in the axes of the model. Skip: f is the street side."""
        self.box((lo[0], -hi[1], lo[2]), (hi[0], -lo[1], hi[2]), mat, tint, skip)

    def base(self, x0, x1, y0, y1, mat="stone", tint=(1, 1, 1), out=.06):
        """Foot of the walls. It goes on far below the ground, so nothing floats on a slope."""
        self.block((x0 - out, y0 - out, -BASE_DEPTH), (x1 + out, y1 + out, .32), mat, tint, "d")

    def step(self, x, y, w, out=.9):
        if self.detail < 2: self.block((x - w / 2, y - out, -BASE_DEPTH), (x + w / 2, y, .14), "stone", (.95, .95, .95), "db")

    # ---- Result. ----

    def triangles(self):
        return sum(len(f) - 2 for f in self.f)

    def to_object(self, name, materials=None):
        me = bpy.data.meshes.new(name)
        me.from_pydata([tuple(p) for p in self.v], [], self.f)
        me.uv_layers.new(name="UVMap").data.foreach_set("uv", np.array(self.uv, np.float32).ravel())
        me.attributes.new("Col", "FLOAT_COLOR", "POINT").data.foreach_set("color", np.array(self.col, np.float32).ravel())
        me.color_attributes.active_color = me.color_attributes["Col"]
        for n in self.names: me.materials.append(materials[n] if materials else bpy.data.materials.get(n) or bpy.data.materials.new(n))
        me.polygons.foreach_set("material_index", self.mat)
        if any(n is not None for n in self.nrm):
            flat = [f.normal.copy() for f in me.polygons]
            normals = []
            for i, f in enumerate(self.f):
                for k in f: normals.append(tuple(self.nrm[k] if self.nrm[k] is not None else flat[i]))
            me.polygons.foreach_set("use_smooth", [True] * len(self.f))
            me.normals_split_custom_set(normals)
        me.update()
        return bpy.data.objects.new(name, me)


def pipe_back(mesh):
    """Pipes stand against the wall, behind the gutter."""
    return -mesh.look.eaves + .02

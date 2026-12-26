# This file is part of Riverfold, a game derived from OpenTTD. Licence: GNU GPL version 2, see COPYING.md.
"""Rules that put a small house together from parts, with its garden.

The same seed and the same place always give the same house. `Place` tells what is around it:
the ground, the neighbours and the distance to the pavement. Nothing here is known to the simulation.
"""
import math
import random

from mathutils import Vector as V

from kit import UP

X, Y = V((1, 0, 0)), V((0, 1, 0))


class Place:
    def __init__(self, ground=None, left=False, right=False, half=(6.0, 5.0), front=0.0):
        self.ground = ground or (lambda x, y: 0.0)  # Height of the ground, with the floor of the house at 0.
        self.left, self.right = left, right         # A neighbour close by: no windows there.
        self.half = half                            # Half the size of the plot, from the table HOUSES.
        self.front = front                          # Metres from the plot to the pavement.


SCHEMES = [  # Walls below, walls above, timber frame.
    ("stone", "plaster", True), ("plaster", "plaster", True), ("brick_red", "plaster", True), ("stone", "stone", False),
    ("brick_red", "brick_red", False), ("plaster", "plaster", False), ("brick_buff", "boards", False), ("stone", "boards", False), ("brick_buff", "brick_buff", False)]


def cottage(m, seed, place=None):
    place = place or Place()
    r, L, d0 = random.Random(seed), m.look, m.detail == 0
    hx, hy = place.half
    low, high, timber = SCHEMES[r.randrange(len(SCHEMES))]
    plaster, paint = r.choice(L.plasters + [L.white]), r.choice(L.paints)
    wood = r.choice(L.timbers)
    tint = {"plaster": plaster, "boards": r.choice(L.paints)}
    of = lambda mat: tint.get(mat, (1, 1, 1))
    roof, pitch = r.choice(["clay", "clay", "slate"]), r.uniform(42, 53)
    verge = r.choice([L.white, wood, paint])
    m.shutters = r.choice(L.paints) if r.random() < .55 else None
    m.flowers = r.choice([0, .25, .5, .8])
    if m.shutters and m.flowers > .5: m.flowers = .4

    # Plan: a main house, and maybe a wing at the street and a low part beside it.
    wing = r.choice(["none", "left", "right", "right", "left"])
    annex = r.choice([0, 0, 2.3, 2.8])
    width = r.uniform(6.8, 7.8) if annex else r.uniform(7.6, 9.4)
    side = r.choice([-1, 1])  # Side of the low part.
    x0 = -(width + annex) / 2 + (annex if side < 0 else 0)
    x1 = x0 + width
    y1 = hy - .7
    y0 = y1 - r.uniform(5.4, 6.2)
    one = 2.65
    h = r.uniform(4.75, 5.3)
    jetty = .24 if timber and r.random() < .7 else 0.0
    frame = {"frame": L.white if r.random() < .6 else paint}
    styles = [{"bars": (2, 2)}, {"bars": (2, 3)}, {"bars": (3, 2)}, {"bars": (2, 2), "arch": .28}, {"bars": (2, 3), "arch": .5}]
    below, above = r.choice(styles), r.choice(styles[:4])
    if timber: above = r.choice(styles[:3])
    trim = L.stone if low in ("stone", "brick_red") else L.white
    if timber: above = {**above, "head": False, "sill": True}

    bays = 3 if width < 8.4 else 4
    step = width / bays
    door = r.randrange(bays)
    wx = None
    if wing != "none":
        ww = step * (1.45 if bays == 3 else 1.75)
        wx = (x0, x0 + ww) if wing == "left" else (x1 - ww, x1)
        free = [i for i in range(bays) if not wx[0] - .5 < x0 + step * (i + .5) < wx[1] + .5]
        door = r.choice(free or [bays - 1 if wing == "left" else 0])
    covered = lambda i: wx and wx[0] - .4 < x0 + step * (i + .5) < wx[1] + .4

    def window(c, z, up, w=None):
        w = w or r.choice([.95, 1.1, 1.1, 1.3])
        tall = r.uniform(1.15, 1.3) if up else r.uniform(1.25, 1.4)
        return (c - w / 2, z, w, tall, "window", {**(above if up else below), **frame, "trim": trim})

    def side_windows(length, up, blocked, skip=None):
        if blocked: return []
        n = r.choice([1, 2, 2])
        return [window(length * (i + .5) / n, 3.35 if up else .95, up) for i in range(n) if skip is None or not skip[0] < length * (i + .5) / n < skip[1]]

    paint_door = r.choice(L.doors + L.paints[:5])
    front0, front1 = [], []
    for i in range(bays):
        c = step * (i + .5)
        if i == door: front0.append((c - .52, .16, 1.04, 2.2 if r.random() < .5 else 2.32, "door", {"door": paint_door, "frame": frame["frame"], "trim": trim}))
        elif not covered(i): front0.append(window(c, .92, False))
        if not covered(i) and r.random() < .92: front1.append(window(c, 3.35, True))
    back0 = [window(step * (i + .5), .92, False) for i in range(bays) if r.random() < .8]
    back1 = [window(step * (i + .5), 3.35, True) for i in range(bays) if r.random() < .8]
    depth = y1 - y0
    left_low = annex and side < 0
    right_low = annex and side > 0

    def floor(z0, z1, mat, j, lists):
        a, b, c, d = x0 - j, x1 + j, y0 - j, y1
        move = lambda q: [(w[0] + j, *w[1:]) for w in q]
        for o, u, long, q in (((a, c, 0), X, b - a, move(lists[0])), ((b, c, 0), Y, d - c, move(lists[1])), ((b, d, 0), -X, b - a, move(lists[2])), ((a, d, 0), -Y, d - c, lists[3])):
            m.wall(o, u, long, z0, z1, mat, of(mat), q)
            if timber and z0 > 0: timbers(m, r, V(o), u, long, z0, z1, q, wood)
    floor(0, one, low, 0, (front0, side_windows(depth, False, place.right or right_low), back0, side_windows(depth, False, place.left or left_low)))
    floor(one, h, high, jetty, (front1, side_windows(depth, True, place.right), back1, side_windows(depth, True, place.left)))
    if jetty:
        m.poly([(x0 - jetty, y1, one), (x1 + jetty, y1, one), (x1 + jetty, y0 - jetty, one), (x0 - jetty, y0 - jetty, one)], "boards", wood)
        if d0:
            for i in range(int(width / .55)): m.block((x0 + .1 + i * .55, y0 - jetty - .05, one - .16), (x0 + .24 + i * .55, y0, one), "paint", wood, "bt")
    elif d0 and low != high or r.random() < .3:
        m.block((x0 - .05, y0 - .05, one - .06), (x1 + .05, y1 + .05, one + .10), "paint" if high == "boards" else "plaster", trim)

    rx0, rx1, ry0 = x0 - jetty, x1 + jetty, y0 - jetty
    top = m.gable(rx0, rx1, ry0, y1, h, pitch, high, roof, of(high), verge=verge, over=None)
    foot(m, place, x0, x1, y0, y1)
    walls = [(V((x0, y0, 0)), X, width, h, front0 + front1)]

    # Wing with a gable at the street.
    if wx:
        a, b = wx
        g, hw = y0 - r.uniform(.7, 1.5), h - r.choice([0, 0, .5])
        c = (b - a) / 2
        big = r.choice([1.5, 1.8, 2.0])
        q0 = [(c - big / 2, .85, big, 1.45, "window", {**below, **frame, "bars": (3, 2), "trim": trim, "arch": 0, "shutters": None})]
        q1 = [window(c, 3.3, True, 1.25)]
        q1[0][5]["arch"] = 0 if timber else q1[0][5].get("arch", 0)
        m.wall((a, g, 0), X, b - a, 0, one, low, of(low), q0), m.wall((a, g, 0), X, b - a, one, hw, high, of(high), q1)
        for o, u in ((V((b, g, 0)), Y), (V((a, y0, 0)), -Y)):
            m.wall(o, u, y0 - g, 0, one, low, of(low)), m.wall(o, u, y0 - g, one, hw, high, of(high))
        if timber: timbers(m, r, V((a, g, 0)), X, b - a, one, hw, q1, wood)
        foot(m, place, a, b, g, y0)
        t = m.gable(a, b, g, y0 + depth / 2 - .1, hw, pitch, high, roof, of(high), along="y", ends=(True, False), verge=verge)
        crown(m, r, V((a, g, 0)), X, b - a, hw, t, timber, wood, frame["frame"], verge)
        walls.append((V((a, g, 0)), X, b - a, hw, q0 + q1))
    elif r.random() < .75 and m.detail < 2:  # Windows in the roof instead.
        n = r.choice([1, 2, 2, 3])
        for i in range(n):
            c = rx0 + (rx1 - rx0) * (i + .5) / n
            y, z = ry0 + .95, h + .95 * math.tan(math.radians(pitch))
            mat = r.choice(["paint", "plaster"])
            m.wall((c - .6, y, 0), X, 1.2, z - .15, z + 1.05, mat, L.white, [(.17, z + .05, .86, .9, "window", {**frame, "sill": False, "head": False, "deep": .06, "dress": False})])
            for s in (-1, 1):
                q = [(c + s * .6, y, z - .15), (c + s * .6, y + 1.6, z - .15), (c + s * .6, y + 1.6, z + 1.05), (c + s * .6, y, z + 1.05)]
                m.poly(q[::s], "boards", L.white)
            m.gable(c - .6, c + .6, y, y + 2.2, z + 1.05, 45, mat, roof, L.white, along="y", ends=(True, False), over=.14, verge=verge)
    for s, blocked in ((1, place.right), (-1, place.left)):
        o = V((rx1, ry0, 0)) if s > 0 else V((rx0, y1, 0))
        if not blocked: crown(m, r, o, Y * s, y1 - ry0, h, top, timber, wood, frame["frame"], verge, finial=not wx)

    # Low part beside the house.
    if annex:
        a, b = (x1, x1 + annex) if side > 0 else (x0 - annex, x0)
        c, d, tall = y0 + r.uniform(.5, 1.2), y1 - r.uniform(0, .8), 2.35
        mat = r.choice([low, "boards", "stone"])
        f = r.choice([[(annex / 2 - .85, .1, 1.7, 2.05, "door", {"door": r.choice([wood, paint])})], [window(annex / 2, .95, False)]])
        rise = 1.35
        m.wall((a, c, 0), X, annex, 0, tall, mat, of(mat), f)
        m.wall((b, d, 0), -X, annex, 0, tall, mat, of(mat), [window(annex / 2, .95, False)])
        o, u = ((b, c, 0), Y) if side > 0 else ((a, d, 0), -Y)
        m.wall(o, u, d - c, 0, tall, mat, of(mat), [] if (place.right if side > 0 else place.left) else [window((d - c) / 2, .95, False)])
        inner, outer = (a, b) if side > 0 else (b, a)
        for y, s in ((c, 1), (d, -1)): m.poly([(outer, y, tall), (inner, y, tall + rise), (inner, y, tall)][::-s * side], mat, of(mat))
        e, k = .3, L.roof
        q = [(outer + e * side, c - e, tall - .17 + k), (outer + e * side, d + e, tall - .17 + k), (inner, d + e, tall + rise + k), (inner, c - e, tall + rise + k)]
        m.slab(q if side > 0 else [q[1], q[0], q[3], q[2]], k, roof, verge)
        foot(m, place, a, b, c, d)

    # Chimneys.
    brick = "stone" if low == "stone" else "brick_red"
    for s in r.choice([[1], [-1], [1, -1]]):
        c = (rx1 - .75) if s > 0 else (rx0 + .75)
        m.chimney(c, (ry0 + y1) / 2 + r.choice([-.3, .5]), h + 1, top + r.uniform(.8, 1.4), brick, .62, r.choice([.7, 1.0]), r.choice([1, 2, 2]))
    if m.detail == 0 and r.random() < .35: weather_vane(m, V((rx0 + (rx1 - rx0) * r.uniform(.35, .6), (ry0 + y1) / 2, top + L.roof)), r)
    low_edge = h - L.eaves * math.tan(math.radians(pitch)) + L.roof * .8
    ga, gb = rx0 - .1 if wing != "left" else wx[1] + .5, rx1 + .1 if wing != "right" else wx[0] - .5
    m.gutter((ga, ry0 - L.eaves, low_edge), (gb, ry0 - L.eaves, low_edge), -Y)

    # Door: roof, lamp, steps.
    c = x0 + step * (door + .5)
    porch = r.choice(["hood", "gable", "gable", "none"])
    if m.detail < 2 and porch != "none":
        p, z = (.75, 2.62) if porch == "hood" else (1.15, 2.5)
        if porch == "hood": m.slab([(c - .85, y0 - p, z), (c + .85, y0 - p, z), (c + .85, y0, z + .42), (c - .85, y0, z + .42)], .09, roof, verge)
        else: m.gable(c - .8, c + .8, y0 - p, y0, z, 46, "boards", roof, L.white if verge != L.white else paint, along="y", ends=(True, False), over=.16, verge=verge)
        for s in (-.68, .68):
            if porch == "gable": m.beam((c + s, y0 - p + .1, .1), (c + s, y0 - p + .1, z), .12, .12, "paint", verge)
            else: m.beam((c + s, y0 - .02, 2.05), (c + s, y0 - p + .12, z), .08, .08, "paint", verge)
    if d0:
        s = c + (.85 if r.random() < .5 else -.85)
        m.block((s - .02, y0 - .2, 2.02), (s + .02, y0, 2.06), "paint", L.dark)
        m.cylinder((s, y0 - .2, 1.72), (s, y0 - .2, 1.98), .07, .10, 6, "paint", (1, .90, .62)), m.cylinder((s, y0 - .2, 1.98), (s, y0 - .2, 2.12), .13, .02, 6, "paint", L.dark)
    deep = 1.35 if porch == "gable" else .7
    end = steps(m, place, c, y0, 1.5 if porch == "gable" else 1.3, deep)

    garden(m, r, place, c, end, (x0 - (annex if side < 0 else 0), x1 + (annex if side > 0 else 0)), y0, y1, paint, wood)
    if r.random() < .6 and m.detail < 2:  # A climbing plant avoids doors and windows.
        o, u, long, tall, q = r.choice(walls)
        climber(m, r, o, u, long, tall, [*q], place)


def foot(m, place, x0, x1, y0, y1, out=.09):
    """Stone foot that goes down to the lowest ground under the house. On a slope it gets a cellar window."""
    corners = [place.ground(x, y) for x in (x0, x1) for y in (y0, y1)]
    m.block((x0 - out, y0 - out, min(corners) - .6), (x1 + out, y1 + out, .30), "stone", (1, 1, 1), "d")
    if m.detail == 0:
        m.block((x0 - out - .05, y0 - out - .05, .22), (x1 + out + .05, y1 + out + .05, .32), "plaster", m.look.stone, "")
        for x, u, y in ((x0 - out, -Y, y1), (x1 + out, Y, y0)):
            g = place.ground(x, (y0 + y1) / 2)
            if g < -1.7:
                o = V((x, y, 0))
                for i in (.3, .7): attic(m, o, u, (y1 - y0) * i, -1.0, .7, .5, m.look.white, False)


def attic(m, o, u, x, z, w, h, frame, rounded):
    """Small window on a wall without a hole for it. x and z are its middle."""
    n = u.cross(UP)
    p = lambda a, b, d: o + u * (x + a) + UP * (z + b) + n * d
    k = 12 if rounded else 4
    pts = [(math.cos(2 * math.pi * (i + .5) / k), math.sin(2 * math.pi * (i + .5) / k)) for i in range(k)]
    s = 1 if rounded else 1.4142
    out, inn = [(a * s * (w / 2 + .09), b * s * (h / 2 + .09)) for a, b in pts], [(a * s * w / 2, b * s * h / 2) for a, b in pts]
    for i in range(k):
        j = (i + 1) % k
        m.poly([p(*out[i], .07), p(*out[j], .07), p(*inn[j], .07), p(*inn[i], .07)], "paint", frame)
        m.poly([p(*out[i], 0), p(*out[j], 0), p(*out[j], .07), p(*out[i], .07)], "paint", frame)
    m.poly([p(a, b, .03) for a, b in inn], "window", uv=[(.03 + .19 * (a / w + .5), .53 + .19 * (b / h + .5)) for a, b in inn])
    b = m.look.bar
    m.box((x - b / 2, .03, z - h / 2), (x + b / 2, .05, z + h / 2), "paint", frame, "b", o, u, n)
    m.box((x - w / 2, .03, z - b / 2), (x + w / 2, .05, z + b / 2), "paint", frame, "b", o, u, n)


def crown(m, r, o, u, width, eaves, top, timber, wood, frame, verge, finial=True):
    """Something nice in the triangle under the roof."""
    if m.detail == 2: return
    n, c = u.cross(UP), width / 2
    kind = r.choice(["round", "window", "beams", "beams", "doves"])
    if width < 4.6 and kind == "window": kind = "round"
    rise = top - eaves
    if m.detail == 0:
        if timber or kind == "beams":
            p = lambda x, z: o + u * x + UP * z + n * .03
            m.box((0, 0, eaves - .1), (width, .06, eaves + .1), "paint", wood, "b", o, u, n)
            z = eaves + rise * .48
            half = c * (1 - .48)
            m.box((c - half, 0, z - .08), (c + half, .05, z + .08), "paint", wood, "b", o, u, n)
            for s in (-1, 1): m.beam(p(c + s * c * .55, eaves), p(c + s * .12, z), .07, .14, "paint", wood)
            if kind == "beams": m.box((c - .08, 0, z), (c + .08, .05, top - .15), "paint", wood, "b", o, u, n)
        if finial:
            e = o + u * c + n * (.22 * m.look.trim) + UP * (top + .1)
            m.cylinder(e - UP * .6, e + UP * .65, .05, .035, 6, "paint", verge), m.cylinder(e + UP * .6, e + UP * .85, .10, .01, 6, "paint", verge)
    z = eaves + rise * (.27 if width > 4.6 else .24)
    if kind == "round": attic(m, o, u, c, z, .72, .72, frame, True)
    elif kind == "window": attic(m, o, u, c, z + .1, .9, 1.05, frame, False)
    elif kind == "doves" and m.detail == 0:
        for i in range(3): m.box((c - .42 + i * .32, 0, z), (c - .22 + i * .32, .03, z + .28), "paint", (.05, .05, .06), "b", o, u, n)
        m.box((c - .55, 0, z - .1), (c + .55, .22, z - .03), "paint", verge, "b", o, u, n)


def timbers(m, r, o, u, width, z0, z1, openings, wood):
    """Frame of beams that leaves the windows free."""
    if m.detail == 2: return
    n, t, e = u.cross(UP), .16, .035
    bar = lambda x, z, xx, zz: m.box((x, 0, z), (xx, e, zz), "paint", wood, "b", o, u, n)
    bar(0, z0, width, z0 + .18), bar(0, z1 - .2, width, z1)
    posts = {0.0, width - t}
    for w in openings: posts |= {w[0] - t, w[0] + w[2]}
    line = sorted(posts)
    for a, b in zip(line, line[1:]):
        inside = any(w[0] - .01 <= a + t <= w[0] + .01 for w in openings)
        gap = b - a - t
        if inside or gap < .9: continue
        if gap > 1.9: posts.add(a + (gap + t) / 2)
    line = sorted(p for p in posts if -.01 <= p <= width - t + .01)
    for a in line: bar(a, z0 + .18, a + t, z1 - .2)
    if m.detail: return
    style = r.choice(["brace", "cross", "ladder"])
    for a, b in zip(line, line[1:]):
        x, xx = a + t, b
        hole = next((w for w in openings if w[0] < (x + xx) / 2 < w[0] + w[2]), None)
        if hole:
            bar(x, hole[1] - .15, xx, hole[1] - .02), bar(x, hole[1] + hole[3] + .02, xx, hole[1] + hole[3] + .15); continue
        if xx - x < .35: continue
        p = lambda q, z: o + u * q + UP * z + n * .012
        zs, ze = z0 + .18, z1 - .2
        if style == "ladder": bar(x, (zs + ze) / 2 - .07, xx, (zs + ze) / 2 + .07)
        else:
            m.beam(p(x, zs), p(xx, ze), .045, .13, "paint", wood)
            if style == "cross": m.beam(p(xx, zs), p(x, ze), .045, .13, "paint", wood)


def steps(m, place, c, y, w, landing):
    """Steps from the door to the ground, as many as the slope needs. Returns where they end."""
    out = y - landing
    g = place.ground(c, out)
    m.block((c - w / 2, out, min(g, 0) - .7), (c + w / 2, y, .14), "paving", (1, 1, 1), "db")
    n = max(0, min(16, math.ceil((.14 - g) / .18) - 1))
    if m.detail == 2: return out
    for i in range(n):
        z = .14 - .18 * (i + 1)
        out -= .28
        m.block((c - w / 2, out, z - 1.2), (c + w / 2, out + .28, z), "paving", (1, 1, 1), "db")
    if n > 3 and m.detail == 0:  # Long steps get a rail.
        for s in (-1, 1):
            q = c + s * (w / 2 - .06)
            a, b = V((q, y - landing, .14)), V((q, out + .14, .14 - .18 * n))
            for e in (a, b): m.beam(e, e + UP * .95, .05, .05, "paint", m.look.dark)
            m.beam(a + UP * .95, b + UP * .95, .06, .06, "paint", m.look.dark), m.beam(a + UP * .5, b + UP * .5, .035, .035, "paint", m.look.dark)
    return out


def climber(m, r, o, u, width, tall, openings, place):
    """Plant that grows up a wall and around its windows."""
    n = u.cross(UP)
    colour = r.choice(m.look.blossoms) if r.random() < .55 else None
    x0 = r.choice([.25, width - .25])
    step = .3 if m.detail == 0 else .6
    free = lambda x, z: 0 < x < width and z < tall - .1 and not any(w[0] - .22 < x < w[0] + w[2] + .22 and w[1] - .3 < z < w[1] + w[3] + .22 for w in openings)
    for _ in range(r.randrange(7, 12)):
        x, z, angle = x0 + r.uniform(-.25, .25), max(-1.5, place.ground(*(o + u * x0).to_2d())) , r.uniform(1.1, 2.0)
        for _ in range(int(r.uniform(3.5, 7.5) / step)):
            angle = min(2.9, max(.25, angle + r.gauss(0, .3)))
            nx, nz = x + math.cos(angle) * step, z + math.sin(angle) * step
            if not free(nx, nz):
                angle = math.pi - angle; continue
            x, z = nx, nz
            at = o + u * x + UP * z + n * r.uniform(.04, .14)
            m.leaf(at, (n + UP * .25).normalized(), step * r.uniform(.75, 1.15), (.80, .92, .78), .3)
            if colour and m.detail == 0 and z > .8 and r.random() < .5:
                for _ in range(2): m.flower(at + n * .1 + u * r.uniform(-.2, .2) + UP * r.uniform(-.2, .2), (n + UP * .4).normalized(), r.uniform(.05, .085), colour)


def weather_vane(m, at, r):
    """A small train that turns with the wind."""
    c = m.look.dark
    m.cylinder(at - UP * .2, at + UP * 1.2, .03, .02, 6, "paint", c)
    a = r.uniform(0, 3)
    u, n = V((math.cos(a), math.sin(a), 0)), V((-math.sin(a), math.cos(a), 0))
    o = at + UP * 1.2
    b = lambda x, z, xx, zz: m.box((x, -.015, z), (xx, .015, zz), "paint", c, "", o, u, u.cross(UP))
    b(-.45, 0, .45, .06), b(-.42, .12, -.12, .48), b(-.48, .48, -.06, .53), b(-.12, .12, .36, .34), b(.2, .34, .28, .52)
    for x in (-.3, -.02, .24): m.cylinder(o + u * x + UP * .06 - n * .02, o + u * x + UP * .06 + n * .02, .09, .09, 8, "paint", c)


# ---- Garden. ----

def garden(m, r, place, door, path_from, house, y0, y1, paint, wood):
    hx, hy = place.half
    g = place.ground
    front = -hy - place.front + .15
    at = lambda x, y, z=0.0: V((x, y, g(x, y) + z))
    side_y = y0 + 1.2
    if m.detail == 2: return
    # Path of flat stones from the steps to the gate.
    y = path_from - .3
    while y > front - .1 and m.detail == 0:
        w, x, turn = r.uniform(.42, .6), door + r.uniform(-.1, .1), r.uniform(-.3, .3)
        pts = [(x + w * math.cos(k * math.pi / 3 + turn) * r.uniform(.85, 1.1), y + .27 * math.sin(k * math.pi / 3 + turn) * r.uniform(.9, 1.1)) for k in range(6)]
        m.poly([at(*q, .05) for q in pts], "paving")
        for a, b in zip(pts, pts[1:] + pts[:1]): m.poly([at(*b, .05), at(*a, .05), at(*a, -.1), at(*b, -.1)][::-1], "paving", (.7, .7, .7))
        y -= .62
    kind = r.choice(["picket", "picket", "wall", "hedge", "rail"])
    gate = .62
    white = r.choice([m.look.white, m.look.white, paint, wood])
    runs = [((-hx + .1, front), (door - gate, front)), ((door + gate, front), (hx - .1, front)), ((-hx + .1, side_y), (-hx + .1, front)), ((hx - .1, front), (hx - .1, side_y))]
    if place.left: runs.pop(2)
    for a, b in runs: boundary(m, r, kind, a, b, g, white)
    # Gate where the path meets it, sometimes under an arch with roses.
    for s in (-1, 1):
        p = at(door + s * gate, front)
        if kind in ("wall", "hedge"):
            mat = "stone" if kind == "wall" else "brick_red"
            m.block((p.x - .19, front - .19, p.z - .6), (p.x + .19, front + .19, p.z + 1.25), mat, skip="d"), m.block((p.x - .24, front - .24, p.z + 1.25), (p.x + .24, front + .24, p.z + 1.35), "plaster", m.look.stone)
        else: m.beam(p - UP * .4, p + UP * 1.25, .13, .13, "paint", white)
    if m.detail == 0:
        o, turn = at(door - gate + .1, front, .12), r.uniform(.2, 1.2)
        u = V((math.cos(turn), math.sin(turn), 0))
        for i in range(6): m.beam(o + u * (.1 + i * .17), o + u * (.1 + i * .17) + UP * (.78 + .1 * math.sin(i * .63)), .09, .03, "paint", white, up=u.cross(UP))
        for z in (.18, .62): m.beam(o + UP * z, o + u * 1.02 + UP * z, .03, .07, "paint", white)
    if r.random() < .45:
        colour, n = r.choice(m.look.blossoms), 9
        z0 = at(door, front).z
        for i in range(n):
            t0, t1 = math.pi * i / n, math.pi * (i + 1) / n
            p, q = (V((door - .72 * math.cos(t), front + .05, z0 + 1.55 + .85 * math.sin(t))) for t in (t0, t1))
            if m.detail == 0:
                m.beam(p, q, .3, .05, "paint", white)
            for _ in range(3 if m.detail == 0 else 1): m.leaf((p + q) / 2 + V((0, r.uniform(-.15, .15), .05)), (V((-math.cos(t0), -.6, math.sin(t0) + .2))).normalized(), .3, (.85, .95, .8))
            for _ in range(4 if m.detail == 0 else 0): m.flower((p + q) / 2 + V((r.uniform(-.2, .2), r.uniform(-.35, -.1), r.uniform(-.1, .25))), V((0, -1, .5)).normalized(), .08, colour)
        for s in (-1, 1): m.beam(at(door + s * .72, front + .05), V((door + s * .72, front + .05, z0 + 1.6)), .3, .05, "paint", white)
    if m.detail: return

    # Flower beds along the wall, bushes, and one or two things that people left outside.
    a, b = house
    for _ in range(r.randrange(5, 12)):
        x = r.uniform(a + .3, b - .3)
        if abs(x - door) < 1.3: continue
        y, colour, s = y0 - r.uniform(.3, .6), r.choice(m.look.blossoms), r.uniform(.22, .42)
        for _ in range(3): m.leaf(at(x + r.uniform(-.2, .2), y + r.uniform(-.15, .15), s * .7), V((0, -.5, 1)).normalized(), s, (.85, .95, .85))
        for _ in range(7): m.flower(at(x + r.uniform(-.35, .35), y - r.uniform(-.1, .3), s * r.uniform(1.0, 1.9)), V((r.uniform(-.4, .4), -.5, 1)).normalized(), r.uniform(.05, .08), colour)
    spots = [(-hx + 1.0, front + 1.0), (hx - 1.0, front + 1.0), (-hx + 1.0, y0 - 1.3), (hx - 1.0, y0 - 1.3)]
    spots = [s for s in spots if abs(s[0] - door) > 1.3]
    r.shuffle(spots)
    things = [bush, bush, barrel, pots, wood_pile, seat, vegetables, bird_house, beehive, laundry]
    for s, f in zip(spots, r.sample(things, 4)):
        if f is laundry and abs(s[0] - door) < 3: f = bush
        f(m, r, at(*s), g)


def boundary(m, r, kind, a, b, ground, colour):
    a, b = V((*a, 0)), V((*b, 0))
    long = (b - a).length
    if long < .3: return
    u = (b - a) / long
    at = lambda s, z=0.0: V((*(a + u * s).to_2d(), ground(*(a + u * s).to_2d()) + z))
    n = max(1, round(long / 1.6))
    d0 = m.detail == 0
    for i in range(n):
        s, t = long * i / n, long * (i + 1) / n
        if kind in ("wall", "hedge"):
            wide, tall = (.26, .72) if kind == "wall" else (.6, 1.0)
            mat, tint = ("stone", (1, 1, 1)) if kind == "wall" else ("foliage", (.95, 1, .9))
            m.beam(at(s, tall / 2 - .25), at(t, tall / 2 - .25), wide, tall + .5, mat, tint)
            if kind == "wall": m.beam(at(s, tall + .04), at(t, tall + .04), wide + .1, .09, "plaster", m.look.stone)
            elif d0:
                side = u.cross(UP)
                for _ in range(16):
                    q, k = r.uniform(s, t), r.choice([-1, 1, 0])
                    m.leaf(at(q, r.uniform(.15, .95) if k else 1.02) + side * (k * .3), (side * k + UP * .35).normalized(), .33, (.82, .92, .8))
            continue
        for q in (s, t):  # Runs that meet share a post.
            spot = tuple(round(k, 2) for k in at(q))
            if spot in m.posts: continue
            m.posts.add(spot)
            m.beam(at(q, -.3), at(q, 1.0), .10, .10, "paint", colour)
        for z in ((.28, .72) if kind == "picket" else (.35, .75)): m.beam(at(s, z), at(t, z), .035, .08, "paint", colour)
        if kind == "picket" and d0:
            for k in range(8):
                p = at(s + (t - s) * (k + .5) / 8, .10) + u.cross(UP) * .03
                w = u * .045
                pts = [p - w, p + w, p + w + UP * .75, p + UP * .86, p - w + UP * .75]
                m.poly(pts, "paint", colour), m.poly([q - u.cross(UP) * .02 for q in pts[::-1]], "paint", colour)


def bush(m, r, at, g):
    for _ in range(26):
        d = V((r.gauss(0, 1), r.gauss(0, 1), abs(r.gauss(0, 1)))).normalized()
        m.leaf(at + V((d.x * .55, d.y * .55, d.z * .8 + .1)), d, .38, (.85, .95, .8))
    c = r.choice(m.look.blossoms)
    for _ in range(14):
        d = V((r.gauss(0, 1), r.gauss(0, 1), abs(r.gauss(0, 1)))).normalized()
        m.flower(at + V((d.x * .75, d.y * .75, d.z * 1.0 + .15)), d, .08, c)


def barrel(m, r, at, g):
    w = r.choice(m.look.timbers)
    m.cylinder(at - UP * .2, at + UP * .45, .27, .36, 10, "paint", w, False), m.cylinder(at + UP * .45, at + UP * .9, .36, .28, 10, "paint", w)
    for z in (.18, .68): m.cylinder(at + UP * z, at + UP * (z + .06), .35, .355, 10, "paint", m.look.dark, False)


def pots(m, r, at, g):
    clay = (.85, .45, .30) if m.look.mini else (.45, .20, .12)
    for i in range(3):
        p = at + V((i * .5 - .5, r.uniform(-.2, .2), 0))
        s = r.uniform(.7, 1.1)
        m.cylinder(p - UP * .1, p + UP * .32 * s, .12 * s, .19 * s, 8, "paint", clay)
        c = r.choice(m.look.blossoms)
        for _ in range(3): m.leaf(p + UP * (.42 * s), UP, .24 * s)
        for _ in range(6): m.flower(p + V((r.uniform(-.18, .18), r.uniform(-.18, .18), r.uniform(.45, .75) * s)), V((r.uniform(-.5, .5), -.5, 1)).normalized(), .06, c)


def wood_pile(m, r, at, g):
    cut = (.90, .72, .50) if m.look.mini else (.50, .36, .20)
    for row in range(4):
        for i in range(6 - row):
            p = at + V((-.55 + i * .22 + row * .11, 0, .1 + row * .19))
            m.cylinder(p + Y * .35, p - Y * .35, .11, .11, 6, "bark", cap=False)
            m.poly([p - Y * .35 + X * (.11 * math.cos(-k * math.pi / 3)) + UP * (-.11 * math.sin(-k * math.pi / 3)) for k in range(6)], "paint", cut)


def seat(m, r, at, g):
    c = r.choice(m.look.paints)
    for y in (-.18, .02): m.block((at.x - .7, at.y + y, at.z + .42), (at.x + .7, at.y + y + .17, at.z + .47), "paint", c)
    for z in (.62, .80): m.block((at.x - .7, at.y + .24, at.z + z), (at.x + .7, at.y + .28, at.z + z + .12), "paint", c)
    for x in (-.6, .6): m.block((at.x + x - .04, at.y - .16, at.z - .2), (at.x + x + .04, at.y + .24, at.z + .42), "paint", c), m.block((at.x + x - .04, at.y + .24, at.z), (at.x + x + .04, at.y + .29, at.z + .95), "paint", c)


def vegetables(m, r, at, g):
    soil = (.42, .30, .22) if m.look.mini else (.11, .075, .05)
    m.block((at.x - .85, at.y - .6, at.z - .3), (at.x + .85, at.y + .6, at.z + .10), "plaster", soil, "d")
    for y in (-.38, 0, .38):
        c = r.choice([(1.0, .95, .8), (.8, 1, .7), (.95, .85, .7)])
        for i in range(5): m.leaf(at + V((-.65 + i * .32, y, .22)), UP, .17, c, .5)


def bird_house(m, r, at, g):
    c = r.choice(m.look.paints)
    m.beam(at - UP * .3, at + UP * 1.9, .08, .08, "paint", r.choice(m.look.timbers))
    m.block((at.x - .2, at.y - .18, at.z + 1.9), (at.x + .2, at.y + .18, at.z + 2.2), "paint", c)
    m.gable(at.x - .2, at.x + .2, at.y - .18, at.y + .18, at.z + 2.2, 45, "paint", "slate", c, along="y", over=.07)
    m.cylinder((at.x, at.y - .17, at.z + 2.1), (at.x, at.y - .19, at.z + 2.1), .06, .06, 8, "paint", (.03, .03, .03))


def beehive(m, r, at, g):
    c = r.choice([m.look.white, *m.look.paints[:3]])
    for i in range(3): m.block((at.x - .25 + i * .015, at.y - .25 + i * .015, at.z + .25 + i * .24), (at.x + .25 - i * .015, at.y + .25 - i * .015, at.z + .47 + i * .24), "paint", c)
    m.block((at.x - .3, at.y - .3, at.z + .97), (at.x + .3, at.y + .3, at.z + 1.05), "paint", m.look.dark)
    for x in (-.2, .2): m.block((at.x + x - .04, at.y - .2, at.z - .2), (at.x + x + .04, at.y + .2, at.z + .25), "paint", r.choice(m.look.timbers))


def laundry(m, r, at, g):
    x = .9 if at.x < 0 else -.9
    a, b = V(at), V((at.x + x * 1.4, at.y, g(at.x + x * 1.4, at.y)))
    for p in (a, b): m.beam(p - UP * .3, p + UP * 1.75, .06, .06, "paint", r.choice(m.look.timbers))
    u = (b - a).normalized() if b.x > a.x else (a - b).normalized()
    s = a if b.x > a.x else b
    m.beam(a + UP * 1.68, b + UP * 1.68, .015, .015, "paint", m.look.white)
    t = .1
    while t < 1.0:
        w, h = r.uniform(.22, .4), r.uniform(.45, .8)
        c = r.choice(m.look.paints + [m.look.white] * 3)
        q = [s + u * t + UP * (1.68 - h), s + u * (t + w) + UP * (1.68 - h) - Y * .06, s + u * (t + w) + UP * 1.68, s + u * t + UP * 1.68]
        m.poly(q, "plaster", c), m.poly([p + Y * .01 for p in q[::-1]], "plaster", c)
        t += w + .06

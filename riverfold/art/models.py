# This file is part of Riverfold, a game derived from OpenTTD. Licence: GNU GPL version 2, see COPYING.md.
"""The models. Names of houses, and their sizes, are those of the table HOUSES in src/sim/town.cpp."""
import math
import random

from mathutils import Vector as V

from kit import BASE_DEPTH, UP

X, Y = V((1, 0, 0)), V((0, 1, 0))


def body(m, x0, x1, y0, y1, z0, z1, mat, tint=(1, 1, 1), front=(), right=(), back=(), left=(), trim=None):
    """Four walls. The openings of each are measured from its left end, seen from outside."""
    m.wall((x0, y0, 0), X, x1 - x0, z0, z1, mat, tint, front, trim)
    m.wall((x1, y0, 0), Y, y1 - y0, z0, z1, mat, tint, right, trim)
    m.wall((x1, y1, 0), -X, x1 - x0, z0, z1, mat, tint, back, trim)
    m.wall((x0, y1, 0), -Y, y1 - y0, z0, z1, mat, tint, left, trim)


def row(n, width, z, w, h, kind="window", start=0.0, **opt):
    return [(start + width * (i + .5) / n - w / 2, z, w, h, kind, opt) for i in range(n)]


def houses(m, v):
    """Two homes under one hipped roof, with bay windows of two floors. 12 by 10 m, 6 m to the eaves."""
    L = m.look
    x, y0, y1, h = 5.6, -3.4, 4.3, 5.5
    brick = ["brick_red", "brick_buff", "brick_red", "plaster"][v % 4]
    tint = L.plasters[v // 4 % 3] if brick == "plaster" else (1, 1, 1)
    roof = "slate" if v % 3 == 1 else "clay"
    door = L.doors[v % 4]
    back = row(4, 2 * x, .95, 1.2, 1.25) + row(4, 2 * x, 3.35, 1.2, 1.25)
    side = [(5.2, 3.4, .8, 1.1, "window", {"bars": (1, 2)})]
    middle = [(4.05, .16, 1.0, 2.35, "door", {"door": door}), (6.15, .16, 1.0, 2.35, "door", {"door": L.doors[(v + 2) % 4]}),
              (4.05, 3.45, .95, 1.15, "window", {}), (6.2, 3.45, .95, 1.15, "window", {})]
    body(m, -x, x, y0, y1, 0, h, brick, tint, middle, side, back, [(1.7, 3.4, .8, 1.1, "window", {"bars": (1, 2)})])
    m.base(-x, x, y0, y1, "stone")
    top = m.hip(-x, x, y0, y1, h, 42, roof)
    white = L.plasters[0]
    for s in (-1, 1):  # Bays with a small gable.
        c = s * 3.65
        a, b, f = c - 1.35, c + 1.35, y0 - .85
        opt = {"bars": (3, 2), "head": False}
        front = [(.3, .85, 2.1, 1.45, "window", opt), (.3, 3.35, 2.1, 1.35, "window", opt)]
        m.wall((a, f, 0), X, 2.7, 0, 2.55, brick, tint, front[:1])
        m.wall((a, f, 0), X, 2.7, 2.55, h, "plaster", white, front[1:])
        for o, u in (((b, f, 0), Y), ((a, y0, 0), -Y)):
            m.wall(o, u, .85, 0, 2.55, brick, tint)
            m.wall(o, u, .85, 2.55, h, "plaster", white)
        m.base(a, b, f, y0)
        if m.detail == 0: m.block((a - .05, f - .05, 2.48), (b + .05, y0, 2.62), "paint", L.white)
        t = m.gable(a, b, f, y0 + 2.6, h, 44, "plaster", roof, white, along="y", ends=(True, False), over=.22 * L.trim)
        if m.detail == 0: m.block((c - .05, f - .05, h), (c + .05, f, t - .1), "paint", L.dark), m.block((a, f - .05, h - .08), (b, f, h + .06), "paint", L.dark)
        d = s * 1.05
        m.step(d, y0, 1.6, 1.1)
    if m.detail < 2:  # One porch roof over both doors.
        m.slab([(-2.1, y0 - 1.0, 2.72), (2.1, y0 - 1.0, 2.72), (2.1, y0, 3.1), (-2.1, y0, 3.1)], .1, roof, L.white)
    if m.detail == 0:
        for px in (-2.0, 2.0): m.block((px - .05, y0 - .95, .14), (px + .05, y0 - .85, 2.68), "paint", L.white, "dt")
    m.chimney(-x + 1.6, 1.4, h, top + .9, brick if brick != "plaster" else "brick_red")
    m.chimney(x - 1.6, 1.4, h, top + .9, brick if brick != "plaster" else "brick_red")
    m.gutter((-x - L.eaves, y0 - L.eaves, h - .1), (-2.6 - 2.8, y0 - L.eaves, h - .1), -Y)
    m.gutter((x + L.eaves, y1 + L.eaves, h - .1), (-x - L.eaves, y1 + L.eaves, h - .1), Y, .5)


def town_row(m, v):
    """Three town houses in a row, each with its own colour. 15 by 10 m, 7 m to the eaves."""
    L = m.look
    y0, y1, h = -4.1, 4.2, 6.7
    walls = [("brick_red", (1, 1, 1)), ("plaster", L.plasters[v % 3]), ("brick_buff", (1, 1, 1)), ("plaster", L.plasters[(v + 1) % 3])]
    roof = "slate" if v % 2 == 0 else "clay"
    for i in range(3):
        a, b = -7.4 + i * 4.9333, -7.4 + (i + 1) * 4.9333
        mat, tint = walls[(i + v) % 4]
        o = {"bars": (2, 2), "surround": mat != "plaster"}
        flip = i == 1
        dx, wx = (3.35, .55) if flip else (.55, 2.35)
        front = [(dx, .3, 1.05, 2.55, "door", {"door": L.doors[(i + v) % 4]}), (wx, 1.0, 2.0, 1.75, "window", {**o, "bars": (3, 2)}),
                 (.65, 4.0, 1.15, 1.7, "window", o), (3.1, 4.0, 1.15, 1.7, "window", o)]
        back = [(.6, 1.0, 1.3, 1.3, "window", {}), (3.0, .16, 1.0, 2.15, "door", {"door": L.white}), (.6, 3.9, 1.2, 1.4, "window", {}), (3.0, 3.9, 1.2, 1.4, "window", {})]
        m.wall((a, y0, 0), X, b - a, 0, h, mat, tint, front)
        m.wall((b, y1, 0), -X, b - a, 0, h, mat, tint, back)
        if i == 0: m.wall((a, y1, 0), -Y, y1 - y0, 0, h, mat, tint, [(3.6, 4.0, .9, 1.4, "window", {})])
        if i == 2: m.wall((b, y0, 0), Y, y1 - y0, 0, h, mat, tint, [(3.6, 4.0, .9, 1.4, "window", {})])
        top = m.gable(a, b, y0, y1, h, 40, mat, roof, tint, ends=(i == 0, i == 2))
        m.chimney(b - .05 if i < 2 else b - .45, .2, h + 1.5, top + 1.25, "brick_red", .7, 1.5, 4)
        if m.detail == 0:
            m.block((a, y0 - .07 * L.trim, h - .42), (b, y0, h - .22), "plaster", L.white)
            m.block((a, y0 - .05, 3.35), (b, y0, 3.5), "plaster", L.white)
            c = a + dx + .52
            m.block((c - .85, y0 - .62, 3.02), (c + .85, y0, 3.14), "paint", L.white)  # Hood over the door.
            for s in (-.68, .68): m.block((c + s - .07, y0 - .5, 2.7), (c + s + .07, y0, 3.02), "paint", L.white)
        if m.detail < 2:  # Roof windows, and steps.
            c = a + 2.5
            z, y = h + 1.35, y0 + 1.55
            m.block((c - .62, y - .25, z - .35), (c + .62, y + 2.0, z + 1.05), "plaster", L.white, "bdtf")
            m.wall((c - .62, y - .25, 0), X, 1.24, z - .35, z + 1.05, "paint", L.white, [(.17, z - .1, .9, 1.0, "window", {"sill": False, "head": False})])
            m.gable(c - .62, c + .62, y - .25, y + 2.3, z + 1.05, 36, "plaster", roof, L.white, along="y", ends=(True, False), over=.12)
        m.step(a + dx + .52, y0, 1.5, .8)
        if m.detail == 0: m.block((a + dx - .1, y0 - .42, .14), (a + dx + 1.15, y0, .28), "stone", (1, 1, 1), "db")
    m.base(-7.4, 7.4, y0, y1)
    m.gutter((-7.6, y0 - L.eaves, h - .1), (7.6, y0 - L.eaves, h - .1), -Y, .335)
    m.gutter((7.6, y1 + L.eaves, h - .1), (-7.6, y1 + L.eaves, h - .1), Y, .5)


def old_houses(m, v):
    """Two old stone houses of different heights. 13 by 10 m, 5.5 m to the eaves."""
    L = m.look
    roof = "slate" if v % 2 == 0 else "clay"
    y0, y1 = -3.6, 3.6
    o = {"bars": (2, 3), "trim": L.stone}
    d = {"door": L.doors[(v + 3) % 4], "trim": L.stone}
    h = 5.2
    body(m, -6.2, .4, y0, y1, 0, h, "stone", (1, 1, 1), [(.7, .95, 1.2, 1.35, "window", o), (2.75, .16, 1.05, 2.1, "door", d), (4.6, .95, 1.2, 1.35, "window", o), (.75, 3.35, 1.1, 1.2, "window", o), (2.75, 3.35, 1.1, 1.2, "window", o), (4.65, 3.35, 1.1, 1.2, "window", o)],
         (), row(3, 6.6, 1.0, 1.1, 1.2, **o) + row(3, 6.6, 3.35, 1.1, 1.2, **o), [(3.0, 3.3, .9, 1.1, "window", o)], L.stone)
    t1 = m.gable(-6.2, .4, y0, y1, h, 45, "stone", roof)
    m.chimney(-5.75, 0, h + 2.4, t1 + 1.1, "stone", .7, 1.1)
    m.chimney(-.1, 0, h + 2.4, t1 + 1.1, "stone", .7, 1.1)
    # The lower house, with a gable at the street.
    w, wt = ("plaster", L.plasters[0]) if v % 2 == 0 else ("stone", (1, 1, 1))
    f, h2 = y0 + .7, 3.9
    body(m, .4, 6.2, f, y1 - .3, 0, h2, w, wt, [(3.6, .16, 1.0, 2.1, "door", {**d, "door": L.doors[(v + 1) % 4]})], [(1.2, .95, 1.1, 1.2, "window", o), (4.2, .95, 1.1, 1.2, "window", o)], row(2, 5.8, 1.0, 1.2, 1.2, **o), (), L.stone)
    m.gable(.4, 6.2, f, y1 - .3, h2, 45, w, roof, wt, ends=(False, True))
    a, b, g = .75, 3.75, y0 - .35
    m.wall((a, g, 0), X, b - a, 0, 4.4, w, wt, [(.65, .95, 1.7, 1.35, "window", {**o, "bars": (3, 3)}), (.95, 3.15, 1.1, 1.2, "window", o)], L.stone)
    m.wall((b, g, 0), Y, f - g, 0, 4.4, w, wt), m.wall((a, f, 0), -Y, f - g, 0, 4.4, w, wt)
    m.gable(a, b, g, 0, 4.4, 47, w, roof, wt, along="y", ends=(True, False), over=.2 * L.trim)
    m.base(-6.2, .4, y0, y1), m.base(.4, 6.2, f, y1 - .3), m.base(a, b, g, f)
    if m.detail < 2:
        c = 4.5
        m.gable(c - .85, c + .85, f - .95, f, 2.45, 40, "paint", roof, L.white, along="y", ends=(True, False), over=.12)
    if m.detail == 0:
        for px in (3.78, 5.22): m.block((px - .06, f - .88, 0), (px + .06, f - .76, 2.45), "paint", L.white, "dt")
    m.step(-2.95, y0, 1.5), m.step(4.5, f, 1.8, 1.0)
    m.gutter((-6.4, y0 - L.eaves, h - .15), (.6, y0 - L.eaves, h - .15), -Y, .97)


def corner_shops(m, v):
    """Shops with three floors of homes above, and a steep roof. 15 by 13 m, 14 m high."""
    L = m.look
    x, y0, y1 = 7.4, -6.4, 6.4
    brick, band = ("brick_red", L.white) if v % 2 == 0 else ("brick_buff", L.stone)
    g, floor, h = 3.9, 2.95, 12.75
    colours = [(.10, .36, .40), (.80, .30, .22), (.96, .72, .30)] if L.mini else [(.05, .15, .12), (.22, .04, .05), (.05, .08, .16)]
    # Ground floor: shop windows between piers.
    shop = {"frame": colours[v % 3], "bars": (3, 1), "sill": False, "head": False, "deep": .3, "fw": .1, "dark": True}
    front = []
    for i in range(3):
        c = colours[(i + v) % 3]
        a = .45 + i * 4.8
        front += [(a, .55, 2.85, 2.35, "window", {**shop, "frame": c}), (a + 3.05, .16, 1.05, 2.74, "door", {"door": c, "frame": c, "deep": .3, "light": .7})]
    side = [(.6, .55, 3.0, 2.35, "window", shop)]
    body(m, -x, x, y0, y1, 0, g, "stone", (1, 1, 1), front, side, row(4, 14.8, 1.2, 1.2, 1.4), [(9.2, .55, 3.0, 2.35, "window", shop)])
    # Upper floors.
    o = {"bars": (2, 2), "surround": True}
    openings = {"front": [], "side": [], "back": []}
    for k in range(3):
        z = g + .75 + k * floor
        openings["front"] += row(6, 14.8, z, 1.15, 1.75, **o)
        openings["side"] += row(5, 12.8, z, 1.1, 1.75, **o)
        openings["back"] += row(6, 14.8, z, 1.1, 1.5)
    body(m, -x, x, y0, y1, g, h, brick, (1, 1, 1), openings["front"], openings["side"], openings["back"], openings["side"], band)
    m.base(-x, x, y0, y1)
    t = L.trim
    if m.detail < 2:
        m.block((-x - .22 * t, y0 - .22 * t, g - .12), (x + .22 * t, y1 + .1, g + .16), "plaster", band)
        m.block((-x - .42 * t, y0 - .42 * t, h - .08), (x + .42 * t, y1 + .42 * t, h + .22), "plaster", band)
        for i in range(3):  # Signs and awnings.
            a = -x + .45 + i * 4.8
            c = colours[(i + v) % 3]
            m.block((a - .1, y0 - .14, 3.05), (a + 4.2, y0, 3.72), "paint", c, "b")
            if (i + v) % 3 != 1:
                stripes = 1 if m.detail else 9
                for s in range(stripes):
                    p, q = a + 2.95 * s / stripes, a + 2.95 * (s + 1) / stripes
                    tone = L.white if s % 2 else [min(1, k * (1 if L.mini else 2.4) + .03) for k in c]
                    m.poly([(p, y0 - 1.35, 2.55), (q, y0 - 1.35, 2.55), (q, y0 - .1, 3.08), (p, y0 - .1, 3.08)], "plaster", tone)
                    m.poly([(p, y0 - 1.35, 2.33), (q, y0 - 1.35, 2.33), (q, y0 - 1.35, 2.55), (p, y0 - 1.35, 2.55)], "plaster", tone)
                    m.poly([(q, y0 - 1.35, 2.54), (p, y0 - 1.35, 2.54), (p, y0 - .1, 3.07), (q, y0 - .1, 3.07)], "plaster", [k * .7 for k in tone])
    if m.detail == 0:
        for k in range(1, 3): m.block((-x - .05, y0 - .05, g + k * floor - .02), (x + .05, y0, g + k * floor + .12), "plaster", band)
        for cx in (-x, x):  # Corner stones.
            for k in range(14):
                w = .62 if k % 2 else .40
                a, b = (cx - .03, cx + w) if cx < 0 else (cx - w, cx + .03)
                z = g + .2 + k * .61
                m.block((a, y0 - .03, z), (b, y0 + w * .7, z + .57), "plaster", band, "bdt")
        for i in range(19): m.block((-x + .1 + i * .79, y0 - .34 * t, h - .3), (-x + .3 + i * .79, y0, h - .08), "plaster", band, "bt")
    # Steep lower slope with windows, and a flat top.
    s, r = 1.15, 14.0 + 1.0
    lo = [(-x, y0), (x, y0), (x, y1), (-x, y1)]
    hi = [(-x + s, y0 + s), (x - s, y0 + s), (x - s, y1 - s), (-x + s, y1 - s)]
    for i in range(4):
        j = (i + 1) % 4
        m.poly([(*lo[i], h + .2), (*lo[j], h + .2), (*hi[j], r), (*hi[i], r)], "slate")
        m.ridge((*lo[i], h + .2), (*hi[i], r), "slate", .08)
    m.block((hi[0][0] - .1, hi[0][1] - .1, r - .05), (hi[2][0] + .1, hi[2][1] + .1, r + .16), "concrete", (.8, .8, .8))
    for i in range(6):
        c = -x + 14.8 * (i + .5) / 6
        dormer(m, V((c, y0 + .12, h + .25)), X, 1.3, 1.65, 1.6)
        if i in (1, 4): dormer(m, V((c, y1 - .12, h + .25)), -X, 1.3, 1.65, 1.6)
    for i in range(4):
        c = y0 + 12.8 * (i + .5) / 4
        dormer(m, V((x - .12, c, h + .25)), Y, 1.3, 1.65, 1.6)
        dormer(m, V((-x + .12, c, h + .25)), -Y, 1.3, 1.65, 1.6)
    for cx in (-4.6, 4.6): m.chimney(cx, 1.5, r, r + 1.7, brick, .8, 2.2, 5)
    if m.detail == 0:
        m.block((-1.2, 2.0, r), (1.2, 4.0, r + 1.0), "concrete", (.75, .75, .75), "d")
        for i in range(3): m.step(-x + .45 + i * 4.8 + 3.57, y0, 1.2, .3)


def dormer(m, o, u, w, h, deep):
    """Window in a steep roof."""
    n = u.cross(UP)
    L = m.look
    a, b = o - u * (w / 2), o + u * (w / 2)
    if m.detail == 2:
        return m.pane([a + n * .1, b + n * .1, b + n * .1 + UP * h, a + n * .1 + UP * h])
    lead = (.62, .66, .70) if L.mini else (.36, .38, .40)
    base = V((a.x, a.y, 0))
    m.wall(base, u, w, o.z, o.z + h, "paint", L.white, [(.17, o.z + .15, w - .34, h - .35, "window", {"sill": False, "head": False, "deep": .08})])
    for p, s in ((a, 1), (b, -1)): m.poly([p, p - n * deep, p - n * deep + UP * h, p + UP * h][::-s], "paint", lead)
    e = .1 * L.trim
    m.box((-e, -deep, h), (w + e, e, h + .12), "paint", lead, "b", a, u, n)


def flats(m, v):
    """Flats of six floors, in the plain style of 1935, with round balconies. 16 by 13 m, 18 m high."""
    L = m.look
    x, y0, y1, h, f = 7.6, -4.9, 5.9, 18.0, 3.0
    wall, tint = ("plaster", [(1.0, .95, .84), (.86, .92, .88), (.99, .84, .72)][v % 3] if L.mini else [(.84, .80, .71), (.76, .77, .73), (.80, .70, .58)][v % 3])
    low = "brick_red" if v % 2 == 0 else "brick_buff"
    steel = {"frame": (.18, .40, .42) if L.mini else (.10, .16, .15), "sill": True, "head": False}
    front, side, back = [], [], []
    for k in range(6):
        z = k * f + .95
        front += [(.55, z, 1.5, 1.5, "window", {**steel, "bars": (2, 2)}), (13.15, z, 1.5, 1.5, "window", {**steel, "bars": (2, 2)})]
        for c in (2.75, 9.25):
            if k: front += [(c, k * f + .2, .95, 2.25, "window", {**steel, "bars": (1, 3), "sill": False}), (c + 1.05, z, 2.1, 1.5, "window", {**steel, "bars": (3, 2)})]
            else: front += [(c, z, 3.15, 1.5, "window", {**steel, "bars": (4, 2)})]
        side += [(1.2, z, 1.6, 1.5, "window", {**steel, "bars": (2, 2)}), (4.9, z, 1.1, 1.5, "window", {**steel, "bars": (2, 2)}), (8.0, z, 1.6, 1.5, "window", {**steel, "bars": (2, 2)})]
        back += row(6, 15.2, z, 1.4, 1.4, **steel)
    first = lambda q: [w for w in q if w[1] < f]
    rest = lambda q: [w for w in q if w[1] >= f]
    body(m, -x, x, y0, y1, 0, f, low, (1, 1, 1), first(front), first(side), first(back), first(side))
    body(m, -x, x, y0, y1, f, h + .9, wall, tint, rest(front), rest(side), rest(back), rest(side))
    m.base(-x, x, y0, y1)
    # Tower with the stairs, glazed from top to bottom.
    s, g = 1.15, y0 - 1.0
    m.wall((-s, g, 0), X, 2 * s, 0, h + 2.2, wall, tint, [(.35, .16, 1.6, 2.5, "door", {"door": L.doors[v % 4], "deep": .3, "light": .5})] + [(.5, 3.4 + k * f, 1.3, 2.45, "window", {**steel, "bars": (2, 4), "sill": False}) for k in range(5)])
    m.wall((s, g, 0), Y, 3.0, 0, h + 2.2, wall, tint), m.wall((-s, g + 3.0, 0), -Y, 3.0, 0, h + 2.2, wall, tint), m.wall((s, g + 3.0, 0), -X, 2 * s, h, h + 2.2, wall, tint)
    m.block((-s - .12, g - .12, h + 2.2), (s + .12, g + 3.12, h + 2.38), "plaster", L.white)
    m.base(-s, s, g, y0)
    m.step(0, g, 2.2, .7)
    m.block((-x + .25, y0 + .25, h), (x - .25, y1 - .25, h + .05), "concrete", (.72, .70, .68), "d")
    rail = L.dark if not L.mini else (.18, .40, .42)
    sides = 6 if m.detail == 0 else 3
    for k in range(1, 6):
        for c in (-3.0, 3.0):  # Balconies with round ends.
            half, r, z = 1.75, 1.15, k * f
            if m.detail == 2:
                m.block((c - half, y0 - r, z), (c + half, y0, z + .55), wall, tint, "b"); continue
            line = [V((c - half * math.cos(a), y0 - r * min(1, 1.25 * math.sin(a)), 0)) for a in [math.pi * i / (2 * sides) for i in range(2 * sides + 1)]]
            m.poly([p + UP * (z + .16) for p in line], "concrete", (.9, .88, .84)), m.poly([p + UP * z for p in line[::-1]], wall, tint)
            for p, q in zip(line, line[1:]):
                m.poly([p + UP * z, q + UP * z, q + UP * (z + .62), p + UP * (z + .62)], wall, tint)
                pi, qi = (V((c + (e.x - c) * .94, e.y + (y0 - e.y) * .08, 0)) for e in (p, q))
                m.poly([qi + UP * (z + .16), pi + UP * (z + .16), pi + UP * (z + .62), qi + UP * (z + .62)], wall, [c_ * .9 for c_ in tint])
                m.poly([p + UP * (z + .62), q + UP * (z + .62), qi + UP * (z + .62), pi + UP * (z + .62)], wall, tint)
                if m.detail == 0:
                    for bar in (.82, 1.02): m.cylinder(p + UP * (z + bar), q + UP * (z + bar), .025, .025, 4, "paint", rail, False)
                    m.cylinder(q + UP * (z + .6), q + UP * (z + 1.02), .02, .02, 4, "paint", rail, False)
    if m.detail < 2:
        for k in range(1, 7):  # Bands around the building.
            e = .06 * L.trim
            m.block((-x - e, y0 - e, k * f - .14), (x + e, y1 + e, k * f), "plaster", L.white, "dt" if m.detail else "")
        e = .12 * L.trim
        for lo, hi in (((-x - e, y0 - e), (x + e, y0 + .3)), ((-x - e, y1 - .3), (x + e, y1 + e)), ((-x - e, y0), (-x + .3, y1)), ((x - .3, y0), (x + e, y1))):
            m.block((*lo, h + .9), (*hi, h + 1.04), "plaster", L.white)
    m.block((1.8, 1.5, h), (5.4, 4.4, h + 2.3), wall, tint, "d")
    if m.detail == 0:
        m.block((1.65, 1.35, h + 2.3), (5.55, 4.55, h + 2.42), "concrete", (.8, .8, .8))
        for cx, cy, w in ((-4.8, 2.4, 1.3), (-3.0, 3.6, .9), (-5.6, -1.8, .8)): m.block((cx, cy, h), (cx + w, cy + w * .8, h + .95), "paint", (.55, .57, .58), "d")
        for i in range(4): m.cylinder((-2.2, .6 + i * .5, h), (-2.2, .6 + i * .5, h + .8), .1, .1, 6, "paint", (.45, .46, .47))


HOUSES = {"house_07_row_of_town_houses": town_row, "house_14_corner_shops": corner_shops, "house_21_old_houses": old_houses, "house_23_houses": houses, "house_24_flats": flats}


# ---- Trees and small things. ----

def ico(level):
    t = (1 + 5 ** .5) / 2
    p = [V(c).normalized() for c in ((-1, t, 0), (1, t, 0), (-1, -t, 0), (1, -t, 0), (0, -1, t), (0, 1, t), (0, -1, -t), (0, 1, -t), (t, 0, -1), (t, 0, 1), (-t, 0, -1), (-t, 0, 1))]
    f = [(0, 11, 5), (0, 5, 1), (0, 1, 7), (0, 7, 10), (0, 10, 11), (1, 5, 9), (5, 11, 4), (11, 10, 2), (10, 7, 6), (7, 1, 8), (3, 9, 4), (3, 4, 2), (3, 2, 6), (3, 6, 8), (3, 8, 9), (4, 9, 5), (2, 4, 11), (6, 2, 10), (8, 6, 7), (9, 8, 1)]
    t = [[p[i] for i in q] for q in f]
    for _ in range(level):
        t = [s for a, b, c in t for d, e, g in [((a + b).normalized(), (b + c).normalized(), (c + a).normalized())] for s in ((a, d, g), (d, b, e), (g, e, c), (d, e, g))]
    return t


def tree(m, kind, seed):
    """Tree of about 9 m. Kind 0 is wide, 1 is tall and slim."""
    L, r = m.look, random.Random(seed)
    tall = kind == 1
    lobes = [(V((0, 0, 7.0 if tall else 6.2)), 1.7 if tall else 2.3)]
    for i in range(5):
        a = i * 2 * math.pi / 5 + r.uniform(-.3, .3)
        d = r.uniform(.7, 1.0) if tall else r.uniform(1.5, 1.9)
        lobes.append((V((math.cos(a) * d, math.sin(a) * d, r.uniform(3.6, 6.0) if tall else r.uniform(4.3, 5.6))), r.uniform(1.2, 1.5) if tall else r.uniform(1.45, 1.85)))
    if m.detail < 2:
        m.cylinder((0, 0, -.6), (0, 0, 2.4), .26, .17, 8 if m.detail == 0 else 5, "bark", cap=False)
        for c, _ in lobes[1:] if m.detail == 0 else []: m.cylinder((0, 0, 2.1), tuple(c), .11, .04, 5, "bark", cap=False)
        m.cylinder((0, 0, 2.3), (0, 0, 6), .17, .05, 6 if m.detail == 0 else 4, "bark", cap=False)
    tone = r.uniform(.88, 1.0)
    tint = (tone, 1.0, tone * .9) if kind != 1 else (.86, .94, tone * .85)
    middle = V((0, 0, 5.2))
    if m.detail == 2:
        faces = ico(0)
        for c, s in [(middle, 2.6)]:
            for f in faces:
                pts = [c + V((p.x, p.y, p.z * .88)) * s * (1 + .07 * math.sin(p.x * 7 + c.x * 3) * math.cos(p.y * 6 + c.y * 5 + p.z * 5)) for p in f]
                k = [.78 + .22 * min(1, max(0, (q.z - 2.6) / 4.5)) for q in pts]
                m.poly(pts, "foliage", [t * sum(k) / 3 for t in tint], normals=[p.normalized() for p in f])
        return
    count, size = (34, 1.5) if m.detail == 0 else (9, 2.5)
    for c, s in lobes:
        for _ in range(count):
            d = V((r.gauss(0, 1), r.gauss(0, 1), r.gauss(0, 1) + .15)).normalized()
            at = c + d * s * r.uniform(.72, 1.0)
            u = d.cross(V((r.gauss(0, 1), r.gauss(0, 1), r.gauss(0, 1)))).normalized()
            w = (d * .55 + V((r.gauss(0, .6), r.gauss(0, .6), r.gauss(0, .6)))).normalized()
            u = (u - w * u.dot(w)).normalized()
            q = w.cross(u)
            e = size * r.uniform(.42, .58)
            pts = [at - u * e - q * e, at + u * e - q * e, at + u * e + q * e, at - u * e + q * e]
            light = .62 + .38 * min(1, max(0, (at - middle).length / 3.2)) * (.75 + .25 * (at.z > 4.6))
            m.poly(pts, "leaves", [t * light for t in tint], [(0, 0), (1, 0), (1, 1), (0, 1)], [((p - middle).normalized() * .8 + d * .4).normalized() for p in pts])


def hedge(m, length, seed=1):
    """Hedge along x, 1.1 m high."""
    r = random.Random(seed)
    n = max(1, round(length / .6))
    h, w = 1.05, .36
    m.block((-length / 2, -w, -.6), (length / 2, w, h), "foliage", (.9, .95, .85), "d")
    if m.detail > 0: return
    for i in range(n * 5):
        side = i % 5
        x = r.uniform(-length / 2, length / 2)
        d = V((0, -1, .3)) if side < 2 else V((0, 1, .3)) if side < 3 else V((0, 0, 1))
        at = V((x, d.y * w, r.uniform(.2, .95))) if side < 3 else V((x, r.uniform(-w, w), h))
        u, e = V((1, r.uniform(-.3, .3), r.uniform(-.3, .3))).normalized(), .38
        q = d.normalized().cross(u).normalized()
        m.poly([at - u * e - q * e, at + u * e - q * e, at + u * e + q * e, at - u * e + q * e], "leaves", (.72, .78, .66), [(0, 0), (1, 0), (1, 1), (0, 1)], [d.normalized()] * 4)


def garden_wall(m, length, v=0):
    mat = ["brick_red", "stone", "brick_buff"][v % 3]
    m.block((-length / 2, -.12, -.8), (length / 2, .12, .62), mat, skip="d")
    m.block((-length / 2 - .04, -.17, .62), (length / 2 + .04, .17, .72), "plaster", m.look.stone)
    for s in (-1, 1): m.block((s * length / 2 - .2, -.2, -.8), (s * length / 2 + .2, .2, .92), mat, skip="d"), m.block((s * length / 2 - .25, -.25, .92), (s * length / 2 + .25, .25, 1.02), "plaster", m.look.stone)


def street_lamp(m, _=0):
    c = m.look.dark
    m.cylinder((0, 0, 0), (0, 0, .9), .11, .09, 8, "paint", c), m.cylinder((0, 0, .9), (0, 0, 4.9), .055, .045, 8, "paint", c)
    m.cylinder((0, 0, 4.9), (0, 0, 5.0), .06, .2, 6, "paint", c), m.cylinder((0, 0, 5.0), (0, 0, 5.42), .15, .22, 6, "paint", (1, .96, .82)), m.cylinder((0, 0, 5.42), (0, 0, 5.7), .29, .04, 6, "paint", c)
    m.block((-.35, -.02, 4.6), (.35, .02, 4.64), "paint", c)


def bench(m, _=0):
    wood = (.80, .52, .30) if m.look.mini else (.36, .22, .12)
    for y in (-.22, -.05, .12): m.block((-.9, y, .43), (.9, y + .13, .48), "paint", wood)
    for z in (.62, .80): m.block((-.9, .27, z), (.9, .31, z + .12), "paint", wood)
    for x in (-.7, .7): m.block((x - .03, -.2, 0), (x + .03, .3, .43), "paint", m.look.dark), m.block((x - .03, .29, .43), (x + .03, .35, .92), "paint", m.look.dark)


def post_box(m, _=0):
    red = (.85, .16, .13) if m.look.mini else (.45, .03, .025)
    m.cylinder((0, 0, 0), (0, 0, 1.45), .24, .24, 12, "paint", red), m.cylinder((0, 0, 1.45), (0, 0, 1.55), .30, .27, 12, "paint", red), m.cylinder((0, 0, 1.55), (0, 0, 1.63), .24, .1, 12, "paint", red)
    m.block((-.13, -.26, 1.22), (.13, -.2, 1.27), "paint", (.02, .02, .02))

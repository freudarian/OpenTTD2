# This file is part of Riverfold, a game derived from OpenTTD. Licence: GNU GPL version 2, see COPYING.md.
"""Draws every texture of the models with arithmetic. No photos or work of others go into them.

Each material gets NAME_color.jpg, NAME_normal.jpg (OpenGL, green is up) and NAME_orm.jpg
(red: ambient occlusion, green: roughness, blue: metal). All repeat without a seam, except `window`
(4 by 4 different windows) and `leaves` (a PNG with holes).
"""
import os
import sys

import numpy as np
from PIL import Image, ImageDraw

# Metres that one repeat covers. TextureSize() in src/art/parts.cpp must say the same.
SIZE = {"brick_red": 1.8, "brick_buff": 1.8, "stone": 2.4, "plaster": 3.0, "slate": 2.4, "clay": 2.4, "concrete": 3.0,
        "paint": 2.0, "boards": 2.0, "asphalt": 4.0, "paving": 2.4, "grass": 6.0, "bark": 1.0, "foliage": 2.0}
N = 1024


def noise(seed, low, high, n=N):
    """Noise that repeats, with waves between `low` and `high` per tile. Mean 0, deviation 1."""
    rng = np.random.default_rng(seed)
    f = np.hypot(np.fft.fftfreq(n)[:, None] * n, np.fft.rfftfreq(n)[None] * n)
    s = np.fft.rfft2(rng.standard_normal((n, n)).astype(np.float32))
    a = np.fft.irfft2(s * ((f >= low) & (f <= high)) / np.maximum(f, 1), s=(n, n))
    return (a / a.std()).astype(np.float32)


def smooth(a, b, x):
    t = np.clip((x - a) / (b - a), 0, 1)
    return t * t * (3 - 2 * t)


def grid(n=N):
    """Metres are not needed here: u goes right and v goes up, both from 0 to 1."""
    p = (np.arange(n, dtype=np.float32) + 0.5) / n
    return np.broadcast_to(p[None], (n, n)), np.broadcast_to(1 - p[:, None], (n, n))


def cells(u, v, columns, rows, shift):
    """Blocks in courses. Returns the place inside a block, and random numbers for each block."""
    y = v * rows
    row = np.floor(y).astype(int)
    x = u * columns + shift * (row % 2)
    column = np.floor(x).astype(int) % columns
    rng = np.random.default_rng(columns * 1000 + rows)
    table = rng.random((3, rows, columns), dtype=np.float32)
    return x - np.floor(x), y - row, [t[row % rows, column] for t in table]


def ramp(colours, t):
    """Mix a few sRGB colours. t goes from 0 to 1."""
    c = np.array(colours, dtype=np.float32)
    x = np.clip(t, 0, 1) * (len(c) - 1)
    i = np.minimum(x.astype(int), len(c) - 2)
    return c[i] + (c[i + 1] - c[i]) * (x - i)[..., None]


def mix(a, b, t):
    return a + (np.asarray(b, dtype=np.float32) - a) * t[..., None]


def save(folder, name, colour, height, rough, metres, ao=None, size=N, strength=1.0):
    """`height` is in metres."""
    px = metres / height.shape[0]
    dx = (np.roll(height, -1, 1) - np.roll(height, 1, 1)) / (2 * px) * strength
    dy = (np.roll(height, -1, 0) - np.roll(height, 1, 0)) / (2 * px) * strength
    nrm = np.stack([-dx, dy, np.ones_like(dx)], -1)
    nrm /= np.linalg.norm(nrm, axis=-1, keepdims=True)
    ao = np.ones_like(height) if ao is None else ao
    rough = np.broadcast_to(np.asarray(rough, np.float32), height.shape)
    maps = {"color": colour, "normal": nrm * 0.5 + 0.5, "orm": np.stack([ao, rough, np.zeros_like(ao)], -1)}
    for kind, a in maps.items():
        im = Image.fromarray((np.clip(a, 0, 1) * 255 + 0.5).astype(np.uint8))
        if size != im.width: im = im.resize((size, size), Image.BOX)
        if kind == "orm": im = im.resize((size // 2, size // 2), Image.BOX)
        im.save(os.path.join(folder, f"{name}_{kind}.jpg"), quality=88)


def bricks(folder, mini):
    u, v = grid()
    columns, rows = (5, 14) if mini else (8, 24)
    x, y, (r1, r2, r3) = cells(u, v, columns, rows, 0.5)
    w, h = 1.8 / columns, 1.8 / rows
    joint = 0.012 if mini else 0.010
    edge = np.minimum(np.minimum(x, 1 - x) * w, np.minimum(y, 1 - y) * h)
    n = noise(1, 40, 400)
    face = smooth(joint * 0.35, joint * 0.35 + (0.012 if mini else 0.004), edge + (0 if mini else n * 0.0006))
    height = face * (0.007 + r1 * (0.001 if mini else 0.003)) + (0 if mini else n * 0.0004)
    dirt = noise(2, 1, 6)
    for name, tones, mortar in (("brick_red", [(.40, .19, .14), (.55, .27, .19), (.63, .33, .23), (.70, .42, .30)], (.66, .61, .54)),
                                ("brick_buff", [(.56, .46, .33), (.70, .59, .43), (.77, .67, .50), (.82, .73, .58)], (.70, .66, .58))):
        if mini:
            c = ramp([tuple(np.array(tones[2]) * 1.12 + .02), tuple(np.array(tones[3]) * 1.10 + .02)], r2)
            mortar = tuple(np.array(tones[3]) * 0.45 + 0.52 * np.array(mortar) + .1)
        else:
            c = ramp(tones, r2 * 0.75 + 0.13 + n * 0.05)
            c = c * (1 - 0.35 * (r3 > 0.93))[..., None]  # A few burnt bricks.
        c = mix(np.broadcast_to(np.array(mortar, np.float32), c.shape), c, face)
        if not mini: c = c * (1 + 0.05 * dirt)[..., None]
        save(folder, name, c, height, 0.7 if mini else 0.82 + 0.05 * n, 1.8, 0.6 + 0.4 * face)


def stone(folder, mini):
    """Rubble in rough courses."""
    u, v = grid()
    bend = 0 if mini else noise(5, 1, 7) * 0.006
    x, y, (r1, r2, r3) = cells((u + bend) % 1, (v + (0 if mini else noise(6, 1, 8) * 0.006)) % 1, 5 if mini else 6, 8 if mini else 12, 0.5)
    w, h = 2.4 / (5 if mini else 6), 2.4 / (8 if mini else 12)
    n = noise(7, 6, 300)
    edge = np.minimum(np.minimum(x, 1 - x) * w, np.minimum(y, 1 - y) * h)
    face = smooth(0.008, 0.035 if mini else 0.028, edge + (0 if mini else n * 0.004))
    height = face * (0.02 + 0.012 * r1) + (0 if mini else n * 0.0022)
    if mini: c = ramp([(.78, .72, .60), (.88, .82, .70)], r2)
    else: c = ramp([(.42, .38, .32), (.56, .51, .43), (.66, .60, .49), (.72, .67, .57)], r2 * 0.8 + 0.1 + n * 0.07) * (1 + 0.06 * noise(8, 1, 5))[..., None]
    c = mix(np.broadcast_to(np.array((.80, .76, .67) if mini else (.58, .54, .46), np.float32), c.shape), c, face)
    save(folder, "stone", c, height, 0.75 if mini else 0.88, 2.4, 0.5 + 0.5 * face)


def plain(folder, mini):
    """White materials that the models give their colour."""
    n, big = noise(10, 30, 500), noise(11, 1, 9)
    k = 0.25 if mini else 1
    c = np.repeat((0.93 + k * (0.018 * big + 0.012 * n))[..., None], 3, 2)
    save(folder, "plaster", c, n * 0.0007 * k, 0.8, 3.0, size=512)
    save(folder, "paint", np.full((N, N, 3), 0.95, np.float32), noise(12, 2, 30) * 0.0002 * k, 0.42, 2.0, size=256)
    u, v = grid()
    y = v * 10 % 1  # Boards that overlap, 20 cm each.
    grain = noise(13, 4, 200) * 0.5 + np.sin(2 * np.pi * (v * 60 + 0.4 * noise(14, 1, 5))) * 0.5
    c = np.repeat(((0.93 + k * 0.035 * grain) * (1 - 0.35 * smooth(0.90, 1.0, y)))[..., None], 3, 2)
    save(folder, "boards", c, (1 - y) * 0.022 + grain * 0.0006 * k, 0.6, 2.0, size=512)
    joint = np.minimum(np.minimum(u, 1 - u), np.minimum(v, 1 - v)) * 3.0
    face = smooth(0.004, 0.012, joint)
    c = np.repeat(((0.80 + k * (0.05 * big + 0.03 * n)) * (0.75 + 0.25 * face))[..., None], 3, 2)
    save(folder, "concrete", c, face * 0.006 + n * 0.0008 * k, 0.85, 3.0, size=512)


def roofs(folder, mini):
    u, v = grid()
    n = noise(20, 20, 300)
    # Slates: thin, in courses that overlap.
    columns, rows = (6, 7) if mini else (9, 12)
    x, y, (r1, r2, _) = cells(u, v, columns, rows, 0.5)
    w, h = 2.4 / columns, 2.4 / rows
    gap = smooth(0.002, 0.008, np.minimum(x, 1 - x) * w)
    height = (1 - y) * 0.014 * (1.5 if mini else 1) + gap * 0.006 + r1 * 0.003 * (not mini) + n * 0.0004 * (not mini)
    lip = smooth(0, 0.05, y)  # The lower edge of each course throws a shadow on the next.
    shade = (0.55 + 0.45 * gap) * (1 - 0.45 * smooth(0.90, 1.0, y)) * (0.92 + 0.08 * lip)
    if mini: c = ramp([(.38, .45, .54), (.45, .52, .61)], r2)
    else: c = ramp([(.22, .23, .26), (.31, .32, .36), (.38, .38, .41), (.42, .39, .40)], r2 * 0.8 + 0.1 + n * 0.05)
    if not mini: c = mix(c, (.44, .43, .33), smooth(1.0, 2.6, noise(21, 3, 40)) * 0.5)  # Lichen.
    save(folder, "slate", c * shade[..., None], height, 0.6 if mini else 0.62 + 0.05 * n, 2.4, shade)
    # Clay pantiles: waves across, courses up.
    columns, rows = (7, 6) if mini else (12, 9)
    x, y, (r1, r2, r3) = cells(u, v, columns, rows, 0)
    wave = 0.5 + 0.5 * np.sin(2 * np.pi * (x - 0.1))
    depth = 0.035 if not mini else 0.05
    height = wave * depth + (1 - y) * 0.018 + r1 * 0.002 * (not mini)
    shade = (0.62 + 0.38 * smooth(0.0, 0.5, wave)) * (1 - 0.5 * smooth(0.90, 1.0, y))
    if mini: c = ramp([(.86, .43, .28), (.92, .52, .34)], r2)
    else: c = ramp([(.47, .24, .17), (.62, .32, .21), (.70, .39, .26), (.72, .47, .33)], r2 * 0.8 + 0.1 + n * 0.05)
    if not mini: c = mix(c, (.36, .32, .24), smooth(0.6, 2.6, noise(22, 2, 40)) * 0.45)
    save(folder, "clay", c * shade[..., None], height, 0.6 if mini else 0.78, 2.4, shade)


def ground(folder, mini):
    n, big = noise(30, 100, 512), noise(31, 1, 8)
    k = 0.2 if mini else 1
    c = np.repeat(((0.40 if mini else 0.285) + k * (0.035 * n + 0.005 * big))[..., None], 3, 2) * np.array((1, 1.0, 1.03), np.float32)
    save(folder, "asphalt", c, n * 0.0012 * k, 0.88, 4.0)
    u, v = grid()
    x, y, (r1, r2, _) = cells(u, v, 3, 4, 0.5)
    face = smooth(0.003, 0.012, np.minimum(np.minimum(x, 1 - x) * 0.8, np.minimum(y, 1 - y) * 0.6))
    c = ramp([(.80, .75, .67), (.85, .80, .72)] if mini else [(.52, .50, .46), (.62, .60, .55)], r2 + k * 0.12 * n) * (0.68 + 0.32 * face)[..., None]
    save(folder, "paving", c, face * 0.004 + n * 0.0004 * k + r1 * 0.001 * k, 0.85, 2.4, 0.7 + 0.3 * face, size=512)
    patch, blades = noise(32, 2, 24), noise(33, 60, 512)
    if mini: c = ramp([(.50, .67, .30), (.58, .73, .35)], 0.5 + 0.25 * patch)
    else: c = ramp([(.20, .27, .10), (.31, .39, .15), (.40, .47, .20), (.50, .52, .27)], 0.45 + 0.13 * patch + 0.13 * blades)
    save(folder, "grass", c, blades * 0.01 * k, 0.9, 6.0, strength=0.5)
    b = noise(34, 1, 200)
    ridge = 0.5 + 0.5 * np.sin(2 * np.pi * (u * 14 + 0.35 * noise(35, 1, 6)))
    c = ramp([(.24, .19, .14), (.42, .35, .27), (.52, .45, .36)] if not mini else [(.50, .36, .25), (.56, .41, .29)], 0.7 * ridge + 0.15 * b)
    save(folder, "bark", c, ridge * 0.02 * (1 if not mini else .3), 0.9, 1.0, size=256)
    f = noise(36, 8, 60)
    c = ramp([(.40, .58, .24), (.50, .68, .30), (.58, .75, .36)] if mini else [(.10, .17, .05), (.22, .32, .10), (.34, .44, .16)], 0.5 + 0.2 * f)
    save(folder, "foliage", c, f * 0.02, 0.85, 2.0, size=512, strength=0.8)


def windows(folder, mini):
    """Sixteen windows: dark rooms, curtains, blinds. The models choose one for each pane."""
    rng = np.random.default_rng(40)
    cell = 256
    im = Image.new("RGB", (cell * 4, cell * 4))
    d = ImageDraw.Draw(im)
    for i in range(16):
        x0, y0 = i % 4 * cell, i // 4 * cell
        top, low = ((58, 78, 96), (92, 120, 140)) if mini else ((17, 21, 26), (38, 43, 48))
        for y in range(cell):
            t = y / cell
            d.line([(x0, y0 + y), (x0 + cell - 1, y0 + y)], tuple(int(a + (b - a) * t * t) for a, b in zip(top, low)))
        cloth = [(196, 188, 170), (178, 160, 132), (170, 174, 176), (150, 112, 92)][rng.integers(4)]
        kind = i % 5
        if kind in (1, 3):  # Curtains, more or less open.
            width = int(cell * rng.uniform(0.14, 0.32))
            for side in (0, 1):
                for x in range(width):
                    s = 0.62 + 0.25 * np.sin(x / 5.5) + rng.uniform(-.02, .02)
                    s *= 1.0 if mini else 0.75
                    p = x0 + (x if side == 0 else cell - 1 - x)
                    d.line([(p, y0), (p, y0 + cell - 1)], tuple(int(c * s) for c in cloth))
        elif kind == 2:  # Blind, partly down.
            drop = int(cell * rng.uniform(0.2, 0.6))
            for y in range(drop):
                s = 0.62 if y % 12 < 10 else 0.42
                d.line([(x0, y0 + y), (x0 + cell - 1, y0 + y)], tuple(int(c * s) for c in cloth))
    im.save(os.path.join(folder, "window_color.jpg"), quality=88)
    # One value everywhere, so no files are needed: roughness 0.08, no normal map.


def leaves(folder, mini):
    """A twig full of leaves with holes between them. Drawn at four times the size."""
    n, k = 512, 3
    im = Image.new("RGBA", (n * k, n * k), (58, 82, 28, 0))
    d = ImageDraw.Draw(im)
    rng = np.random.default_rng(50)
    count = 170 if mini else 330
    for i in range(count):
        r = 0.46 * np.sqrt(rng.random()) * n * k
        a = rng.random() * 2 * np.pi
        cx, cy = n * k / 2 + r * np.cos(a), n * k / 2 + r * np.sin(a)
        turn, length = a + rng.normal(0, 0.9), rng.uniform(0.045, 0.075) * n * k * (1.45 if mini else 1)
        width = length * (0.62 if mini else 0.42)
        s = 0.55 + 0.45 * i / count + rng.uniform(-.1, .1)
        base = np.array([(74, 104, 34), (88, 118, 40), (102, 128, 50), (66, 98, 38)][rng.integers(4)]) * s * 1.6
        if mini: base = np.array([(140, 178, 78), (156, 192, 86), (170, 202, 98), (128, 170, 76)][rng.integers(4)]) * (0.72 + 0.28 * i / count)
        co, si = np.cos(turn), np.sin(turn)
        for part, tone in ((1, 1.0), (-1, 0.85)):
            t = np.linspace(0, 1, 9)
            bulge = np.sin(np.pi * t ** 0.8) * width * 0.5 * part
            px, py = (t - 0.5) * length, bulge
            d.polygon([(cx + x * co - y * si, cy + x * si + y * co) for x, y in zip(px, py)], tuple(int(min(255, c * tone)) for c in base) + (255,))
    im = im.resize((n, n), Image.BOX)
    a = np.array(im)
    a[a[..., 3] == 0, :3] = (138, 174, 78) if mini else (62, 88, 30)  # No dark edge around the leaves.
    Image.fromarray(a).save(os.path.join(folder, "leaves_color.png"))


def draw_all(folder, mini):
    os.makedirs(folder, exist_ok=True)
    for draw in (bricks, stone, plain, roofs, ground, windows, leaves):
        draw(folder, mini)


if __name__ == "__main__":
    here = os.path.dirname(os.path.abspath(__file__))
    draw_all(sys.argv[1] if len(sys.argv) > 1 else os.path.join(here, "..", "assets", "textures"), True)

# This file is part of Riverfold, a game derived from OpenTTD. Licence: GNU GPL version 2, see COPYING.md.
"""Draws the sample street. Usage: python preview.py LOOK CAMERA OUTPUT.png [width] [samples] [detail]"""
import math
import os
import random
import sys

import bpy
from mathutils import Vector as V

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import models  # noqa: E402
from cottage import Place, cottage  # noqa: E402
from kit import Look, Mesh  # noqa: E402

FLAT = {"window"}


def material(name, look):
    folder = os.path.join(HERE, "textures", look.name)
    mat = bpy.data.materials.new(name)
    mat.use_nodes = True
    t, link = mat.node_tree.nodes, mat.node_tree.links.new
    b = t["Principled BSDF"]

    def image(kind, ext="jpg", data=True):
        n = t.new("ShaderNodeTexImage")
        n.image = bpy.data.images.load(os.path.join(folder, f"{name}_{kind}.{ext}"), check_existing=True)
        if data: n.image.colorspace_settings.name = "Non-Color"
        return n
    c = image("color", "png" if name == "leaves" else "jpg", False)
    col = t.new("ShaderNodeVertexColor"); col.layer_name = "Col"
    mul = t.new("ShaderNodeMix"); mul.data_type = "RGBA"; mul.blend_type = "MULTIPLY"; mul.inputs[0].default_value = 1
    link(c.outputs[0], mul.inputs[6]); link(col.outputs[0], mul.inputs[7]); link(mul.outputs[2], b.inputs["Base Color"])
    if name == "window": b.inputs["Roughness"].default_value = .08
    elif name == "leaves":
        b.inputs["Roughness"].default_value = .6
        b.inputs["Transmission Weight"].default_value = 0
        b.inputs["Specular IOR Level"].default_value = .2
        thin, both, hole, clear = (t.new(k) for k in ("ShaderNodeBsdfTranslucent", "ShaderNodeMixShader", "ShaderNodeMixShader", "ShaderNodeBsdfTransparent"))
        both.inputs[0].default_value = .5  # Light shines through leaves.
        link(mul.outputs[2], thin.inputs[0]); link(b.outputs[0], both.inputs[1]); link(thin.outputs[0], both.inputs[2])
        link(c.outputs[1], hole.inputs[0]); link(clear.outputs[0], hole.inputs[1]); link(both.outputs[0], hole.inputs[2])
        link(hole.outputs[0], t["Material Output"].inputs[0])
    else:
        orm, sep = image("orm"), t.new("ShaderNodeSeparateColor")
        link(orm.outputs[0], sep.inputs[0]); link(sep.outputs[1], b.inputs["Roughness"])
        n, nm = image("normal"), t.new("ShaderNodeNormalMap")
        link(n.outputs[0], nm.inputs[1]); link(nm.outputs[0], b.inputs["Normal"])
    return mat


def main(look_name, camera, out, width=1600, samples=40, detail=0):
    bpy.ops.wm.read_factory_settings(use_empty=True)
    scene, look = bpy.context.scene, Look(look_name)
    names = ["brick_red", "brick_buff", "stone", "plaster", "slate", "clay", "concrete", "paint", "asphalt", "paving", "grass", "bark", "foliage", "window"] + ["boards", "leaves"]
    mats = {n: material(n, look) for n in names}
    cache, total = {}, [0]

    def put(make, x, y, turn=0.0, *args, z=0.0, scale=1.0, d=detail):
        key = (make.__name__, args, d)
        if key not in cache:
            m = Mesh(look, d, seed=7)
            make(m, *args)
            cache[key] = (m.to_object(make.__name__, mats).data, m.triangles())
        me, n = cache[key]
        o = bpy.data.objects.new(make.__name__, me)
        o.location, o.rotation_euler, o.scale = (x, y, z), (0, 0, math.radians(turn)), (scale,) * 3
        scene.collection.objects.link(o)
        total[0] += n

    def home(x, y, seed, turn=0, place=None, z=0.0):
        """House from the rules. Each has its own mesh here."""
        m = Mesh(look, detail, seed)
        cottage(m, seed, place or Place(front=1.4))
        o = m.to_object(f"cottage {seed}", mats)
        o.location, o.rotation_euler = (x, y, z), (0, 0, math.radians(turn))
        scene.collection.objects.link(o)
        total[0] += m.triangles()
        print("cottage", seed, m.triangles())

    if camera.startswith("vary"):
        variations(look, mats, scene, put, home)
    else: street(look, mats, scene, put, home, detail)
    finish(scene, look, camera, out, width, samples, total)


def smooth(a, b, x):
    t = min(1, max(0, (x - a) / (b - a)))
    return t * t * (3 - 2 * t)


def variations(look, mats, scene, put, home):
    """One kind of house, eight times: four on flat ground, and four on a hill behind them."""
    def hill(x, y):
        return smooth(9, 24, y) * (4.6 + 1.6 * math.sin(x * .09)) + smooth(20, 60, y) * 7 + smooth(10, 30, y) * (x + 30) * .12
    g = Mesh(look)
    for i in range(-60, 60):
        for j in range(-20, 50):
            q = [(i * 2, j * 2), (i * 2 + 2, j * 2), (i * 2 + 2, j * 2 + 2), (i * 2, j * 2 + 2)]
            n = []
            for a, b in q:
                e = .5
                n.append(V((hill(a - e, b) - hill(a + e, b), hill(a, b - e) - hill(a, b + e), 2 * e)).normalized())
            pts = [V((a, b, hill(a, b))) for a, b in q]
            g.poly(pts, "grass", uv=[(a / 6, b / 6) for a, b in q], normals=n)
    g.poly([(-90, -16.4, .03), (90, -16.4, .03), (90, -9.4, .03), (-90, -9.4, .03)], "asphalt")
    g.block((-90, -9.4, -.3), (90, -7.0, .15), "paving", skip="d")
    scene.collection.objects.link(g.to_object("ground", mats))
    for i, seed in enumerate(FLAT_SEEDS): home(-21 + i * 14, 0, seed, place=Place(front=1.9))
    for i, seed in enumerate(HILL_SEEDS):
        x, y = -22 + i * 14.6, 21.5
        z = max(hill(x + a, y + b) for a in (-4.6, 4.6) for b in (-2.8, 2.0)) + .05  # The floor is above the highest ground.
        home(x, y, seed, z=z, place=Place(ground=lambda a, b, x=x, y=y, z=z: hill(x + a, y + b) - z, front=1.0))
    for i, (x, y, k, s) in enumerate([(-30, 10, 0, 1), (-14.5, 9.5, 1, .8), (14, 9.8, 0, .85), (30, 8, 0, 1), (-32, 30, 0, 1.2), (0, 33, 1, 1.1), (17, 34, 0, 1.2), (36, 28, 0, 1.2), (-16, 34, 0, 1)]):
        put(models.tree, x, y, i * 70, k, i % 3, z=hill(x, y), scale=s)
    r = random.Random(3)
    for i in range(60):
        x, y = r.uniform(-85, 90), r.uniform(42, 85)
        put(models.tree, x, y, r.uniform(0, 360), r.randrange(2), r.randrange(3), z=hill(x, y), scale=r.uniform(.8, 1.4), d=1)
    for x in (-28, 0, 28): put(models.street_lamp, x, -9.0)


FLAT_SEEDS, HILL_SEEDS = (1, 2, 3, 4), (5, 6, 7, 8)


def street(look, mats, scene, put, home, detail):
    # Ground, road and pavements. In the game the land and the roads are made from the map.
    g = Mesh(look)
    g.poly([(-400, -400, -.02), (400, -400, -.02), (400, 400, -.02), (-400, 400, -.02)], "grass")
    g.poly([(-300, -3.5, .02), (300, -3.5, .02), (300, 3.5, .02), (-300, 3.5, .02)], "asphalt")
    paint = (.92, .90, .84) if look.mini else (.66, .65, .60)
    for i in range(-24, 25): g.poly([(i * 6, -.07, .03), (i * 6 + 2.5, -.07, .03), (i * 6 + 2.5, .07, .03), (i * 6, .07, .03)], "plaster", paint)
    for s in (-1, 1):
        a, b = sorted((3.68 * s, 6.0 * s))
        g.block((-300, a, -.3), (300, b, .15), "paving", skip="d")
        a, b = sorted((3.5 * s, 3.7 * s))
        g.block((-300, a, -.3), (300, b, .16), "plaster", look.stone, "d")
    for x0, x1, y0, y1 in ((1.0, 34.5, 6, 11),):
        g.poly([(x0, y0, .0), (x1, y0, .0), (x1, y1, .0), (x0, y1, .0)], "paving")
    scene.collection.objects.link(g.to_object("ground", mats))

    # North side. Fronts are about 2 to 4 m from the pavement.
    home(-34.0, 12.6, 11)
    home(-21.0, 12.6, 12)
    put(models.town_row, -5.6 - .4, 11.0, 0, 0)
    put(models.corner_shops, 10.2, 13.2, 0, 0)
    put(models.flats, 27.0, 13.6, 0, 0)
    home(42.5, 12.6, 13)
    put(models.town_row, 58, 11, 0, 1)
    home(-47.0, 12.6, 14)
    # Second row, behind.
    for i, x in enumerate((-44, -29, -14, 1, 16, 31, 46)): put([models.houses, models.old_houses, models.town_row][i % 3], x, 38 + (i % 2), 180, i % 4)
    # South side, with a small green in the middle.
    home(-37, -12.6, 15, 180)
    home(27.5, -12.6, 16, 180)
    put(models.town_row, 43.5, -11, 180, 2)

    trees = [(-13.9, 20, 0, 1.0), (-41.5, 9.0, 1, .95), (-27.2, 19.5, 0, 1.1), (18.9, 9.2, 1, .85), (35.6, 10, 0, .9), (-24, 27, 0, 1.05), (-8, 26, 1, 1), (8, 27, 0, 1.15), (24, 27, 0, 1), (38, 26, 1, 1.05), (-38, 25, 1, .95),
             (-24, -9.5, 0, .85), (-10.5, -17, 0, 1.0), (11.5, -9.6, 0, .9), (16.8, -14, 1, .9), (-46.5, -11, 1, .9), (52, 8.2, 0, .85), (-62, 14, 0, 1.2), (70, 14, 0, 1.2), (60, 30, 0, 1.2), (-58, 32, 1, 1.2)]
    for i, (x, y, k, s) in enumerate(trees): put(models.tree, x, y, i * 77, k, i % 3, scale=s)
    r = random.Random(4)
    for i in range(120):  # Woods behind the town.
        x = r.uniform(-150, 150)
        put(models.tree, x, r.uniform(62, 150), r.uniform(0, 360), r.randrange(2), r.randrange(3), scale=r.uniform(.8, 1.4), d=max(1, detail))
    for i, x in enumerate(range(-44, 60, 16)): put(models.street_lamp, x + 3, 4.1 if i % 2 else -4.1, 0)
    put(models.post_box, 1.8, 4.6), put(models.bench, -4.5, -6.9, 180), put(models.bench, 3.5, -6.9, 180), put(models.bench, 17.8, 7.0)
    put(models.hedge, -1, -8.6, 0, 14.0), put(models.hedge, 20.0, -8, 0, 2.6)


def finish(scene, look, camera, out, width, samples, total):
    cams = {"vary_hill": ((-9.5, 6.5, 6.5), (3, 21, 6.2), 24), "vary": ((-27, -40, 21), (-1, 9, 3.0), 36), "vary2": ((-31, -14, 6), (-16, 2, 3.0), 30), "over": ((-33, -40, 27), (-1.5, 9.5, 3.5), 34), "street": ((-37.5, -1.6, 3.4), (4, 9.0, 5.2), 26), "close": ((-24, -6, 5.5), (-14.5, 12, 3.6), 30), "lineup": ((-2, -75, 40), (-2, 8, 4), 32)}
    cams["flats"] = ((12, -14, 12), (24, 8, 9), 40)
    at, to, lens = cams[camera]
    cam = bpy.data.objects.new("camera", bpy.data.cameras.new("camera"))
    cam.location, cam.data.lens = at, lens
    cam.rotation_euler = (V(to) - V(at)).to_track_quat("-Z", "Y").to_euler()
    scene.collection.objects.link(cam)
    scene.camera = cam

    # Sun and sky, as on a clear afternoon.
    sun = bpy.data.objects.new("sun", bpy.data.lights.new("sun", "SUN"))
    sun.data.energy, sun.data.angle, sun.data.color = (4.6, .03, (1, .83, .62)) if look.mini else (4.8, .009, (1, .90, .78))
    sun.rotation_euler = (-V((-.62, -.72, .66))).to_track_quat("-Z", "Y").to_euler()
    scene.collection.objects.link(sun)
    world = scene.world = bpy.data.worlds.new("sky")
    world.use_nodes = True
    t, link = world.node_tree.nodes, world.node_tree.links.new
    geo, sep, fade = t.new("ShaderNodeTexCoord"), t.new("ShaderNodeSeparateXYZ"), t.new("ShaderNodeValToRGB")
    link(geo.outputs["Generated"], sep.inputs[0]); link(sep.outputs[2], fade.inputs[0])
    e = fade.color_ramp.elements
    e[0].position, e[1].position = 0.0, .55
    e[0].color, e[1].color = ((.86, .90, .92, 1), (.30, .55, .86, 1)) if look.mini else ((.62, .72, .82, 1), (.13, .28, .60, 1))
    link(fade.outputs[0], t["Background"].inputs[0])
    t["Background"].inputs[1].default_value = 1.0 if look.mini else 1.1

    c = scene.cycles
    scene.render.engine = "CYCLES"
    c.device, c.samples, c.use_denoising, c.use_adaptive_sampling, c.adaptive_threshold = "CPU", samples, True, True, .03
    c.max_bounces, c.diffuse_bounces, c.glossy_bounces, c.transparent_max_bounces = 4, 2, 2, 12
    scene.view_settings.view_transform = "AgX"
    scene.view_settings.look = "AgX - Medium High Contrast" if not look.mini else "AgX - High Contrast"
    scene.view_settings.exposure = .45 if not look.mini else -.12
    scene.render.resolution_x, scene.render.resolution_y = width, width * 9 // 16
    scene.render.filepath = os.path.abspath(out)
    print("triangles in the scene:", total[0])
    bpy.ops.render.render(write_still=True)


if __name__ == "__main__":
    a = sys.argv[1:]
    main(a[0], a[1], a[2], *(int(k) for k in a[3:]))

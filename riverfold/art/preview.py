# This file is part of Riverfold, a game derived from OpenTTD. Licence: GNU GPL version 2, see COPYING.md.
"""Draws houses and industries that the C++ rules in src/art made, in rows on a lawn.

    build/bin/riverfold_models houses.bin 0 23:1 23:2 14:5
    python art/preview.py houses.bin out.png [columns] [width] [samples] [spacing]

    build/bin/riverfold_models mine.bin 0 i2:1
    python art/preview.py mine.bin out.png 1

With 0 columns, the first half stands along one side of a street and the rest along the other.
"""
import math
import os
import sys

import bpy
import numpy as np
from mathutils import Vector as V

TEXTURES = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "assets", "textures")

NAMES = ["brick_red", "brick_buff", "stone", "plaster", "boards", "slate", "clay", "concrete", "paint", "window", "foliage", "leaves", "paving", "bark", "grass", "glow"]
VERTEX = np.dtype([("pos", "<f4", 3), ("normal", "<f4", 3), ("uv", "<f4", 2), ("colour", "<f4", 3)])


def material(name):
    mat = bpy.data.materials.new(name)
    mat.use_nodes = True
    t, link = mat.node_tree.nodes, mat.node_tree.links.new
    b = t["Principled BSDF"]

    def image(kind, ext="jpg", data=True):
        n = t.new("ShaderNodeTexImage")
        n.image = bpy.data.images.load(os.path.join(TEXTURES, f"{name}_{kind}.{ext}"), check_existing=True)
        if data: n.image.colorspace_settings.name = "Non-Color"
        return n
    if name == "glow":
        col = t.new("ShaderNodeVertexColor"); col.layer_name = "Col"
        link(col.outputs[0], b.inputs["Base Color"])
        return mat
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


def light(scene, at, to, lens, width, samples, out):
    """Adds a camera, the sun and the sky, and draws the picture."""
    cam = bpy.data.objects.new("camera", bpy.data.cameras.new("camera"))
    cam.location, cam.data.lens = at, lens
    cam.rotation_euler = (V(to) - V(at)).to_track_quat("-Z", "Y").to_euler()
    scene.collection.objects.link(cam)
    scene.camera = cam

    # Sun and sky, as on a clear afternoon.
    sun = bpy.data.objects.new("sun", bpy.data.lights.new("sun", "SUN"))
    sun.data.energy, sun.data.angle, sun.data.color = (4.6, .03, (1, .83, .62))
    sun.rotation_euler = (-V((-.62, -.72, .66))).to_track_quat("-Z", "Y").to_euler()
    scene.collection.objects.link(sun)
    world = scene.world = bpy.data.worlds.new("sky")
    world.use_nodes = True
    t, link = world.node_tree.nodes, world.node_tree.links.new
    geo, sep, fade = t.new("ShaderNodeTexCoord"), t.new("ShaderNodeSeparateXYZ"), t.new("ShaderNodeValToRGB")
    link(geo.outputs["Generated"], sep.inputs[0]); link(sep.outputs[2], fade.inputs[0])
    e = fade.color_ramp.elements
    e[0].position, e[1].position = 0.0, .55
    e[0].color, e[1].color = ((.86, .90, .92, 1), (.30, .55, .86, 1))
    link(fade.outputs[0], t["Background"].inputs[0])
    t["Background"].inputs[1].default_value = 1.0

    c = scene.cycles
    scene.render.engine = "CYCLES"
    c.device, c.samples, c.use_denoising, c.use_adaptive_sampling, c.adaptive_threshold = "CPU", samples, True, True, .03
    c.max_bounces, c.diffuse_bounces, c.glossy_bounces, c.transparent_max_bounces = 4, 2, 2, 12
    scene.view_settings.view_transform = "AgX"
    scene.view_settings.look = "AgX - High Contrast"
    scene.view_settings.exposure = -.12
    scene.render.resolution_x, scene.render.resolution_y = width, width * 9 // 16
    scene.render.filepath = os.path.abspath(out)
    bpy.ops.render.render(write_still=True)


class Ground:
    """Flat pieces: the same list of parts as a house, in the axes of the game."""
    def __init__(self): self.parts = {}

    def add(self, x0, y0, x1, y1, z, name, size, colour=(1, 1, 1)):
        vertices, indices = self.parts.setdefault(name, ([], []))
        n = len(vertices)
        for x, y in ((x0, y0), (x1, y0), (x1, y1), (x0, y1)): vertices.append(((-y, z, x), (0, 1, 0), (x / size, -y / size), colour))
        indices += [(n, n + 2, n + 1), (n, n + 3, n + 2)]

    def finish(self):
        return [(name, np.array(v, VERTEX), np.array(i, np.uint32)) for name, (v, i) in self.parts.items()]


def read(path):
    data = open(path, "rb").read()
    at = 4
    for _ in range(int.from_bytes(data[:4], "little")):
        parts = []
        for name in NAMES:
            vertices, indices = np.frombuffer(data, "<u4", 2, at)
            at += 8
            v = np.frombuffer(data, VERTEX, vertices, at)
            at += v.nbytes
            i = np.frombuffer(data, "<u4", indices, at)
            at += i.nbytes
            if len(i): parts.append((name, v, i.reshape(-1, 3)))
        yield parts


def to_object(parts, mats, name="house"):
    """The game has x to the street, y up and z along it. Blender gets the street at -y."""
    v = np.concatenate([p[1] for p in parts])
    starts = np.cumsum([0] + [len(p[1]) for p in parts])
    faces = np.concatenate([p[2] + s for p, s in zip(parts, starts)])
    pos = np.stack([v["pos"][:, 2], -v["pos"][:, 0], v["pos"][:, 1]], 1)
    normal = np.stack([v["normal"][:, 2], -v["normal"][:, 0], v["normal"][:, 1]], 1)
    me = bpy.data.meshes.new(name)
    me.from_pydata(pos.tolist(), [], faces[:, ::-1].tolist())
    corner = faces[:, ::-1].ravel()
    uv = v["uv"][corner].copy()
    uv[:, 1] = 1 - uv[:, 1]
    me.uv_layers.new(name="UVMap").data.foreach_set("uv", uv.ravel())
    colour = np.concatenate([v["colour"], np.ones((len(v), 1), np.float32)], 1)
    me.attributes.new("Col", "FLOAT_COLOR", "POINT").data.foreach_set("color", colour.ravel())
    slot = []
    for i, (n, _, f) in enumerate(parts):
        me.materials.append(mats[n])
        slot += [i] * len(f)
    me.polygons.foreach_set("material_index", slot)
    me.polygons.foreach_set("use_smooth", [True] * len(slot))
    flat = np.zeros(len(me.polygons) * 3, np.float32)
    me.polygons.foreach_get("normal", flat)
    leaf = np.repeat(np.array([parts[s][0] == "leaves" for s in slot]), 3)
    corner_normal = normal[corner]
    corner_normal[leaf] = np.repeat(flat.reshape(-1, 3), 3, 0)[leaf]  # Cycles draws black spots when these are bent.
    me.normals_split_custom_set(corner_normal.tolist())
    return bpy.data.objects.new(name, me)


def street(scene, mats, houses, width, samples, out):
    half = (len(houses) + 1) // 2
    for side, group in ((1, houses[:half]), (-1, houses[half:])):
        sizes = [max(np.abs(p[1]["pos"][:, 2]).max() for p in h) for h in group]
        x = -sum(2 * s for s in sizes) / 2
        for h, s in zip(group, sizes):
            solid = [p for p in h if p[0] in ("stone", "paving", "plaster", "paint", "boards")]
            back = max(-p[1]["pos"][:, 0].min() for p in solid)
            o = to_object(h, mats)
            o.location = ((x + s) * side, side * (back + 8.6), 0)
            o.rotation_euler = (0, 0, 0 if side > 0 else math.pi)
            scene.collection.objects.link(o)
            x += 2 * s
    g = Ground()
    g.add(-600, -600, 600, 600, -.03, "grass", 6)
    g.add(-300, -3.5, 300, 3.5, .02, "asphalt", 4)
    for i in range(-30, 30): g.add(i * 6, -.07, i * 6 + 2.5, .07, .03, "plaster", 3, (.93, .89, .77))
    for s in (3.5, -6): g.add(-300, s, 300, s + 2.5, .15, "paving", 2.4)
    scene.collection.objects.link(to_object(g.finish(), {**mats, "asphalt": material("asphalt")}))
    light(scene, (-46, -46, 32), (3, 7, 4), 36, width, samples, out)


def main(source, out, columns=5, width=1600, samples=16, spacing=17):
    bpy.ops.wm.read_factory_settings(use_empty=True)
    scene = bpy.context.scene
    mats = {n: material(n) for n in NAMES}
    houses = list(read(source))
    if columns == 0: return street(scene, mats, houses, width, samples, out)
    rows = math.ceil(len(houses) / columns)
    for i, parts in enumerate(houses):
        o = to_object(parts, mats)
        o.location = ((i % columns - (columns - 1) / 2) * spacing, (i // columns) * (spacing + 4), 0)
        scene.collection.objects.link(o)
    g = Ground()
    g.add(-600, -600, 600, 600, -.03, "grass", 6)
    scene.collection.objects.link(to_object(g.finish(), mats))
    wide, deep = columns * spacing, (rows - 1) * (spacing + 4)
    tall = max(float(p[1]["pos"][:, 1].max()) for parts in houses for p in parts)
    if columns == 1:  # One industry fills the picture.
        points = np.concatenate([p[1]["pos"] for parts in houses for p in parts])
        low, high = points.min(0), points.max(0)
        low[1] = max(low[1], 0)
        middle, size = V(((low[2] + high[2]) / 2, -(low[0] + high[0]) / 2, (low[1] + high[1]) / 2)), float(np.linalg.norm(high - low))
        way = V((-.42, -.80, .50)).normalized()
        return light(scene, middle + way * size * 1.2, middle - V((0, 0, size * .06)), 36, width, samples, out)
    light(scene, (-wide * .22, -wide * .92 - 8, wide * .52 + tall * .5), (0, deep * .5 - 1, tall * .30), 36, width, samples, out)


if __name__ == "__main__":
    a = sys.argv[1:]
    main(a[0], a[1], *(int(k) for k in a[2:]))

"""Riverfold: draws the scenes of rvart_choices as small pictures without a background, with Blender as a Python module.

choices.py FOLDER_WITH_BIN FOLDER_FOR_PNG [width height] [samples] [NAME ...]
With PLAIN=1 in the environment the light is not bent like that of a film, so the game can add and multiply it: for vehicles, which get the colour of a company.
"""
import math
import os
import sys
import bpy
import numpy as np
from mathutils import Matrix, Vector

source, target = sys.argv[1:3]
rest = sys.argv[3:]
numbers = [int(v) for v in rest if v.isdigit()]
width, height, samples = (numbers + [360, 270, 96][len(numbers):])[:3]
names = [v for v in rest if not v.isdigit()] or sorted(f[:-4] for f in os.listdir(source) if f.endswith(".bin"))
PLAIN = bool(os.environ.get("PLAIN"))
SURFACES = ["Plain", "Plaster", "Brick", "Stone", "Wood", "Tile", "Metal", "Glass", "Leaf", "Lamp", "Cloth"]


def material(name):
    m = bpy.data.materials.new(name)
    m.use_nodes = True
    n, link = m.node_tree.nodes, m.node_tree.links
    shade = n["Principled BSDF"]
    paint, tint, rough, mix, split = n.new("ShaderNodeAttribute"), n.new("ShaderNodeAttribute"), n.new("ShaderNodeAttribute"), n.new("ShaderNodeMixRGB"), n.new("ShaderNodeSeparateColor")
    paint.attribute_name, rough.attribute_name = "paint", "rough"
    tint.attribute_type, tint.attribute_name = "OBJECT", "tint"
    mix.blend_type = "MULTIPLY"
    link.new(rough.outputs["Color"], split.inputs[0])
    link.new(split.outputs[1], mix.inputs[0])
    link.new(paint.outputs["Color"], mix.inputs[1])
    link.new(tint.outputs["Color"], mix.inputs[2])
    link.new(mix.outputs[0], shade.inputs["Base Color"])
    link.new(split.outputs[0], shade.inputs["Roughness"])
    if name == "Metal":
        shade.inputs["Metallic"].default_value = .4
    if name == "Lamp":
        link.new(mix.outputs[0], shade.inputs["Emission Color"])
        shade.inputs["Emission Strength"].default_value = 3
    return m


def draw(name):
    bpy.ops.wm.read_factory_settings(use_empty=True)
    scene = bpy.context.scene
    materials = [material(s) for s in SURFACES]
    raw = np.fromfile(os.path.join(source, name + ".bin"), dtype="<f4")
    ints = raw.view("<i4")
    at, meshes, points = 1, {}, {}
    ways = np.random.default_rng(1).normal(size=(60, 3)).astype(np.float32)
    for _ in range(ints[0]):
        index, count = int(ints[at]), int(ints[at + 1])
        data = raw[at + 2:at + 2 + count * 24].reshape(count, 24)
        at += 2 + count * 24
        corners = data[:, :18].reshape(count * 3, 6)
        mesh = bpy.data.meshes.new(str(index))
        mesh.vertices.add(count * 3)
        mesh.vertices.foreach_set("co", corners[:, :3].ravel())
        mesh.loops.add(count * 3)
        mesh.loops.foreach_set("vertex_index", np.arange(count * 3, dtype=np.int32))
        mesh.polygons.add(count)
        mesh.polygons.foreach_set("loop_start", np.arange(count, dtype=np.int32) * 3)
        mesh.polygons.foreach_set("material_index", data[:, 22].astype(np.int32))
        for m in materials:
            mesh.materials.append(m)
        mesh.update()
        for what, values in (("paint", data[:, 18:21]), ("rough", np.stack([data[:, 21], data[:, 23], data[:, 23]], 1))):
            rgba = np.ones((count, 3, 4), dtype=np.float32)
            rgba[:, :, :3] = values[:, None, :]
            mesh.attributes.new(what, "FLOAT_COLOR", "CORNER").data.foreach_set("color", rgba.ravel())
        mesh.normals_split_custom_set_from_vertices(corners[:, 3:].tolist())
        meshes[index], p = mesh, corners[:, :3]
        points[index] = p[np.unique(np.concatenate([(p @ ways.T).argmax(0), (p @ ways.T).argmin(0)]))]
    count = int(ints[at])
    at += 1
    seen = []
    for _ in range(count):
        index, v = int(ints[at]), raw[at + 1:at + 16].reshape(5, 3)
        at += 16
        o = bpy.data.objects.new("p", meshes[index])
        m = np.eye(4)
        m[:3, 0], m[:3, 1], m[:3, 2], m[:3, 3] = v[1], v[2], v[3], v[0]
        o.matrix_basis = Matrix(m.tolist())
        o["tint"] = [float(c) for c in v[4]]
        scene.collection.objects.link(o)
        seen.append(points[index] @ np.stack([v[1], v[2], v[3]]) + v[0])
    seen = np.concatenate(seen)
    turn, tilt = math.radians(raw[at]), math.radians(raw[at + 1])

    # The camera has no perspective, and all of the scene fits.
    back = Vector((math.cos(turn) * math.cos(tilt), math.sin(turn) * math.cos(tilt), math.sin(tilt)))
    right = Vector((-math.sin(turn), math.cos(turn), 0))
    up = back.cross(right)
    u, w = seen @ np.array(right), seen @ np.array(up)
    middle = right * float((u.min() + u.max()) / 2) + up * float((w.min() + w.max()) / 2)
    cam = bpy.data.cameras.new("c")
    cam.type = "ORTHO"
    cam.ortho_scale = 1.04 * max(float(u.max() - u.min()), float(w.max() - w.min()) * width / height)
    cam.clip_end = 5000
    co = bpy.data.objects.new("c", cam)
    co.location = middle + back * 1500
    co.rotation_euler = Matrix((right, up, back)).transposed().to_euler()
    scene.collection.objects.link(co)
    scene.camera = co

    # Light from the left of the camera, so that both sides that one sees have their own tone.
    sun = bpy.data.lights.new("sun", "SUN")
    sun.energy, sun.angle, sun.color = (3.9, .05, (1, .96, .90)) if PLAIN else (4.6, .05, (1, .89, .74))
    so = bpy.data.objects.new("sun", sun)
    so.rotation_euler = (Vector((math.cos(turn), math.sin(turn), 0)) * .45 - right * .62 + Vector((0, 0, .95))).to_track_quat("Z", "Y").to_euler()
    scene.collection.objects.link(so)
    world = bpy.data.worlds.new("w")
    scene.world = world
    world.use_nodes = True
    world.node_tree.nodes["Background"].inputs[0].default_value = (.62, .76, .95, 1)
    world.node_tree.nodes["Background"].inputs[1].default_value = .95
    scene.render.engine = "CYCLES"
    scene.cycles.samples = samples
    scene.cycles.use_denoising = True
    scene.render.film_transparent = True
    scene.view_settings.view_transform = "AgX"
    scene.view_settings.look = "AgX - High Contrast"
    scene.view_settings.exposure = .22
    if PLAIN:
        scene.view_settings.view_transform, scene.view_settings.look, scene.view_settings.exposure = "Standard", "None", -.15
    scene.render.resolution_x, scene.render.resolution_y = width, height
    scene.render.image_settings.file_format = "PNG"
    scene.render.image_settings.color_mode = "RGBA"
    scene.render.filepath = os.path.join(target, name + ".png")
    bpy.ops.render.render(write_still=True)


for one in names:
    draw(one)

"""Riverfold: draws what rvart_export wrote, with Blender as a Python module.

preview.py street.bin out.png  eye x y z  target x y z  [lens] [width height] [samples]
With NIGHT=1 it is night: lamps and windows glow, and all light on the ground comes from the sum that M_Pool uses (NIGHT.md). This needs the package OpenEXR.
With SNOW=1 there is snow on all that looks up, as the game does with its materials.
With HAZE=1500 what is that many metres away fades into the sky.
With FILL=8 a lamp of 8 watts hangs behind the camera.
With BACKS=1 in the environment, faces seen from behind are pink. The game does not draw those.
"""
import math
import os
import sys
import bpy
import numpy as np
from mathutils import Matrix, Vector

a = sys.argv
src, out = a[1:3]
eye, target = Vector(map(float, a[3:6])), Vector(map(float, a[6:9]))
lens = float(a[9]) if len(a) > 9 else 35
width, height = (int(a[10]), int(a[11])) if len(a) > 11 else (960, 540)
samples = int(a[12]) if len(a) > 12 else 48
NIGHT = bool(os.environ.get("NIGHT"))
SNOW = bool(os.environ.get("SNOW"))
HAZE = float(os.environ.get("HAZE", 0))
SURFACES = ["Plain", "Plaster", "Brick", "Stone", "Wood", "Tile", "Metal", "Glass", "Leaf", "Lamp", "Cloth", "Beam"]

bpy.ops.wm.read_factory_settings(use_empty=True)
scene = bpy.context.scene


def material(name):
    m = bpy.data.materials.new(name)
    m.use_nodes = True
    n, link = m.node_tree.nodes, m.node_tree.links
    shade = n["Principled BSDF"]
    paint, info, mix, rough = n.new("ShaderNodeAttribute"), n.new("ShaderNodeAttribute"), n.new("ShaderNodeMixRGB"), n.new("ShaderNodeAttribute")
    paint.attribute_name, rough.attribute_name = "paint", "rough"
    info.attribute_type, info.attribute_name = "OBJECT", "tint"
    tinted = n.new("ShaderNodeSeparateColor")
    mix.blend_type = "MULTIPLY"
    link.new(rough.outputs["Color"], tinted.inputs[0])
    link.new(tinted.outputs[1], mix.inputs[0])
    link.new(paint.outputs["Color"], mix.inputs[1])
    link.new(info.outputs["Color"], mix.inputs[2])
    colour = mix.outputs[0]
    if SNOW and name not in ("Glass", "Lamp", "Beam"):
        way, up, white, over = n.new("ShaderNodeNewGeometry"), n.new("ShaderNodeSeparateXYZ"), n.new("ShaderNodeMapRange"), n.new("ShaderNodeMixRGB")
        link.new(way.outputs["Normal"], up.inputs[0])
        link.new(up.outputs[2], white.inputs[0])
        white.interpolation_type = "SMOOTHSTEP"
        white.inputs[1].default_value, white.inputs[2].default_value = .45, .80
        if name == "Leaf":  # As in M_Art: leaves that stand up are white for a part.
            white.interpolation_type = "LINEAR"
            white.inputs[1].default_value, white.inputs[2].default_value, white.inputs[4].default_value = -.44, .67, .85
        link.new(white.outputs[0], over.inputs[0])
        link.new(colour, over.inputs[1])
        over.inputs[2].default_value = (.82, .87, .95, 1)
        colour = over.outputs[0]
    link.new(colour, shade.inputs["Base Color"])
    link.new(tinted.outputs[0], shade.inputs["Roughness"])
    if name == "Metal":
        shade.inputs["Metallic"].default_value = .7
    if name == "Lamp":
        link.new(mix.outputs[0], shade.inputs["Emission Color"])
        shade.inputs["Emission Strength"].default_value = 1.6 if NIGHT else 1.2
    if name == "Glass" and NIGHT:  # Each cell has its own people, as in M_Art.
        place, cell, chance, lit = n.new("ShaderNodeNewGeometry"), n.new("ShaderNodeVectorMath"), n.new("ShaderNodeTexWhiteNoise"), n.new("ShaderNodeMath")
        cell.operation, lit.operation = "SNAP", "LESS_THAN"
        cell.inputs[1].default_value = (1.9, 1.9, 2.7)
        link.new(place.outputs["Position"], cell.inputs[0])
        link.new(cell.outputs[0], chance.inputs["Vector"])
        link.new(chance.outputs["Value"], lit.inputs[0])
        lit.inputs[1].default_value = float(os.environ.get("WINDOWS", .5))
        shade.inputs["Emission Color"].default_value = (1, .70, .36, 1)
        strength = n.new("ShaderNodeMath")
        strength.operation = "MULTIPLY"
        strength.inputs[1].default_value = .26
        upright, height, wall = n.new("ShaderNodeSeparateXYZ"), n.new("ShaderNodeMath"), n.new("ShaderNodeMath")
        link.new(place.outputs["Normal"], upright.inputs[0])
        height.operation, height.inputs[1].default_value = "LESS_THAN", .9  # Water is no window.
        link.new(upright.outputs[2], height.inputs[0])
        wall.operation = "MULTIPLY"
        link.new(lit.outputs[0], wall.inputs[0])
        link.new(height.outputs[0], wall.inputs[1])
        link.new(wall.outputs[0], strength.inputs[0])
        link.new(strength.outputs[0], shade.inputs["Emission Strength"])
    if name == "Beam":  # Light in the air, as M_Beam: it is added to what lies behind.
        air, clear, both = n.new("ShaderNodeEmission"), n.new("ShaderNodeBsdfTransparent"), n.new("ShaderNodeAddShader")
        side, soft = n.new("ShaderNodeLayerWeight"), n.new("ShaderNodeMath")
        side.inputs[0].default_value = .5
        flip = n.new("ShaderNodeMath")
        flip.operation, flip.inputs[0].default_value = "SUBTRACT", 1
        link.new(side.outputs["Facing"], flip.inputs[1])
        soft.operation, soft.inputs[1].default_value = "POWER", 2.5
        link.new(flip.outputs[0], soft.inputs[0])
        scale = n.new("ShaderNodeMath")
        scale.operation, scale.inputs[1].default_value = "MULTIPLY", .225
        link.new(soft.outputs[0], scale.inputs[0])
        link.new(paint.outputs["Color"], air.inputs[0])
        link.new(scale.outputs[0], air.inputs[1])
        link.new(air.outputs[0], both.inputs[0])
        link.new(clear.outputs[0], both.inputs[1])
        link.new(both.outputs[0], n["Material Output"].inputs["Surface"])
    if name == "Leaf":  # Light shines through leaves.
        through, add = n.new("ShaderNodeBsdfTranslucent"), n.new("ShaderNodeMixShader")
        link.new(mix.outputs[0], through.inputs["Color"])
        add.inputs[0].default_value = .35
        link.new(shade.outputs[0], add.inputs[1])
        link.new(through.outputs[0], add.inputs[2])
        link.new(add.outputs[0], n["Material Output"].inputs["Surface"])
    if HAZE:  # Air between the camera and what is far away.
        end, far, part, air, blend = n["Material Output"], n.new("ShaderNodeCameraData"), n.new("ShaderNodeMath"), n.new("ShaderNodeEmission"), n.new("ShaderNodeMixShader")
        part.operation, part.inputs[0].default_value = "POWER", math.exp(-1 / HAZE)
        air.inputs[0].default_value = (.46, .60, .78, 1)
        front = end.inputs["Surface"].links[0].from_socket
        link.new(far.outputs["View Distance"], part.inputs[1])
        link.new(part.outputs[0], blend.inputs[0])
        link.new(air.outputs[0], blend.inputs[1])
        link.new(front, blend.inputs[2])
        link.new(blend.outputs[0], end.inputs["Surface"])
    if os.environ.get("BACKS"):
        end, glow, side, pick = n["Material Output"], n.new("ShaderNodeEmission"), n.new("ShaderNodeNewGeometry"), n.new("ShaderNodeMixShader")
        front = end.inputs["Surface"].links[0].from_socket
        glow.inputs[0].default_value = (1, 0, 1, 1)
        link.new(side.outputs["Backfacing"], pick.inputs[0])
        link.new(front, pick.inputs[1])
        link.new(glow.outputs[0], pick.inputs[2])
        link.new(pick.outputs[0], end.inputs["Surface"])
    return m


materials = [material(s) for s in SURFACES]
raw = np.fromfile(src, dtype="<f4")
ints = raw.view("<i4")
at = 1
meshes = {}
for _ in range(ints[0]):
    index, count = int(ints[at]), int(ints[at + 1])
    data = raw[at + 2:at + 2 + count * 24].reshape(count, 24)
    at += 2 + count * 24
    mesh = bpy.data.meshes.new(str(index))
    corners = data[:, :18].reshape(count * 3, 6)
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
    for name, values in (("paint", data[:, 18:21]), ("rough", np.stack([data[:, 21], data[:, 23], data[:, 23]], 1))):
        rgba = np.ones((count, 3, 4), dtype=np.float32)
        rgba[:, :, :3] = values[:, None, :]
        mesh.attributes.new(name, "FLOAT_COLOR", "CORNER").data.foreach_set("color", rgba.ravel())
    mesh.normals_split_custom_set_from_vertices(corners[:, 3:].tolist())
    meshes[index] = mesh

count = int(ints[at])
at += 1
for _ in range(count):
    index, v = int(ints[at]), raw[at + 1:at + 16].reshape(5, 3)
    at += 16
    o = bpy.data.objects.new("p", meshes[index])
    m = np.eye(4)
    m[:3, 0], m[:3, 1], m[:3, 2], m[:3, 3] = v[1], v[2], v[3], v[0]
    o.matrix_basis = Matrix(m.tolist())
    o["tint"] = [float(c) for c in v[4]]
    scene.collection.objects.link(o)
# Land, with a road and pavements.
N = 161
z = raw[at:at + N * N].reshape(N, N)
xs, ys = -60 + np.arange(N) * .75, -30 + np.arange(N) * .75


def strip(name, x0, x1, lift, colour, rough=.95, step=None):
    """Part of the land between two lines."""
    u = xs if x0 is None else np.linspace(x0, x1, step or 3)
    w = np.arange(-30, 90, .5) if x0 is not None else ys
    pts = []
    for q in w:
        k = min(max((q + 30) / .75, 0), N - 1.001)
        row = z[:, int(k)] * (1 - k % 1) + z[:, min(int(k) + 1, N - 1)] * (k % 1)
        for p in u:
            pts.append((p, q, float(np.interp(p, xs, row)) + lift))
    n = len(u)
    faces = [(j * n + i, j * n + i + 1, (j + 1) * n + i + 1, (j + 1) * n + i) for j in range(len(w) - 1) for i in range(n - 1)]
    faces = [f for f in faces if all(pts[i][2] > -900 for i in f)]  # A tunnel makes a hole.
    mesh = bpy.data.meshes.new(name)
    mesh.from_pydata(pts, [], faces)
    m = bpy.data.materials.new(name)
    m.use_nodes = True
    nodes, link = m.node_tree.nodes, m.node_tree.links
    noise, ramp = nodes.new("ShaderNodeTexNoise"), nodes.new("ShaderNodeValToRGB")
    noise.inputs["Scale"].default_value = 1.2
    noise.inputs["Detail"].default_value = 8
    co = nodes.new("ShaderNodeTexCoord")
    link.new(co.outputs["Object"], noise.inputs["Vector"])
    for e, f in zip(ramp.color_ramp.elements, (.7, 1.25)):
        e.color = [c * f for c in colour] + [1]
    ramp.color_ramp.elements[0].position, ramp.color_ramp.elements[1].position = .3, .7
    link.new(noise.outputs[0], ramp.inputs[0])
    link.new(ramp.outputs[0], nodes["Principled BSDF"].inputs["Base Color"])
    nodes["Principled BSDF"].inputs["Roughness"].default_value = rough
    mesh.materials.append(m)
    o = bpy.data.objects.new(name, mesh)
    if name == "pavement":
        o.modifiers.new("kerb", "SOLIDIFY").thickness = .3
    scene.collection.objects.link(o)


LAND = tuple(map(float, os.environ["LAND"].split(","))) if os.environ.get("LAND") else (.10, .19, .035)
strip("grass", None, None, 0, (.68, .73, .80) if SNOW else LAND)
if ints[at + N * N]:
    strip("road", -3, 3, .03, (.22, .19, .16), step=7)
    for k in (-1, 1):
        strip("pavement", min(k * 3, k * 5), max(k * 3, k * 5), .09, (.42, .35, .26), step=4)

sun = bpy.data.lights.new("sun", "SUN")
sun.energy, sun.angle, sun.color = 4.2, .012, (1, .86, .68)
so = bpy.data.objects.new("sun", sun)
so.rotation_euler = Vector((.62, -.55, .62)).to_track_quat("Z", "Y").to_euler()
scene.collection.objects.link(so)
world = bpy.data.worlds.new("w")
scene.world = world
world.use_nodes = True
world.node_tree.nodes["Background"].inputs[0].default_value = (.50, .68, .95, 1)
world.node_tree.nodes["Background"].inputs[1].default_value = .85

if NIGHT:  # In thousands of lux: the moon of the game.
    sun.energy, sun.color = .55, (.56, .68, 1)
    world.node_tree.nodes["Background"].inputs[0].default_value = (.045, .075, .16, 1)
    world.node_tree.nodes["Background"].inputs[1].default_value = .3

cam = bpy.data.cameras.new("c")
cam.lens = lens
co = bpy.data.objects.new("c", cam)
co.location = eye
co.rotation_euler = (target - eye).to_track_quat("-Z", "Y").to_euler()
scene.collection.objects.link(co)
scene.camera = co
if os.environ.get("FILL"):  # A small lamp behind the camera, in watts, for the inside of a cab.
    lamp = bpy.data.lights.new("fill", "POINT")
    lamp.energy, lamp.shadow_soft_size, lamp.color = float(os.environ["FILL"]), .25, (1, .93, .82)
    lo = bpy.data.objects.new("fill", lamp)
    lo.location = eye - (target - eye).normalized() * .25 + Vector((0, 0, .15))
    scene.collection.objects.link(lo)
scene.render.engine = "CYCLES"
scene.cycles.samples = samples
scene.cycles.use_denoising = True
scene.render.threads_mode, scene.render.threads = "FIXED", int(os.environ.get("THREADS", 4))
scene.view_settings.view_transform = "AgX"
scene.view_settings.look = "AgX - Medium High Contrast"
scene.view_settings.exposure = .35
scene.render.resolution_x, scene.render.resolution_y = width, height
scene.render.filepath = out
if not NIGHT:
    bpy.ops.render.render(write_still=True)
    sys.exit()

import OpenEXR
layer = scene.view_layers[0]
layer.use_pass_position = layer.use_pass_normal = layer.use_pass_diffuse_color = True
image = scene.render.image_settings
image.media_type = "MULTI_LAYER_IMAGE"
image.file_format, image.color_depth, image.exr_codec = "OPEN_EXR_MULTILAYER", "32", "ZIP"
scene.render.filepath = out + ".exr"
bpy.ops.render.render(write_still=True)
channels = {name: c for part in OpenEXR.File(out + ".exr", separate_channels=True).parts for name, c in part.channels.items()}


def layer_of(name, parts):
    found = [k for k in channels if f".{name}." in k]
    return np.stack([channels[next(k for k in found if k.endswith("." + c))].pixels for c in parts], -1).astype(np.float64)


light, spot, normal, ground = layer_of("Combined", "RGB"), layer_of("Position", "XYZ"), layer_of("Normal", "XYZ"), layer_of("Diffuse Color", "RGB")
at += N * N + 1
count = int(ints[at])
at += 1
smooth = lambda a, b, x: (lambda t: t * t * (3 - 2 * t))(np.clip((x - a) / (b - a), 0, 1))
for _ in range(count):  # The same as PoolAt.
    ahead, v, size = int(ints[at]), raw[at + 1:at + 16].reshape(5, 3).astype(np.float64), float(raw[at + 16])
    at += 17
    d = spot - v[0]
    p = d @ v[1:4].T / size
    d2 = (p * p).sum(-1)
    near = d2 < 1
    if not near.any():
        continue
    d, p, d2, n = d[near], p[near], d2[near], normal[near]
    lean = np.clip(-(d * n).sum(-1) / np.maximum(np.linalg.norm(d, axis=-1), 1e-6), 0, 1)
    w = (1 - d2 * d2) ** 2
    if ahead:
        x = np.maximum(p[:, 0], 1e-6)
        e = np.where(p[:, 0] > 0, 220 * w * (.3 + .7 * lean) * np.exp(-(p[:, 1] / x / .24) ** 2 - (p[:, 2] / x / .13) ** 2) / (d2 + .02), 0)
    else:
        e = 29 * w * lean * smooth(.5, .12, p[:, 2]) / (d2 + .0008)
    light[near] += ground[near] / np.pi * e[:, None] * v[4] / 1000
h, w = light.shape[:2]
picture = bpy.data.images.new("night", w, h, float_buffer=True, alpha=False)
picture.colorspace_settings.name = "Linear Rec.709"
picture.pixels.foreach_set(np.concatenate([light[::-1], np.ones((h, w, 1))], -1).astype(np.float32).ravel())
image.media_type = "IMAGE"
image.file_format, image.color_depth = "PNG", "8"
scene.view_settings.exposure = float(os.environ.get("EXPOSURE", 1.5))
picture.save_render(out, scene=scene)
os.remove(out + ".exr")

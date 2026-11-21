"""Renders Live Room's artwork with Blender (Cycles).

    blender -b -P art/render.py -- <target> <output file> [samples] [resolution scale] [CPU]

Targets: room, plus every name in TARGETS below (guitars, basses, plugin amps, drum kits, keys, vocals).
The room is rendered from the audience's point of view; every instrument is rendered
as a transparent cut-out (with its floor shadow) from a matching angle so the app can
place it anywhere on the stage floor.
"""
import bpy, bmesh, math, sys
from math import radians, sin, cos, pi
from mathutils import Vector, Euler
import os
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import models

argv = sys.argv[sys.argv.index("--") + 1:]
TARGET, OUT = argv[0], argv[1]
SAMPLES = int(argv[2]) if len(argv) > 2 else 160
RES_SCALE = float(argv[3]) if len(argv) > 3 else 1.0
DEVICE = argv[4] if len(argv) > 4 else "GPU"

# Shared camera geometry (the app's Room code uses the same numbers).
CAM_POS = Vector((0.0, -9.0, 3.2))
CAM_AIM = Vector((0.0, 1.0, 0.7))
CAM_LENS = 30.0
ROOM_RES = (2560, 1280)
SPRITE_ELEVATION = radians(17.0)
SPRITE_PX_PER_M = 520

bpy.ops.wm.read_factory_settings(use_empty=True)
scene = bpy.context.scene
COLL = scene.collection
PARENTS = []


# ----------------------------------------------------------------------------- helpers
class group:
    def __init__(self, name, loc=(0, 0, 0), rot=(0, 0, 0)):
        self.obj = bpy.data.objects.new(name, None)
        self.obj.location, self.obj.rotation_euler = loc, rot
        COLL.objects.link(self.obj)
        if PARENTS:
            self.obj.parent = PARENTS[-1]

    def __enter__(self):
        PARENTS.append(self.obj)
        return self.obj

    def __exit__(self, *a):
        PARENTS.pop()


def place(o, loc=(0, 0, 0), rot=(0, 0, 0), m=None):
    o.location, o.rotation_euler = loc, rot
    if o.name not in COLL.objects:
        COLL.objects.link(o)
    if PARENTS:
        o.parent = PARENTS[-1]
    if m is not None:
        o.data.materials.append(m)
    return o


def mesh_obj(name, bm, smooth=True):
    me = bpy.data.meshes.new(name)
    bm.to_mesh(me)
    bm.free()
    for p in me.polygons:
        p.use_smooth = smooth
    me.use_auto_smooth = True
    me.auto_smooth_angle = radians(40)
    return bpy.data.objects.new(name, me)


def bevel(o, width=0.004, segments=3):
    md = o.modifiers.new("bevel", "BEVEL")
    md.width, md.segments, md.limit_method, md.angle_limit = width, segments, "ANGLE", radians(40)
    return o


def cyl(r, h, loc=(0, 0, 0), rot=(0, 0, 0), m=None, r2=None, seg=48, cap=True, bev=0.0, name="cyl"):
    bm = bmesh.new()
    bmesh.ops.create_cone(bm, cap_ends=cap, cap_tris=False, segments=seg, radius1=r,
                          radius2=r if r2 is None else r2, depth=h)
    o = place(mesh_obj(name, bm), loc, rot, m)
    if bev:
        bevel(o, bev)
    return o


def box(size, loc=(0, 0, 0), rot=(0, 0, 0), m=None, bev=0.0, name="box"):
    bm = bmesh.new()
    bmesh.ops.create_cube(bm, size=1.0)
    for v in bm.verts:
        v.co = Vector((v.co.x * size[0], v.co.y * size[1], v.co.z * size[2]))
    o = place(mesh_obj(name, bm, smooth=bev > 0), loc, rot, m)
    if bev:
        bevel(o, bev)
    return o


def sphere(r, loc=(0, 0, 0), m=None, scale=(1, 1, 1), name="sphere"):
    bm = bmesh.new()
    bmesh.ops.create_uvsphere(bm, u_segments=32, v_segments=16, radius=r)
    o = place(mesh_obj(name, bm), loc, (0, 0, 0), m)
    o.scale = scale
    return o


def tube(p1, p2, r, m=None, seg=16, name="tube"):
    p1, p2 = Vector(p1), Vector(p2)
    d = p2 - p1
    rot = d.to_track_quat("Z", "Y").to_euler()
    return cyl(r, d.length, (p1 + p2) / 2, rot, m, seg=seg, name=name)


def torus(R, r, loc=(0, 0, 0), rot=(0, 0, 0), m=None, seg=72, rseg=10, name="torus"):
    verts, faces = [], []
    for i in range(seg):
        a = 2 * pi * i / seg
        for j in range(rseg):
            b = 2 * pi * j / rseg
            verts.append(((R + r * cos(b)) * cos(a), (R + r * cos(b)) * sin(a), r * sin(b)))
    for i in range(seg):
        for j in range(rseg):
            i2, j2 = (i + 1) % seg, (j + 1) % rseg
            faces.append((i * rseg + j, i2 * rseg + j, i2 * rseg + j2, i * rseg + j2))
    me = bpy.data.meshes.new(name)
    me.from_pydata(verts, [], faces)
    for p in me.polygons:
        p.use_smooth = True
    return place(bpy.data.objects.new(name, me), loc, rot, m)


def shape(points, extrude, bev, loc=(0, 0, 0), rot=(0, 0, 0), m=None, name="shape"):
    """A smooth closed outline (in the object's XY plane) extruded into a solid."""
    cu = bpy.data.curves.new(name, "CURVE")
    cu.dimensions, cu.fill_mode = "2D", "BOTH"
    cu.extrude, cu.bevel_depth, cu.bevel_resolution, cu.resolution_u = extrude, bev, 3, 16
    sp = cu.splines.new("BEZIER")
    sp.bezier_points.add(len(points) - 1)
    for bp, (x, y) in zip(sp.bezier_points, points):
        bp.co = (x, y, 0)
        bp.handle_left_type = bp.handle_right_type = "AUTO"
    sp.use_cyclic_u = True
    return place(bpy.data.objects.new(name, cu), loc, rot, m)


def cable(points, r, m, name="cable"):
    cu = bpy.data.curves.new(name, "CURVE")
    cu.dimensions, cu.bevel_depth, cu.bevel_resolution, cu.resolution_u = "3D", r, 3, 20
    cu.use_fill_caps = True
    sp = cu.splines.new("BEZIER")
    sp.bezier_points.add(len(points) - 1)
    for bp, p in zip(sp.bezier_points, points):
        bp.co = p
        bp.handle_left_type = bp.handle_right_type = "AUTO"
    return place(bpy.data.objects.new(name, cu), m=m)


# ----------------------------------------------------------------------------- materials
def pbr(name, color, rough=0.5, metallic=0.0, clearcoat=0.0, spec=0.5, aniso=0.0, sheen=0.0,
        emission=None, strength=0.0, cc_rough=0.03):
    if name in bpy.data.materials:
        return bpy.data.materials[name]
    m = bpy.data.materials.new(name)
    m.use_nodes = True
    b = m.node_tree.nodes["Principled BSDF"]
    b.inputs["Base Color"].default_value = (*color, 1)
    b.inputs["Roughness"].default_value = rough
    b.inputs["Metallic"].default_value = metallic
    b.inputs["Clearcoat"].default_value = clearcoat
    b.inputs["Clearcoat Roughness"].default_value = cc_rough
    b.inputs["Specular"].default_value = spec
    b.inputs["Anisotropic"].default_value = aniso
    b.inputs["Sheen"].default_value = sheen
    if emission:
        b.inputs["Emission"].default_value = (*emission, 1)
        b.inputs["Emission Strength"].default_value = strength
    return m


def nodes_of(m):
    nt = m.node_tree
    return nt, nt.nodes["Principled BSDF"], nt.nodes.new, nt.links.new


def coords(nt, scale=(1, 1, 1), rot=(0, 0, 0), kind="Object", loc=(0, 0, 0)):
    tc = nt.nodes.new("ShaderNodeTexCoord")
    mp = nt.nodes.new("ShaderNodeMapping")
    mp.inputs["Scale"].default_value = scale
    mp.inputs["Rotation"].default_value = rot
    mp.inputs["Location"].default_value = loc
    nt.links.new(tc.outputs[kind], mp.inputs["Vector"])
    return mp.outputs["Vector"]


def add_bump(m, height, strength=0.2, distance=0.001):
    nt, b, new, link = nodes_of(m)
    bump = new("ShaderNodeBump")
    bump.inputs["Strength"].default_value = strength
    bump.inputs["Distance"].default_value = distance
    link(height, bump.inputs["Height"])
    link(bump.outputs["Normal"], b.inputs["Normal"])


def noise(nt, vec, scale, detail=4.0, rough=0.55):
    n = nt.nodes.new("ShaderNodeTexNoise")
    n.inputs["Scale"].default_value = scale
    n.inputs["Detail"].default_value = detail
    n.inputs["Roughness"].default_value = rough
    nt.links.new(vec, n.inputs["Vector"])
    return n


def ramp(nt, fac, stops):
    r = nt.nodes.new("ShaderNodeValToRGB")
    el = r.color_ramp.elements
    el[0].position, el[0].color = stops[0][0], (*stops[0][1], 1)
    el[1].position, el[1].color = stops[-1][0], (*stops[-1][1], 1)
    for pos, col in stops[1:-1]:
        e = el.new(pos)
        e.color = (*col, 1)
    nt.links.new(fac, r.inputs["Fac"])
    return r.outputs["Color"]


def mat_chrome():       return pbr("chrome", (0.86, 0.87, 0.9), rough=0.07, metallic=1.0)
def mat_steel():        return pbr("steel", (0.6, 0.6, 0.62), rough=0.3, metallic=1.0)
def mat_black_metal():  return pbr("black_metal", (0.012, 0.012, 0.014), rough=0.32, metallic=0.85)
def mat_rubber():       return pbr("rubber", (0.01, 0.01, 0.01), rough=0.7)
def mat_black_plastic():return pbr("black_plastic", (0.012, 0.012, 0.013), rough=0.3)
def mat_white_plastic():return pbr("white_plastic", (0.82, 0.8, 0.74), rough=0.22)
def mat_head():         return pbr("drum_head", (0.8, 0.79, 0.75), rough=0.42, spec=0.35)
def mat_hole():         return pbr("hole", (0.0, 0.0, 0.0), rough=1.0, spec=0.0)
def mat_gold():         return pbr("gold_panel", (0.78, 0.58, 0.24), rough=0.32, metallic=1.0, aniso=0.6)
def mat_silver_panel(): return pbr("silver_panel", (0.62, 0.63, 0.65), rough=0.3, metallic=1.0, aniso=0.6)
def mat_leather():      return pbr("leather", (0.015, 0.014, 0.014), rough=0.5, spec=0.4)


def mat_lacquer(name, color):
    return pbr(name, color, rough=0.28, metallic=0.45, clearcoat=1.0)


def mat_brass():
    if "brass" in bpy.data.materials:
        return bpy.data.materials["brass"]
    m = pbr("brass", (0.8, 0.58, 0.22), rough=0.2, metallic=1.0, aniso=0.55)
    nt, b, new, link = nodes_of(m)
    vec = coords(nt)
    w = new("ShaderNodeTexWave")
    w.wave_type, w.rings_direction = "RINGS", "Z"
    w.inputs["Scale"].default_value = 170
    w.inputs["Distortion"].default_value = 1.2
    w.inputs["Detail"].default_value = 2
    link(vec, w.inputs["Vector"])
    add_bump(m, w.outputs["Fac"], 0.12, 0.0006)
    link(ramp(nt, noise(nt, vec, 9).outputs["Fac"], [(0.3, (0.78, 0.56, 0.22)), (0.7, (0.95, 0.76, 0.36))]), b.inputs["Base Color"])
    return m


def mat_tolex():
    if "tolex" in bpy.data.materials:
        return bpy.data.materials["tolex"]
    m = pbr("tolex", (0.012, 0.012, 0.013), rough=0.5, spec=0.45)
    nt, b, new, link = nodes_of(m)
    add_bump(m, noise(nt, coords(nt), 900, 2).outputs["Fac"], 0.35, 0.0006)
    return m


def mat_grille(name, dark, light, scale=420):
    if name in bpy.data.materials:
        return bpy.data.materials[name]
    m = pbr(name, dark, rough=0.95, spec=0.1, sheen=0.4)
    nt, b, new, link = nodes_of(m)
    ch = new("ShaderNodeTexChecker")
    ch.inputs["Scale"].default_value = scale
    ch.inputs["Color1"].default_value = (*dark, 1)
    ch.inputs["Color2"].default_value = (*light, 1)
    link(coords(nt, kind="Generated", scale=(1, 1, 1)), ch.inputs["Vector"])
    link(ch.outputs["Color"], b.inputs["Base Color"])
    add_bump(m, ch.outputs["Fac"], 0.5, 0.0008)
    return m


def mat_wood(name, c1, c2, rough=0.4, clearcoat=0.0, grain=(3, 3, 60), per_object=True):
    if name in bpy.data.materials:
        return bpy.data.materials[name]
    m = pbr(name, c1, rough=rough, clearcoat=clearcoat)
    nt, b, new, link = nodes_of(m)
    n = noise(nt, coords(nt, scale=grain), 6, 6, 0.6)
    col = ramp(nt, n.outputs["Fac"], [(0.3, c1), (0.75, c2)])
    if per_object:   # every plank / slat gets its own slight tint
        info = new("ShaderNodeObjectInfo")
        mix = new("ShaderNodeMixRGB")
        mix.blend_type = "MULTIPLY"
        mix.inputs["Fac"].default_value = 1.0
        link(col, mix.inputs["Color1"])
        link(ramp(nt, info.outputs["Random"], [(0.0, (0.7, 0.7, 0.7)), (1.0, (1.15, 1.1, 1.05))]), mix.inputs["Color2"])
        col = mix.outputs["Color"]
    link(col, b.inputs["Base Color"])
    add_bump(m, n.outputs["Fac"], 0.06, 0.0005)
    return m


def mat_floor():
    m = pbr("floor", (0.3, 0.16, 0.08), rough=0.3, clearcoat=0.25, cc_rough=0.2)
    nt, b, new, link = nodes_of(m)
    vec = coords(nt, rot=(0, 0, radians(90)))
    br = new("ShaderNodeTexBrick")
    br.offset, br.offset_frequency = 0.37, 1
    br.inputs["Color1"].default_value = (0.2, 0.095, 0.04, 1)
    br.inputs["Color2"].default_value = (0.11, 0.05, 0.022, 1)
    br.inputs["Mortar"].default_value = (0.02, 0.01, 0.006, 1)
    br.inputs["Scale"].default_value = 1.0
    br.inputs["Mortar Size"].default_value = 0.0025
    br.inputs["Mortar Smooth"].default_value = 0.3
    br.inputs["Bias"].default_value = -0.1
    br.inputs["Brick Width"].default_value = 60.0
    br.inputs["Row Height"].default_value = 0.13
    link(vec, br.inputs["Vector"])
    grain = noise(nt, coords(nt, scale=(1.2, 40, 1), rot=(0, 0, radians(90))), 5, 8, 0.65)
    mix = new("ShaderNodeMixRGB")
    mix.blend_type = "MULTIPLY"
    mix.inputs["Fac"].default_value = 0.75
    link(br.outputs["Color"], mix.inputs["Color1"])
    link(ramp(nt, grain.outputs["Fac"], [(0.25, (0.45, 0.4, 0.36)), (0.8, (1.0, 1.0, 1.0))]), mix.inputs["Color2"])
    link(mix.outputs["Color"], b.inputs["Base Color"])
    wear = noise(nt, coords(nt, scale=(1, 1, 1)), 1.3, 5, 0.6)
    rr = new("ShaderNodeMapRange")
    rr.inputs["To Min"].default_value, rr.inputs["To Max"].default_value = 0.12, 0.42
    link(wear.outputs["Fac"], rr.inputs["Value"])
    link(rr.outputs["Result"], b.inputs["Roughness"])
    add_bump(m, br.outputs["Fac"], 0.25, 0.0015)
    return m


def mat_wall():
    m = pbr("wall", (0.045, 0.05, 0.06), rough=0.85, spec=0.2)
    nt, b, new, link = nodes_of(m)
    add_bump(m, noise(nt, coords(nt), 160, 3).outputs["Fac"], 0.2, 0.001)
    return m


def mat_fabric(name, color):
    if name in bpy.data.materials:
        return bpy.data.materials[name]
    m = pbr(name, color, rough=1.0, spec=0.05, sheen=0.6)
    nt, b, new, link = nodes_of(m)
    add_bump(m, noise(nt, coords(nt), 1400, 2).outputs["Fac"], 0.5, 0.0008)
    return m


def mat_rug():
    m = pbr("rug", (0.12, 0.02, 0.025), rough=1.0, spec=0.05, sheen=0.8)
    nt, b, new, link = nodes_of(m)
    vec = coords(nt, kind="Generated")
    # border bands: distance to the nearest edge in generated (0..1) coordinates
    sep = new("ShaderNodeSeparateXYZ")
    link(vec, sep.inputs["Vector"])

    def edge(sock):
        a = new("ShaderNodeMath"); a.operation = "SUBTRACT"; a.inputs[1].default_value = 0.5
        link(sock, a.inputs[0])
        c = new("ShaderNodeMath"); c.operation = "ABSOLUTE"
        link(a.outputs[0], c.inputs[0])
        return c.outputs[0]

    mx = new("ShaderNodeMath"); mx.operation = "MAXIMUM"
    link(edge(sep.outputs["X"]), mx.inputs[0])
    link(edge(sep.outputs["Y"]), mx.inputs[1])
    base = ramp(nt, mx.outputs[0], [(0.0, (0.085, 0.012, 0.016)), (0.40, (0.085, 0.012, 0.016)), (0.405, (0.3, 0.22, 0.12)),
                                    (0.415, (0.3, 0.22, 0.12)), (0.42, (0.012, 0.014, 0.03)), (0.475, (0.012, 0.014, 0.03)),
                                    (0.48, (0.25, 0.18, 0.1)), (1.0, (0.25, 0.18, 0.1))])
    # a faded woven motif in the field
    vor = new("ShaderNodeTexVoronoi")
    vor.feature = "F1"
    vor.inputs["Scale"].default_value = 14
    link(vec, vor.inputs["Vector"])
    mix = new("ShaderNodeMixRGB"); mix.blend_type = "MULTIPLY"; mix.inputs["Fac"].default_value = 0.55
    link(base, mix.inputs["Color1"])
    link(ramp(nt, vor.outputs["Distance"], [(0.0, (0.45, 0.4, 0.5)), (0.6, (1.2, 1.1, 1.0))]), mix.inputs["Color2"])
    link(mix.outputs["Color"], b.inputs["Base Color"])
    add_bump(m, noise(nt, coords(nt), 900, 2).outputs["Fac"], 0.8, 0.002)
    return m


# ----------------------------------------------------------------------------- room
ROOM_ASSETS = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "Assets", "room")


def mat_photo(name, folder, tile=2.0, tint=(1, 1, 1), swap=None, rough_scale=1.0, bump=1.0, per_object=False, flat=0.0):
    """A material made from a photographed texture set (colour, roughness and bump maps) in Assets/room.
    `tile` is how many metres one copy of the texture covers. `swap` turns the pattern a quarter turn:
    "xy" for floors, "xz" for walls facing the viewer. `flat` fades the photo towards plain `tint` paint.
    """
    if name in bpy.data.materials:
        return bpy.data.materials[name]
    m = pbr(name, (0.5, 0.5, 0.5), rough=0.5)
    nt, b, new, link = nodes_of(m)
    tc = new("ShaderNodeTexCoord")
    mp = new("ShaderNodeMapping")
    mp.inputs["Scale"].default_value = (1 / tile, 1 / tile, 1 / tile)
    source = tc.outputs["Object"]

    if swap is not None:
        apart, together = new("ShaderNodeSeparateXYZ"), new("ShaderNodeCombineXYZ")
        link(source, apart.inputs["Vector"])
        order = {"xy": ("Y", "X", "Z"), "xz": ("Z", "Y", "X")}[swap]
        for target, axis in zip(("X", "Y", "Z"), order):
            link(apart.outputs[axis], together.inputs[target])
        source = together.outputs["Vector"]

    link(source, mp.inputs["Vector"])
    vec = mp.outputs["Vector"]

    if per_object:   # every board starts somewhere different in the picture, so no two look alike
        info = new("ShaderNodeObjectInfo")
        add = new("ShaderNodeVectorMath")
        add.operation = "ADD"
        link(vec, add.inputs[0])
        link(info.outputs["Location"], add.inputs[1])
        vec = add.outputs["Vector"]

    def image(kind, colour):
        node = new("ShaderNodeTexImage")
        node.image = bpy.data.images.load(os.path.join(ROOM_ASSETS, folder, kind + ".jpg"), check_existing=True)
        node.projection, node.projection_blend = "BOX", 0.2
        if not colour:
            node.image.colorspace_settings.name = "Non-Color"
        link(vec, node.inputs["Vector"])
        return node

    mix = new("ShaderNodeMixRGB")
    mix.blend_type = "MULTIPLY"
    mix.inputs["Fac"].default_value = 1.0
    link(image("diffuse", True).outputs["Color"], mix.inputs["Color1"])
    colour = mix.outputs["Color"]

    if per_object:   # ...and each is a slightly different shade
        info = new("ShaderNodeObjectInfo")
        shade = ramp(nt, info.outputs["Random"], [(0.0, tuple(t * 0.45 for t in tint)), (1.0, tuple(t * 1.25 for t in tint))])
        link(shade, mix.inputs["Color2"])
    else:
        mix.inputs["Color2"].default_value = (*tint, 1)

    if flat > 0:   # mostly plain paint, with just a trace of the photographed surface
        paint = new("ShaderNodeMixRGB")
        paint.inputs["Fac"].default_value = flat
        paint.inputs["Color2"].default_value = (*tint, 1)
        link(colour, paint.inputs["Color1"])
        colour = paint.outputs["Color"]

    link(colour, b.inputs["Base Color"])
    scale = new("ShaderNodeMath")
    scale.operation = "MULTIPLY"
    scale.inputs[1].default_value = rough_scale
    link(image("rough", False).outputs["Color"], scale.inputs[0])
    link(scale.outputs[0], b.inputs["Roughness"])
    normal = new("ShaderNodeNormalMap")
    normal.inputs["Strength"].default_value = bump
    link(image("normal", False).outputs["Color"], normal.inputs["Color"])
    link(normal.outputs["Normal"], b.inputs["Normal"])
    return m


def persian_rug(folder, size, loc, turn=0.0, landscape=False):
    """A carpet photograph laid flat on the floor. The photo's border is cropped off."""
    name = "rug_" + folder
    m = bpy.data.materials.get(name)
    if m is None:
        m = pbr(name, (0.3, 0.1, 0.08), rough=1.0, spec=0.05, sheen=0.5)
        nt, b, new, link = nodes_of(m)
        tc = new("ShaderNodeTexCoord")
        mp = new("ShaderNodeMapping")
        crop = 0.085
        mp.inputs["Scale"].default_value = (1 - 2 * crop, 1 - 2 * crop, 1)
        mp.inputs["Location"].default_value = (crop, crop, 0)
        if landscape:   # the photos are portrait: turn the picture a quarter turn for a wide rug
            mp.inputs["Rotation"].default_value = (0, 0, radians(90))
            mp.inputs["Location"].default_value = (1 - crop, crop, 0)
        link(tc.outputs["Generated"], mp.inputs["Vector"])
        img = new("ShaderNodeTexImage")
        img.image = bpy.data.images.load(os.path.join(ROOM_ASSETS, folder, "carpet.jpg"), check_existing=True)
        img.extension = "EXTEND"
        link(mp.outputs["Vector"], img.inputs["Vector"])
        worn = new("ShaderNodeMixRGB")   # antique silk photographed under museum lights is brighter than a studio rug
        worn.blend_type = "MULTIPLY"
        worn.inputs["Fac"].default_value = 1.0
        worn.inputs["Color2"].default_value = (0.5, 0.4, 0.42, 1)
        faded = new("ShaderNodeHueSaturation")
        faded.inputs["Saturation"].default_value = 0.8
        link(img.outputs["Color"], faded.inputs["Color"])
        link(faded.outputs["Color"], worn.inputs["Color1"])
        link(worn.outputs["Color"], b.inputs["Base Color"])
        add_bump(m, img.outputs["Color"], 0.25, 0.002)
    return box((size[0], size[1], 0.012), (loc[0], loc[1], 0.006), (0, 0, turn), m, bev=0.003, name="rug")


def window(centre, width, height, facing):
    """A control-room window: thick pale-wood frame around dark glass. `facing` is "back", "left" or "right"."""
    trim = mat_wood("window_trim", (0.5, 0.33, 0.16), (0.68, 0.48, 0.25), rough=0.35, clearcoat=0.3, grain=(3, 30, 30), per_object=False)
    glass = pbr("window_glass", (0.012, 0.014, 0.016), rough=0.04, spec=0.9)
    x, y, z = centre
    t, depth = 0.13, 0.16
    with group("window", (x, y, z), (0, 0, {"back": 0, "left": radians(90), "right": radians(-90)}[facing])):
        box((width, 0.04, height), (0, 0.02, 0), m=glass, name="glass")
        for sz in (-1, 1):
            box((width + 2 * t, depth, t), (0, 0, sz * (height + t) / 2), m=trim, bev=0.008)
        for sx in (-1, 1):
            box((t, depth, height), (sx * (width + t) / 2, 0, 0), m=trim, bev=0.008)
        # a glimpse of the dim control room behind: one small warm glow, as from a desk lamp
        box((0.5, 0.01, 0.3), (width * 0.22, 0.045, -height * 0.1),
            m=pbr("control_room_glow", (0.2, 0.12, 0.06), rough=1.0, emission=(1.0, 0.6, 0.3), strength=0.5), name="glow")


def absorber(centre, width, height, facing, cloth):
    """A fabric-wrapped acoustic panel hung on a wall. `facing` is "back", "left" or "right"."""
    x, y, z = centre
    turn = {"back": 0, "left": radians(90), "right": radians(-90)}[facing]
    box((width, 0.07, height), (x, y, z), (0, 0, turn), cloth, bev=0.012, name="absorber")


def diffuser(centre, width, height, sections=3):
    """A wooden acoustic diffuser: pale timber fins of different depths in a frame, as hung on studio walls."""
    import random
    rnd = random.Random(5)
    timber = mat_wood("diffuser", (0.62, 0.47, 0.28), (0.8, 0.66, 0.45), rough=0.45, grain=(30, 30, 3), per_object=True)
    x, y, z = centre
    with group("diffuser", (x, y, z)):
        box((width, 0.03, height), (0, 0.0, 0), m=timber, name="diffuser_back")
        for sz in (-1, 1):
            box((width, 0.2, 0.03), (0, -0.085, sz * (height - 0.03) / 2), m=timber, bev=0.003)
        section = width / sections
        for i in range(sections + 1):
            box((0.03, 0.2, height), (-width / 2 + i * section, -0.085, 0), m=timber, bev=0.003)
        for i in range(sections):
            fin_x = -width / 2 + i * section + 0.05
            while fin_x < -width / 2 + (i + 1) * section - 0.05:
                depth = rnd.choice([0.03, 0.06, 0.1, 0.14, 0.17])
                box((0.035, depth, height - 0.07), (fin_x, -depth / 2, 0), m=timber, name="fin")
                fin_x += 0.062


def track_lights(centre, length, heads=6, aim_z=2.8):
    """A ceiling rail of small spotlights washing the back wall."""
    black = pbr("track_black", (0.012, 0.012, 0.013), rough=0.4, metallic=0.6)
    bulb = pbr("track_bulb", (1, 1, 1), rough=0.3, emission=(1.0, 0.82, 0.6), strength=18.0)
    x, y, z = centre
    tube((x - length / 2, y, z), (x + length / 2, y, z), 0.014, black)
    for i in range(heads):
        hx = x - length / 2 + length * (i + 0.5) / heads
        aim = Vector((hx * 1.25, y + 0.62, aim_z))
        direction = (aim - Vector((hx, y, z - 0.1))).normalized()
        tube((hx, y, z), (hx, y, z - 0.08), 0.006, black, seg=8)
        head = Vector((hx, y, z - 0.1))
        tube(head - direction * 0.07, head + direction * 0.07, 0.045, black, seg=24)
        cyl(0.036, 0.004, head + direction * 0.072, direction.to_track_quat("Z", "Y").to_euler(), bulb, seg=24)
        spot(tuple(head + direction * 0.1), tuple(aim), 110, (1.0, 0.82, 0.62), 62, 0.6, 0.04)


def build_room():
    """A recording studio's live room, kept plain: pale walls, light oak flooring, a wooden diffuser and
    fabric absorbers on the back wall, panels across the upper corners, two control-room windows,
    a track of spotlights, and Persian rugs. Seen straight on from the audience side.
    """
    wall_h, back, side, front = 4.4, 5.6, 6.3, -10.4

    # floor: photographed light planks with a satin finish
    box((18, 17, 0.1), (0, -2, -0.05), m=mat_photo("floor", "raw_plank_wall", tile=3.4, tint=(0.86, 0.64, 0.42), swap="xy",
                                                    rough_scale=0.55, bump=0.35), name="floor")

    paint = mat_photo("plaster", "white_plaster_02", tile=3.0, tint=(0.72, 0.77, 0.82), bump=0.25, flat=0.88)
    box((18, 0.2, wall_h), (0, back + 0.1, wall_h / 2), m=paint, name="back_wall")
    box((0.2, 17, wall_h), (-side - 0.1, -2, wall_h / 2), m=paint, name="left_wall")
    box((0.2, 17, wall_h), (side + 0.1, -2, wall_h / 2), m=paint, name="right_wall")
    box((18, 0.2, wall_h), (0, front, wall_h / 2), m=paint, name="front_wall")
    box((18, 17, 0.2), (0, -2, wall_h + 0.1), m=pbr("ceiling", (0.72, 0.74, 0.76), rough=0.9), name="ceiling")

    skirting = pbr("skirting", (0.6, 0.62, 0.64), rough=0.5)
    box((side * 2, 0.03, 0.14), (0, back - 0.015, 0.07), m=skirting, bev=0.004)
    for sx in (-1, 1):
        box((0.03, 16, 0.14), (sx * (side - 0.015), -2.4, 0.07), m=skirting, bev=0.004)

    # the two control-room windows
    window((-3.9, back - 0.06, 1.4), 2.3, 1.15, "back")
    window((3.9, back - 0.06, 1.4), 2.3, 1.15, "back")

    # sound treatment on the back wall: a timber diffuser in the middle, square absorbers either side
    grey = mat_fabric("absorber_grey", (0.3, 0.31, 0.3))
    oatmeal = mat_fabric("absorber_oatmeal", (0.62, 0.55, 0.42))
    diffuser((0, back - 0.02, 2.5), 3.0, 1.8)
    for sx in (-1, 1):
        absorber((sx * 3.3, back - 0.04, 2.75), 0.95, 0.95, "back", grey)
        absorber((sx * 4.5, back - 0.04, 2.75), 0.95, 0.95, "back", grey)
        # a tall panel across each upper corner
        box((1.25, 0.1, 2.0), (sx * (side - 0.42), back - 0.42, 2.9), (0, 0, sx * radians(-45)), oatmeal, bev=0.012, name="corner_panel")

    for sx, facing in ((-1, "left"), (1, "right")):                   # an evenly spaced run down each side wall
        for i, py in enumerate((3.7, 2.3, 0.9, -0.5, -1.9)):
            absorber((sx * (side - 0.04), py, 2.15), 0.95, 1.5, facing, oatmeal if i % 2 == 0 else grey)

    track_lights((0, back - 0.7, 3.74), 3.4, aim_z=2.6)

    # one large Persian rug in the middle for the kit, and a smaller one to each side
    persian_rug("rug_kashan_b", (4.8, 3.3), (0, 1.5), 0.0, landscape=True)
    persian_rug("rug_kashan_a", (1.9, 2.7), (-3.5, -1.2), radians(5))
    persian_rug("rug_kashan_c", (1.9, 2.7), (3.5, -1.2), radians(-5))


def spot(loc, aim, watts, color=(1.0, 0.8, 0.6), size=55, blend=0.7, radius=0.25):
    d = bpy.data.lights.new("spot", "SPOT")
    d.energy, d.color, d.spot_size, d.spot_blend, d.shadow_soft_size = watts, color, radians(size), blend, radius
    o = bpy.data.objects.new("spot", d)
    o.location = loc
    o.rotation_euler = (Vector(aim) - Vector(loc)).to_track_quat("-Z", "Y").to_euler()
    COLL.objects.link(o)
    return o


def area(loc, aim, watts, size, color=(1, 1, 1)):
    d = bpy.data.lights.new("area", "AREA")
    d.energy, d.color, d.size = watts, color, size
    o = bpy.data.objects.new("area", d)
    o.location = loc
    o.rotation_euler = (Vector(aim) - Vector(loc)).to_track_quat("-Z", "Y").to_euler()
    COLL.objects.link(o)
    return o


def build_lights(sprite_mode):
    """Soft, neutral studio lighting from big ceiling panels; the lamps add the warmth."""
    daylight = (1.0, 0.94, 0.86)
    for x, y, watts in ((-3.0, 2.4, 270), (3.0, 2.4, 270), (0, 2.8, 290), (-3.2, -2.8, 200), (3.2, -2.8, 200), (0, -3.2, 215)):
        area((x, y, 4.25), (x, y, 0), watts, 2.2, daylight)
    area((0, -9.0, 3.2), (0, 0, 1.0), 190, 5.0, daylight)   # gentle fill from the viewer's side
    if sprite_mode:
        spot((-2.4, -4.4, 4.2), (0, 0, 0.6), 700, (1.0, 0.9, 0.78), 50, 0.9, 0.6)   # a little shape on the instrument


# ----------------------------------------------------------------------------- speaker cabinets
def cabinet(w, h, d, grille, loc, piping=True, name="cab", shell=None, corners=None, speakers=0):
    """Open-fronted box: tolex shell with the grille cloth set back inside it.
    `speakers` puts that many speaker cones behind the grille, for grilles you can see through.
    """
    tol = shell or mat_tolex()
    t = 0.022
    with group(name, loc):
        box((w, d, t), (0, 0, h - t / 2), m=tol, bev=0.008)
        box((w, d, t), (0, 0, t / 2 + 0.02), m=tol, bev=0.008)
        for sx in (-1, 1):
            box((t, d, h - 0.02), (sx * (w - t) / 2, 0, h / 2 + 0.01), m=tol, bev=0.008)
        box((w - t, t, h - t), (0, d / 2 - t / 2, h / 2 + 0.01), m=tol)
        box((w - 2 * t, 0.012, h - 2 * t - 0.02), (0, -d / 2 + 0.03, h / 2 + 0.01), m=grille, name="grille")
        if piping:
            pm = pbr("piping", (0.75, 0.72, 0.62), rough=0.4)
            x0, z0, z1, y = (w - 2 * t) / 2 - 0.004, t + 0.024, h - t - 0.004, -d / 2 + 0.024
            for a, b in (((-x0, y, z0), (x0, y, z0)), ((-x0, y, z1), (x0, y, z1)), ((-x0, y, z0), (-x0, y, z1)), ((x0, y, z0), (x0, y, z1))):
                tube(a, b, 0.004, pm, seg=8)
        if speakers:
            dark = pbr("speaker_cone", (0.06, 0.06, 0.065), rough=0.6)
            box((w - 2 * t, 0.01, h - 2 * t - 0.02), (0, -d / 2 + 0.075, h / 2 + 0.01), m=pbr("baffle", (0.006, 0.006, 0.006), rough=0.9), name="baffle")
            radius = min((w - 2 * t) / speakers, h - 2 * t) * 0.44
            for i in range(speakers):
                cx = (i - (speakers - 1) / 2) * (w - 2 * t) / speakers
                cyl(radius, 0.03, (cx, -d / 2 + 0.058, h / 2 + 0.01), (radians(90), 0, 0), dark, r2=radius * 0.3, seg=48, name="cone")
                torus(radius, 0.008, (cx, -d / 2 + 0.046, h / 2 + 0.01), (radians(90), 0, 0), pbr("surround", (0.1, 0.1, 0.1), rough=0.4), seg=48)
                sphere(radius * 0.3, (cx, -d / 2 + 0.07, h / 2 + 0.01), pbr("dust_cap", (0.09, 0.09, 0.095), rough=0.35), (1, 0.35, 1))
        cm = corners or mat_black_metal()
        for sx in (-1, 1):
            for z in (0.02 + 0.02, h - 0.02):
                for y in (-d / 2 + 0.018, d / 2 - 0.018):
                    box((0.05, 0.05, 0.05), (sx * (w / 2 - 0.022), y, z), m=cm, bev=0.012)
            for y in (-d / 2 + 0.06, d / 2 - 0.06):
                cyl(0.022, 0.02, (sx * (w / 2 - 0.07), y, 0.01), m=mat_rubber(), seg=24)


# ----------------------------------------------------------------------------- Archetype Nolly's amps
def mat_covering(name, colour, grain=900, depth=0.35):
    """Textured amp covering (tolex or leather) in any colour."""
    if name in bpy.data.materials:
        return bpy.data.materials[name]
    m = pbr(name, colour, rough=0.62, spec=0.28)
    nt, b, new, link = nodes_of(m)
    add_bump(m, noise(nt, coords(nt), grain, 2).outputs["Fac"], depth, 0.0006)
    return m


def mat_croc():
    """Grey-brown crocodile-embossed covering: irregular raised scales with dark seams between them."""
    if "croc" in bpy.data.materials:
        return bpy.data.materials["croc"]
    m = pbr("croc", (0.06, 0.05, 0.045), rough=0.5, spec=0.35)
    nt, b, new, link = nodes_of(m)
    v = new("ShaderNodeTexVoronoi")
    v.feature = "DISTANCE_TO_EDGE"
    v.inputs["Scale"].default_value = 48
    link(coords(nt, scale=(1.0, 1.0, 0.5)), v.inputs["Vector"])   # scales taller than they are wide
    link(ramp(nt, v.outputs["Distance"], [(0.0, (0.008, 0.007, 0.006)), (0.12, (0.045, 0.039, 0.035)), (1.0, (0.085, 0.076, 0.07))]), b.inputs["Base Color"])
    add_bump(m, ramp(nt, v.outputs["Distance"], [(0.0, (0, 0, 0)), (0.15, (1, 1, 1))]), 0.9, 0.0015)
    return m


def mat_perforated(name, colour, pattern, scale, metallic=0.9, rough=0.4):
    """Sheet metal you can see through: "triangles" is a lattice of angled slots, "dots" a grid of round holes."""
    if name in bpy.data.materials:
        return bpy.data.materials[name]
    m = pbr(name, colour, rough=rough, metallic=metallic)
    nt, b, new, link = nodes_of(m)

    def stripes(angle, sharp):
        w = new("ShaderNodeTexWave")
        w.wave_type, w.bands_direction, w.wave_profile = "BANDS", "X", "SIN"
        w.inputs["Scale"].default_value = scale
        link(coords(nt, rot=(0, radians(angle), 0)), w.inputs["Vector"])   # the sheet stands in the XZ plane
        if not sharp:
            return w.outputs["Fac"]
        gt = new("ShaderNodeMath")
        gt.operation = "GREATER_THAN"
        gt.inputs[1].default_value = 0.8
        link(w.outputs["Fac"], gt.inputs[0])
        return gt.outputs[0]

    def combine(a, c, op):
        n = new("ShaderNodeMath")
        n.operation = op
        link(a, n.inputs[0])
        link(c, n.inputs[1])
        return n.outputs[0]

    if pattern == "triangles":      # metal wherever any of three sets of stripes runs
        solid = combine(combine(stripes(0, True), stripes(60, True), "MAXIMUM"), stripes(120, True), "MAXIMUM")
    else:                           # holes where two crossing waves both peak
        product = combine(stripes(0, False), stripes(90, False), "MULTIPLY")
        lt = new("ShaderNodeMath")
        lt.operation = "LESS_THAN"
        lt.inputs[1].default_value = 0.42
        link(product, lt.inputs[0])
        solid = lt.outputs[0]

    out = [n for n in nt.nodes if n.type == "OUTPUT_MATERIAL"][0]
    clear = new("ShaderNodeBsdfTransparent")
    mix = new("ShaderNodeMixShader")
    link(solid, mix.inputs["Fac"])
    link(clear.outputs["BSDF"], mix.inputs[1])
    link(b.outputs["BSDF"], mix.inputs[2])
    link(mix.outputs["Shader"], out.inputs["Surface"])
    return m


def valve(loc, height, radius):
    """A glowing amplifier valve: a glass envelope around a grey plate and an orange-hot heater."""
    x, y, z = loc
    glass = pbr("valve_glass", (0.5, 0.52, 0.55), rough=0.03, spec=0.9)
    if not glass.node_tree.nodes.get("Transparent BSDF"):
        nt, b, new, link = nodes_of(glass)
        out = [n for n in nt.nodes if n.type == "OUTPUT_MATERIAL"][0]
        clear, mix = new("ShaderNodeBsdfTransparent"), new("ShaderNodeMixShader")
        mix.inputs["Fac"].default_value = 0.22
        link(clear.outputs["BSDF"], mix.inputs[1])
        link(b.outputs["BSDF"], mix.inputs[2])
        link(mix.outputs["Shader"], out.inputs["Surface"])
    cyl(radius, height, (x, y, z + height / 2), m=glass, seg=24, bev=radius * 0.5)
    cyl(radius * 0.55, height * 0.55, (x, y, z + height * 0.42), m=pbr("valve_plate", (0.1, 0.1, 0.11), rough=0.5, metallic=0.8), seg=12)
    cyl(radius * 0.22, height * 0.7, (x, y, z + height * 0.45), m=pbr("valve_heater", (1, 0.4, 0.1), emission=(1.0, 0.38, 0.08), strength=30), seg=8)
    cyl(radius * 1.05, 0.012, (x, y, z + 0.006), m=mat_black_plastic(), seg=24)


def pointer_knob(loc, colour):
    """A "chicken-head" knob: a round base with a tapering pointer, turned to a different angle each time."""
    x, y, z = loc
    turn = radians(-140 + (hash((round(x, 3), round(z, 3))) % 280))
    with group("knob", (x, y, z), (0, turn, 0)):
        cyl(0.0115, 0.012, (0, -0.006, 0), (radians(90), 0, 0), colour, seg=24)
        box((0.009, 0.011, 0.03), (0, -0.0125, 0.006), m=colour, bev=0.003)


def round_knob(loc, colour):
    x, y, z = loc
    cyl(0.0125, 0.016, (x, y - 0.008, z), (radians(90), 0, 0), colour, r2=0.011, seg=32)
    box((0.0016, 0.001, 0.009), (x, y - 0.0165, z + 0.005), m=pbr("knob_line", (0.8, 0.8, 0.8), rough=0.4))


NOLLY = {   # how each of the plugin's four amps is finished
    "clean":  dict(width=0.66, height=0.26, knobs=6, toggle=True),
    "crunch": dict(width=0.66, height=0.25, knobs=8, toggle=True),
    "rhythm": dict(width=0.66, height=0.25, knobs=8, toggle=False),
    "lead":   dict(width=0.58, height=0.215, knobs=6, toggle=False),
}


def nolly_head(kind):
    """One of Archetype Nolly's four amp heads, modelled from the plugin's own pictures of them."""
    spec = NOLLY[kind]
    w, h, d, t = spec["width"], spec["height"], 0.23, 0.018
    chrome, black = mat_chrome(), mat_black_metal()
    shell = {"clean": mat_croc(),
             "crunch": mat_covering("cream_covering", (0.62, 0.58, 0.5), 700, 0.25),
             "rhythm": mat_covering("black_covering", (0.014, 0.014, 0.015), 600, 0.5),
             "lead": pbr("black_chassis", (0.016, 0.016, 0.017), rough=0.45, metallic=0.7)}[kind]
    panel = {"clean": pbr("panel_grey", (0.05, 0.05, 0.052), rough=0.4, metallic=0.7),
             "crunch": pbr("panel_dark", (0.02, 0.02, 0.022), rough=0.4, metallic=0.7),
             "rhythm": pbr("panel_cream", (0.66, 0.62, 0.53), rough=0.45),
             "lead": pbr("panel_black", (0.02, 0.02, 0.021), rough=0.4, metallic=0.8)}[kind]
    corner = {"clean": black, "crunch": chrome, "rhythm": chrome, "lead": None}[kind]
    panel_h = h * (0.3 if kind != "lead" else 0.34)
    front = -d / 2

    with group("nolly_head_" + kind, (0, 0, 0.022)):
        soften = 0.008 if kind != "lead" else 0.003
        box((w, d, t), (0, 0, h - t / 2), m=shell, bev=soften)
        box((w, d, t), (0, 0, t / 2), m=shell, bev=soften)
        for sx in (-1, 1):
            box((t, d, h), (sx * (w - t) / 2, 0, h / 2), m=shell, bev=soften)
        box((w - t, t, h - t), (0, d / 2 - t / 2, h / 2), m=shell)

        # control panel across the bottom of the front
        box((w - 2 * t, 0.012, panel_h), (0, front + 0.024, t + panel_h / 2), m=panel, bev=0.001, name="panel")
        knob_z, y = t + panel_h * 0.46, front + 0.018
        count = spec["knobs"]
        x0, x1 = -w * 0.27, w * 0.26
        for i in range(count):
            x = x0 + (x1 - x0) * i / (count - 1)
            if kind == "lead":
                round_knob((x, y, knob_z), pbr("knob_black_metal", (0.03, 0.03, 0.032), rough=0.3, metallic=0.9))
            else:
                pointer_knob((x, y, knob_z), mat_white_plastic() if kind == "clean" else mat_black_plastic())
        if spec["toggle"]:
            cyl(0.006, 0.006, (x0 - 0.045, y, knob_z), (radians(90), 0, 0), chrome, seg=16)
            tube((x0 - 0.045, y, knob_z), (x0 - 0.045, y - 0.016, knob_z + 0.006), 0.0025, chrome, seg=8)
        # input jack with a lead plugged in, and the red power rocker
        jack_x = -w / 2 + t + 0.035
        cyl(0.008, 0.01, (jack_x, y, knob_z), (radians(90), 0, 0), chrome, seg=16)
        cable([(jack_x, y - 0.012, knob_z), (jack_x - 0.02, y - 0.05, knob_z - 0.02), (jack_x - 0.09, y - 0.07, 0.0), (jack_x - 0.2, y - 0.05, -0.02)], 0.004, mat_rubber())
        box((0.024, 0.008, 0.034), (w * 0.34, y - 0.002, knob_z), m=pbr("rocker", (0.5, 0.01, 0.008), rough=0.2, emission=(1.0, 0.02, 0.01), strength=0.9), bev=0.002, name="rocker")
        box((0.03, 0.006, 0.04), (w * 0.34, y + 0.001, knob_z), m=mat_black_plastic(), bev=0.002)

        # the upper front: plain covering on the clean amp, a see-through grille with glowing valves on the others
        upper_h, upper_z = h - 2 * t - panel_h, t + panel_h + (h - 2 * t - panel_h) / 2
        if kind == "clean":
            box((w - 2 * t, 0.012, upper_h), (0, front + 0.03, upper_z), m=shell, name="face")
        else:
            grille = {"crunch": lambda: mat_perforated("grille_white", (0.75, 0.74, 0.7), "triangles", 13, metallic=0.2, rough=0.5),
                      "rhythm": lambda: mat_perforated("grille_black", (0.02, 0.02, 0.021), "triangles", 13, metallic=0.6),
                      "lead": lambda: mat_perforated("mesh_black", (0.022, 0.022, 0.024), "dots", 32, metallic=0.8)}[kind]()
            box((w - 2 * t, 0.003, upper_h), (0, front + 0.02, upper_z), m=grille, name="grille")
            box((w - 2 * t, 0.004, upper_h), (0, d / 2 - t - 0.004, upper_z), m=pbr("chassis_back", (0.01, 0.01, 0.01), rough=0.9), name="liner")
            box((w - 2 * t, d - 2 * t - 0.03, 0.006), (0, 0.012, t + panel_h + 0.003), m=pbr("chassis", (0.3, 0.3, 0.31), rough=0.35, metallic=1.0), name="chassis")
            base = t + panel_h + 0.006
            for i in range(4):
                valve(((i - 1.5) * w * 0.13, -0.01, base), upper_h * 0.8, 0.02)
            for i in range(3):
                valve(((i - 1) * w * 0.13 + (0.2 * w if kind != "lead" else 0), 0.045, base), upper_h * 0.5, 0.011)

        # handle
        if kind == "lead":
            for sx in (-1, 1):
                tube((sx * 0.12, 0, h), (sx * 0.12, 0, h + 0.05), 0.004, chrome, seg=10)
            tube((-0.12, 0, h + 0.05), (0.12, 0, h + 0.05), 0.004, chrome, seg=10)
        else:
            strap = {"clean": mat_leather(), "crunch": pbr("tan_leather", (0.3, 0.13, 0.06), rough=0.5), "rhythm": mat_leather()}[kind]
            box((0.24, 0.03, 0.01), (0, 0, h + 0.014), m=strap, bev=0.004, name="handle")
            for sx in (-1, 1):
                box((0.04, 0.036, 0.014), (sx * 0.13, 0, h + 0.006), m=chrome, bev=0.003)

        if corner is not None:
            for sx in (-1, 1):
                for z in (0.012, h - 0.012):
                    for cy in (front + 0.014, d / 2 - 0.014):
                        box((0.036, 0.036, 0.036), (sx * (w / 2 - 0.014), cy, z), m=corner, bev=0.01)
        for sx in (-1, 1):
            for cy in (front + 0.05, d / 2 - 0.05):
                cyl(0.022, 0.022, (sx * (w / 2 - 0.09), cy, -0.011), m=mat_rubber(), seg=24)


def nolly_cab(kind):
    """The 2x12 speaker cabinet that goes under each of Archetype Nolly's heads."""
    shell = {"clean": mat_croc(),
             "crunch": mat_covering("cream_covering", (0.62, 0.58, 0.5), 700, 0.25),
             "rhythm": mat_covering("black_covering", (0.014, 0.014, 0.015), 600, 0.5),
             "lead": mat_covering("black_covering", (0.014, 0.014, 0.015), 600, 0.5)}[kind]
    if kind == "crunch":     # a grey basket-weave cloth
        cabinet(0.74, 0.5, 0.34, mat_grille("grille_weave", (0.03, 0.03, 0.032), (0.3, 0.3, 0.31), scale=70), (0, 0, 0), piping=False,
                shell=shell, corners=mat_chrome())
    elif kind == "rhythm":   # plain black cloth
        cabinet(0.74, 0.5, 0.34, mat_grille("grille_black_cloth", (0.004, 0.004, 0.005), (0.022, 0.022, 0.024)), (0, 0, 0), piping=False,
                shell=shell, corners=mat_chrome())
    else:                    # clean and lead: black steel mesh you can see the speakers through
        cabinet(0.74, 0.5, 0.34, mat_perforated("cab_mesh", (0.02, 0.02, 0.022), "dots", 24, metallic=0.8), (0, 0, 0), piping=False,
                shell=shell, corners=mat_chrome() if kind == "rhythm" else None, speakers=2)


# ----------------------------------------------------------------------------- Darkglass Ultimate
def darkglass_cab(kind):
    """The bass cabinets in Darkglass Ultimate, from the plugin's own pictures: black, with a black steel mesh
    you can just see the speakers through and a round silver badge in the top corner. "2x10" is a pair of
    2x10s stacked (as the plugin shows them); "8x10" is one tall cabinet.
    """
    shell = mat_covering("dg_covering", (0.012, 0.012, 0.013), 520, 0.45)
    mesh = mat_perforated("dg_mesh", (0.011, 0.011, 0.012), "dots", 24, metallic=0.55, rough=0.42)   # black, not bare steel: it must not pick up the room's warm light
    cone = pbr("dg_cone", (0.05, 0.05, 0.055), rough=0.6)
    surround = pbr("dg_surround", (0.085, 0.085, 0.09), rough=0.4)
    cap = pbr("dg_cap", (0.075, 0.075, 0.08), rough=0.35)
    silver = pbr("dg_badge", (0.7, 0.7, 0.72), rough=0.22, metallic=1.0)
    t = 0.022

    def one(w, h, d, z, rows, cols):
        cabinet(w, h, d, mesh, (0, 0, z), piping=False, name="dg_cab", shell=shell, corners=mat_steel())
        with group("dg_speakers", (0, 0, z)):
            box((w - 2 * t, 0.01, h - 2 * t - 0.02), (0, -d / 2 + 0.075, h / 2 + 0.01), m=pbr("baffle", (0.006, 0.006, 0.006), rough=0.9), name="baffle")
            cell_w, cell_h = (w - 2 * t) / cols, (h - 2 * t - 0.02) / rows
            radius = min(cell_w, cell_h) * 0.45
            for r in range(rows):
                for c in range(cols):
                    cx = (c - (cols - 1) / 2) * cell_w
                    cz = h / 2 + 0.01 + (r - (rows - 1) / 2) * cell_h
                    cyl(radius, 0.03, (cx, -d / 2 + 0.058, cz), (radians(90), 0, 0), cone, r2=radius * 0.3, seg=48, name="cone")
                    torus(radius, 0.008, (cx, -d / 2 + 0.046, cz), (radians(90), 0, 0), surround, seg=48)
                    sphere(radius * 0.3, (cx, -d / 2 + 0.07, cz), cap, (1, 0.35, 1))
            # the maker's medallion, proud of the mesh in the top right corner
            bx, bz = w / 2 - t - 0.062, h - t - 0.062
            cyl(0.036, 0.008, (bx, -d / 2 + 0.022, bz), (radians(90), 0, 0), silver, seg=40, name="badge")
            torus(0.036, 0.004, (bx, -d / 2 + 0.017, bz), (radians(90), 0, 0), silver, seg=40)
            torus(0.02, 0.003, (bx, -d / 2 + 0.017, bz), (radians(90), 0, 0), mat_black_metal(), seg=32)

    if kind == "2x10":
        one(0.62, 0.46, 0.36, 0.0, 1, 2)
        one(0.62, 0.46, 0.36, 0.46, 1, 2)
    else:
        one(0.66, 1.22, 0.40, 0.0, 4, 2)


def darkglass_pedal(kind):
    """The plugin's preamp pedal: the black Microtubes B7K Ultra or the silver Vintage Ultra. It is made about
    twice life size and stood leaning back on the cabinet so that it can be made out from across the room
    (a pedal lying flat at its real size would be a speck).
    """
    w, d, h = 0.26, 0.2, 0.066
    lean = radians(64)
    body = pbr("dg_body", (0.62, 0.62, 0.64), rough=0.2, metallic=1.0)
    face = (pbr("dg_face_black", (0.014, 0.014, 0.016), rough=0.34, metallic=0.55) if kind == "b7k"
            else pbr("dg_face_silver", (0.6, 0.6, 0.61), rough=0.3, metallic=0.95, aniso=0.5))
    mark = pbr("dg_mark", (0.85, 0.85, 0.85) if kind == "b7k" else (0.05, 0.05, 0.055), rough=0.4)
    knob = pbr("dg_knob", (0.012, 0.012, 0.013), rough=0.28, spec=0.6)
    chrome = mat_chrome()
    led = pbr("dg_led", (0.08, 0.22, 1.0), rough=0.15, clearcoat=1.0)
    top = h * 0.74

    # something to lean against: a low black block behind it
    box((w * 0.7, 0.06, d * math.sin(lean) * 0.55), (0, d * math.cos(lean) * 0.5 + 0.05, d * math.sin(lean) * 0.275), m=mat_black_metal(), bev=0.004, name="rest")

    with group("dg_pedal_" + kind, (0, 0, d / 2 * math.sin(lean) + 0.004), (lean, 0, 0)):
        box((w, d, top), (0, 0, top / 2), m=body, bev=0.012, name="body")
        box((w - 0.016, d - 0.016, 0.004), (0, 0, top + 0.002), m=face, bev=0.001, name="face")
        for row, y in enumerate((0.058, 0.004)):                 # two rows of four knobs
            for i, x in enumerate((-0.09, -0.032, 0.032, 0.09)):
                turn = radians(-130 + ((i * 97 + row * 61) % 260))
                with group("knob", (x, y, top + 0.004), (0, 0, turn)):
                    cyl(0.021, 0.022, (0, 0, 0.011), m=knob, r2=0.018, seg=32)
                    box((0.003, 0.016, 0.002), (0, 0.009, 0.0225), m=pbr("knob_line", (0.85, 0.85, 0.85), rough=0.4))
        for sx in (-1, 1):                                       # the small switches between the knobs
            for y in (0.036, -0.014):
                cyl(0.008, 0.004, (sx * 0.061, y, top + 0.006), m=chrome, seg=6)
                cyl(0.003, 0.016, (sx * 0.061, y + 0.003, top + 0.016), (radians(18), 0, 0), chrome, seg=10)
            sphere(0.006, (sx * 0.09, -0.04, top + 0.006), led)
            cyl(0.022, 0.006, (sx * 0.09, -0.07, top + 0.007), m=chrome, seg=6)      # footswitch: a hex nut, then the button
            cyl(0.015, 0.02, (sx * 0.09, -0.07, top + 0.016), m=chrome, seg=24, bev=0.003)
        box((0.12, 0.006, 0.001), (0, -0.064, top + 0.0045), m=mark, name="lettering")   # where the name is printed
        box((0.07, 0.003, 0.001), (0, -0.076, top + 0.0045), m=mark, name="lettering2")


# ----------------------------------------------------------------------------- Tone King Imperial MKII
TONE_KING = {   # shell colour, control panel colour, and the two threads of the grille cloth, for each of the plugin's colours
    "turquoise": dict(shell=(0.008, 0.2, 0.21), panel=(0.006, 0.12, 0.13), cloth=((0.01, 0.07, 0.08), (0.3, 0.32, 0.32))),
    "red":       dict(shell=(0.25, 0.012, 0.012), panel=(0.14, 0.008, 0.008), cloth=((0.09, 0.012, 0.012), (0.3, 0.29, 0.28))),
    "brown":     dict(shell=(0.055, 0.026, 0.013), panel=(0.03, 0.018, 0.011), cloth=((0.03, 0.03, 0.03), (0.32, 0.32, 0.31))),
    "cream":     dict(shell=(0.5, 0.47, 0.39), panel=(0.03, 0.018, 0.011), cloth=((0.012, 0.01, 0.007), (0.11, 0.09, 0.055))),
}


def tone_king(colour):
    """The Tone King Imperial MKII combo in one of the plugin's four colours, modelled from the plugin's pictures:
    a coloured shell, a pale front frame around striped grille cloth, and a control panel of cream pointer knobs.
    """
    spec = TONE_KING[colour]
    w, h, d, t = 0.6, 0.5, 0.26, 0.02
    shell = mat_covering("tk_shell_" + colour, spec["shell"], 800, 0.3)
    frame = mat_covering("tk_frame", (0.5, 0.47, 0.39), 800, 0.3)
    panel = pbr("tk_panel_" + colour, spec["panel"], rough=0.35, metallic=0.5)
    cloth = mat_grille("tk_cloth_" + colour, spec["cloth"][0], spec["cloth"][1], scale=150)
    cream = pbr("tk_knob", (0.72, 0.68, 0.52), rough=0.3)
    chrome = mat_chrome()
    front = -d / 2
    panel_h, panel_z = 0.075, h - t - 0.012 - 0.0375

    with group("tone_king_" + colour, (0, 0, 0.02)):
        # shell
        box((w, d, t), (0, 0, h - t / 2), m=shell, bev=0.012)
        box((w, d, t), (0, 0, t / 2), m=shell, bev=0.012)
        for sx in (-1, 1):
            box((t, d, h), (sx * (w - t) / 2, 0, h / 2), m=shell, bev=0.012)
        box((w - t, t, h - t), (0, d / 2 - t / 2, h / 2), m=shell)

        # control panel across the top of the front
        box((w - 2 * t - 0.012, 0.01, panel_h), (0, front + 0.02, panel_z), m=panel, bev=0.002, name="panel")
        y = front + 0.014
        for x in (-0.2, -0.165, -0.13, -0.06, -0.025, 0.01, 0.06, 0.11, 0.145):   # lead x3, rhythm x3, reverb, tremolo x2
            pointer_knob((x, y, panel_z - 0.004), cream)
        cyl(0.005, 0.006, (-0.095, y, panel_z), (radians(90), 0, 0), chrome, seg=16)                      # channel switch
        tube((-0.095, y, panel_z), (-0.095, y - 0.014, panel_z + 0.005), 0.002, chrome, seg=8)
        sphere(0.011, (0.245, y - 0.004, panel_z), pbr("tk_jewel", (0.9, 0.9, 0.88), rough=0.1, emission=(1, 0.97, 0.9), strength=2.5))
        cyl(0.014, 0.006, (0.245, y, panel_z), (radians(90), 0, 0), chrome, seg=24)
        box((0.07, 0.002, 0.014), (0.195, y - 0.001, panel_z + 0.006), m=pbr("tk_script", (0.75, 0.72, 0.62), rough=0.4), name="name_plate")
        jack_x = -0.255
        cyl(0.007, 0.01, (jack_x, y, panel_z), (radians(90), 0, 0), chrome, seg=16)
        cable([(jack_x, y - 0.012, panel_z), (jack_x, y - 0.045, panel_z - 0.06), (jack_x - 0.01, y - 0.055, 0.1), (jack_x - 0.05, y - 0.09, -0.015), (jack_x - 0.2, y - 0.05, -0.018)], 0.004, mat_rubber())

        # the pale front frame, with the grille cloth set into it
        top, bottom, side = panel_z - panel_h / 2 - 0.004, t, 0.045
        fy = front + 0.016
        box((w - 2 * t, 0.014, 0.03), (0, fy, top - 0.015), m=frame, bev=0.004)                             # under the panel
        box((w - 2 * t, 0.014, 0.035), (0, fy, bottom + 0.0175), m=frame, bev=0.004)
        for sx in (-1, 1):
            box((side, 0.014, top - bottom - 0.065), (sx * (w / 2 - t - side / 2), fy, (top - 0.03 + bottom + 0.035) / 2), m=frame, bev=0.004)   # between the two, not overlapping them
        box((w - 2 * t - 2 * side + 0.01, 0.01, top - bottom - 0.055), (0, fy + 0.008, (top + bottom) / 2), m=cloth, name="grille")

        # strap handle and feet
        box((0.2, 0.028, 0.01), (0, 0, h + 0.016), m=mat_leather(), bev=0.004, name="handle")
        for sx in (-1, 1):
            box((0.045, 0.034, 0.014), (sx * 0.115, 0, h + 0.006), m=chrome, bev=0.003)
            for cy in (front + 0.05, d / 2 - 0.05):
                cyl(0.02, 0.02, (sx * (w / 2 - 0.07), cy, -0.01), m=mat_rubber(), seg=24)


# ----------------------------------------------------------------------------- instruments
def guitar_on_stand(model):
    """A downloaded guitar or bass leaning on a tubular stand, centred on the origin."""
    bm, foam = mat_black_metal(), mat_rubber()
    length = models.LIBRARY[model]["length"]
    lean = radians(-9)
    with group("guitar", (0, -0.01, 0.2), (lean, 0, 0)) as holder:
        models.load(model, holder)
    # tripod base, a yoke under the body and a cradle behind the neck
    hub = Vector((0, 0.1, 0.36))
    top_z = 0.2 + length * 0.66 * cos(lean)
    tube(hub + Vector((0, 0, -0.06)), (0, 0.1 + 0.16 * (top_z - 0.36), top_z), 0.011, bm)
    for foot in ((-0.26, -0.13, 0.012), (0.26, -0.13, 0.012), (0, 0.42, 0.012)):
        tube(hub, foot, 0.011, bm)
        sphere(0.016, foot, foam)
    tube((-0.11, 0.07, 0.25), (0.11, 0.07, 0.25), 0.01, bm)
    tube((0, 0.07, 0.25), hub, 0.01, bm)
    for sx in (-1, 1):
        tube((sx * 0.11, 0.07, 0.25), (sx * 0.11, -0.08, 0.185), 0.012, foam)
        tube((sx * 0.11, -0.08, 0.185), (sx * 0.11, -0.095, 0.225), 0.012, foam)
    ny = 0.1 + 0.16 * (top_z - 0.36)
    for sx in (-1, 1):
        tube((0, ny, top_z), (sx * 0.035, ny - 0.03, top_z), 0.009, foam)
        tube((sx * 0.035, ny - 0.03, top_z), (sx * 0.035, ny - 0.085, top_z + 0.01), 0.009, foam)


def drum_kit(model):
    with group("kit", (0, 0, 0)) as holder:   # no rug of its own: the room has one where the kit usually stands
        models.load(model, holder)


# name -> (builder, frame width, frame height, height the camera aims at), all in metres
# name -> (builder, frame width, frame height, height the camera aims at[, stands on the floor]), all in metres.
# Frames leave about half a metre of floor in front of the instrument for its shadow and reflection.
TARGETS = {
    "guitar_strat":     (lambda: guitar_on_stand("strat"),   0.9, 1.9, 0.48),
    "guitar_lespaul":   (lambda: guitar_on_stand("lespaul"), 0.9, 1.9, 0.48),
    "guitar_es335":     (lambda: guitar_on_stand("es335"),   0.9, 1.9, 0.48),
    "guitar_acoustic":  (lambda: guitar_on_stand("acoustic"), 0.9, 1.9, 0.48),
    "bass_pjbass":      (lambda: guitar_on_stand("pjbass"),  0.9, 2.1, 0.56),
    "bass_pbass":       (lambda: guitar_on_stand("pbass"),   0.9, 2.1, 0.56),
    "bass_ric4001":     (lambda: guitar_on_stand("ric4001"), 0.9, 2.1, 0.56),
    # Archetype Nolly's four amps: each head is rendered alone (it stands on its cab, not the floor) and each cab on the floor
    "nolly_head_clean":  (lambda: nolly_head("clean"),  0.9, 0.5, 0.14, False),
    "nolly_head_crunch": (lambda: nolly_head("crunch"), 0.9, 0.5, 0.14, False),
    "nolly_head_rhythm": (lambda: nolly_head("rhythm"), 0.9, 0.5, 0.14, False),
    "nolly_head_lead":   (lambda: nolly_head("lead"),   0.9, 0.5, 0.14, False),
    "nolly_cab_clean":   (lambda: nolly_cab("clean"),   1.1, 1.25, 0.2),
    "nolly_cab_crunch":  (lambda: nolly_cab("crunch"),  1.1, 1.25, 0.2),
    "nolly_cab_rhythm":  (lambda: nolly_cab("rhythm"),  1.1, 1.25, 0.2),
    "nolly_cab_lead":    (lambda: nolly_cab("lead"),    1.1, 1.25, 0.2),
    # Darkglass Ultimate: its two cabinets, and its two preamp pedals (each stands on the cabinet, not the floor)
    "darkglass_cab_2x10":   (lambda: darkglass_cab("2x10"), 1.1, 1.7, 0.42),
    "darkglass_cab_8x10":   (lambda: darkglass_cab("8x10"), 1.1, 2.0, 0.56),
    "darkglass_pedal_b7k":  (lambda: darkglass_pedal("b7k"), 0.5, 0.42, 0.1, False),
    "darkglass_pedal_vdu":  (lambda: darkglass_pedal("vdu"), 0.5, 0.42, 0.1, False),
    # the Tone King Imperial MKII combo, in each colour the plugin offers
    "toneking_turquoise": (lambda: tone_king("turquoise"), 1.0, 1.25, 0.2),
    "toneking_red":       (lambda: tone_king("red"),       1.0, 1.25, 0.2),
    "toneking_brown":     (lambda: tone_king("brown"),     1.0, 1.25, 0.2),
    "toneking_cream":     (lambda: tone_king("cream"),     1.0, 1.25, 0.2),
    "drums_blue":       (lambda: drum_kit("drums_blue"),     3.2, 2.5, 0.62),
    "drums_black":      (lambda: drum_kit("drums_black"),    3.2, 2.5, 0.62),
    "keys":             (lambda: models.load("keys"),        2.0, 1.6, 0.4),
    "vocals":           (lambda: models.load("mic"),         1.3, 2.3, 0.72),
}

SHADOW_STRENGTH = 0.85     # how dark a fully shadowed patch of floor gets
REFLECTION = 0.3           # how much of the instrument the polished floor mirrors


# ----------------------------------------------------------------------------- render setup
import json
import numpy as np

sprite_mode = TARGET != "room"
build_room()
room_parts = [o for o in bpy.data.objects if o.type in ("MESH", "CURVE")]
build_lights(sprite_mode)

if sprite_mode:   # the room is never seen in the cut-outs: it only lights them and shows up in their reflections
    for o in room_parts:
        o.visible_camera = False
lights = [o for o in scene.objects if o.type == "LIGHT"]

cam_data = bpy.data.cameras.new("cam")
cam = bpy.data.objects.new("cam", cam_data)
COLL.objects.link(cam)
scene.camera = cam
cam_data.clip_end = 200

if sprite_mode:
    builder, W, H, look_h = TARGETS[TARGET][:4]
    on_floor = len(TARGETS[TARGET]) < 5 or TARGETS[TARGET][4]   # things that sit on something else get no floor shadow
    existing = set(bpy.data.objects)
    builder()
    subject = [o for o in bpy.data.objects if o not in existing and o.type in ("MESH", "CURVE")]
    aim = Vector((0, 0, look_h))
    direction = Vector((0, -cos(SPRITE_ELEVATION), sin(SPRITE_ELEVATION)))
    cam.location = aim + direction * 40
    cam.rotation_euler = (-direction).to_track_quat("-Z", "Y").to_euler()
    cam_data.type, cam_data.ortho_scale = "ORTHO", max(W, H)
    res = (round(W * SPRITE_PX_PER_M), round(H * SPRITE_PX_PER_M))
    anchor_y = 0.5 + look_h * cos(SPRITE_ELEVATION) / H
    print("SPRITE %s metresWide=%.3f anchorY=%.4f" % (TARGET, W, anchor_y))
else:
    cam.location = CAM_POS
    cam.rotation_euler = (CAM_AIM - CAM_POS).to_track_quat("-Z", "Y").to_euler()
    cam_data.lens, cam_data.sensor_width = CAM_LENS, 36.0
    res = ROOM_RES
    d = CAM_AIM - CAM_POS
    print("ROOM pitch=%.5f camHeight=%.3f focalOverHeight=%.5f" % (math.atan2(-d.z, d.y), CAM_POS.z, CAM_LENS / 36.0 * res[0] / res[1]))

scene.render.engine = "CYCLES"
scene.render.resolution_x, scene.render.resolution_y = res
scene.render.resolution_percentage = round(100 * RES_SCALE)
scene.cycles.use_denoising = True
scene.cycles.max_bounces = 6
scene.cycles.caustics_reflective = scene.cycles.caustics_refractive = False
scene.view_settings.view_transform = "Filmic"
scene.view_settings.look = "Medium High Contrast"
scene.view_settings.exposure = 0.0

if DEVICE == "GPU":
    prefs = bpy.context.preferences.addons["cycles"].preferences
    prefs.compute_device_type = "METAL"
    prefs.get_devices()
    for dev in prefs.devices:
        dev.use = dev.type == "METAL"
    scene.cycles.device = "GPU"

world = bpy.data.worlds.new("world")
world.use_nodes = True
background = world.node_tree.nodes["Background"].inputs["Color"]
background.default_value = (0.01, 0.011, 0.014, 1)
scene.world = world


def render(path, samples, transparent=False, exr=False):
    settings = scene.render.image_settings
    if exr:
        settings.file_format, settings.color_mode, settings.color_depth = "OPEN_EXR", "RGB", "32"
    elif path.lower().endswith(".jpg"):
        settings.file_format, settings.color_mode, settings.quality = "JPEG", "RGB", 93
    else:
        settings.file_format, settings.color_mode, settings.color_depth = "PNG", "RGBA" if transparent else "RGB", "8"
    scene.render.film_transparent = transparent
    scene.cycles.samples = samples
    scene.render.filepath = path
    bpy.ops.render.render(write_still=True)


def pixels(path):
    image = bpy.data.images.load(path)
    w, h = image.size
    data = np.array(image.pixels[:], dtype=np.float32).reshape(h, w, 4)
    bpy.data.images.remove(image)
    os.remove(path)
    return data


if not sprite_mode:
    render(OUT, SAMPLES)
else:
    tmp = OUT + ".pass_"
    matte = box((14, 14, 0.002), (0, 0, 0.001), m=pbr("matte", (0.8, 0.8, 0.8), rough=1.0, spec=0.0), name="matte_floor")

    # 1. the instrument on its own
    matte.hide_render = True
    render(tmp + "beauty.png", SAMPLES, transparent=True)

    if on_floor:
        # 2 + 3. a plain floor with and without the instrument standing on it: the difference is its shadow
        matte.hide_render = False
        for o in subject:
            o.visible_camera = False
        render(tmp + "lit.exr", max(32, SAMPLES // 2), exr=True)
        for o in subject:
            o.hide_render = True
        render(tmp + "bare.exr", max(32, SAMPLES // 2), exr=True)

        # 4. a mirror floor that can see nothing but the instrument: its reflection
        for o in subject:
            o.hide_render = False
        for o in room_parts + lights:
            o.visible_glossy = False
        background.default_value = (0, 0, 0, 1)
        bsdf = matte.data.materials[0].node_tree.nodes["Principled BSDF"]
        bsdf.inputs["Metallic"].default_value = 1.0
        bsdf.inputs["Roughness"].default_value = 0.12
        bsdf.inputs["Base Color"].default_value = (1, 1, 1, 1)
        render(tmp + "mirror.png", max(32, SAMPLES // 2))

    beauty = pixels(tmp + "beauty.png")
    shadow = refl_a = np.zeros(beauty.shape[:2], dtype=np.float32)
    refl_c = np.zeros((*beauty.shape[:2], 3), dtype=np.float32)

    if on_floor:
        lum = lambda a: a[..., 0] * 0.2126 + a[..., 1] * 0.7152 + a[..., 2] * 0.0722
        lit, bare = lum(pixels(tmp + "lit.exr")), lum(pixels(tmp + "bare.exr"))
        shadow = np.where(bare > 1e-3, 1.0 - lit / np.maximum(bare, 1e-3), 0.0)
        shadow = np.clip((shadow - 0.03) / 0.97, 0.0, 1.0) * SHADOW_STRENGTH
        mirror = pixels(tmp + "mirror.png")[..., :3]
        peak = mirror.max(axis=2)
        refl_a = np.clip(peak * REFLECTION, 0.0, 1.0)
        refl_c = mirror / np.maximum(peak, 1e-4)[..., None]

    # stack the layers: reflection over shadow, then the instrument on top
    under_a = refl_a + shadow * (1 - refl_a)
    under_c = refl_c * (refl_a / np.maximum(under_a, 1e-5))[..., None]
    ba = beauty[..., 3]
    out_a = ba + under_a * (1 - ba)
    out_c = (beauty[..., :3] * ba[..., None] + under_c * (under_a * (1 - ba))[..., None]) / np.maximum(out_a, 1e-5)[..., None]

    # fade the floor layers out towards the picture's borders so no rectangle shows in the app
    h, w = out_a.shape
    m = max(8, int(min(w, h) * 0.06))
    fx = np.clip(np.minimum(np.arange(w), np.arange(w)[::-1]) / m, 0, 1)
    fy = np.clip(np.minimum(np.arange(h), np.arange(h)[::-1]) / m, 0, 1)
    out_a = out_a * np.outer(fy, fx)

    result = bpy.data.images.new("result", w, h, alpha=True)
    result.pixels = np.dstack([out_c, out_a]).astype(np.float32).ravel()
    result.filepath_raw, result.file_format = OUT, "PNG"
    result.save()

    # record how the cut-out is framed, for the app (see art/make_header.py)
    metrics_path = os.path.join(os.path.dirname(os.path.abspath(OUT)), "sprites.json")
    metrics = json.load(open(metrics_path)) if os.path.exists(metrics_path) else {}
    metrics[TARGET] = {"metresWide": W, "anchorY": round(anchor_y, 4)}
    json.dump(metrics, open(metrics_path, "w"), indent=2, sort_keys=True)

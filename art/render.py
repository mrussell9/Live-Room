"""The shared Blender helpers and gear builders of the Stage art (Cycles, Blender 3.x).

Not run on its own: art/stage_items.py (for stage_study.py and stage_catalogue.py), amp_page.py (and amp_page_room.py
through it) and amp_sheet.py execute this file's text up to the "render setup" mark below in a namespace of their own
(RS), without its scene reset, and build with what it defines:
the mesh and material helpers, the speaker cabinets, the plugin amps (amps.py replaces most of them in RS), drum_kit,
and `models` (art/models.py). The first room it once rendered, with a cut-out per instrument, was taken out on
2026-12-15 (docs/cleanup-old-stage.md 3.5); it is in git under the tag live-room-prototype.
Imports bpy: a build tool in art/, never part of the app.
"""
import bpy, bmesh, math, sys
from math import radians, sin, cos, pi
from mathutils import Vector, Euler
import os
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import models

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
def drum_kit(model):
    with group("kit", (0, 0, 0)) as holder:   # no rug of its own: the room has one where the kit usually stands
        models.load(model, holder)



# ----------------------------------------------------------------------------- render setup
# (nothing below: the callers above take the text before this mark)

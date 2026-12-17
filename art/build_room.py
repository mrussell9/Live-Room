"""Phase 1 of the photoreal Stage (docs/stage-photoreal-plan.md 2.1 to 2.4): the room as a grey block-out.

    /Applications/Blender.app/Contents/MacOS/Blender -b -P art/build_room.py -- <out dir> [samples] [scale] [GPU|CPU] [jobs...]

Builds the live room from art/stage/room.json (walls, floor, clouds, control-room glass, booth, riser,
treatment, gobos, lamps) and puts a grey stand-in box at each spot at its footprint's full size. Jobs:

    plain      master.png: the master frame (at <scale>, default 0.5), safe frame marked (master_safe.png)
    labels     labels.png: boxes tinted by kind, footprints drawn on the floor, each spot labelled, safe frame
    four       four.png: only the four-piece (d1, s3, s4, v1: drums, guitar, bass, singer)
    shapes     shapes.png: rough silhouettes in place of the boxes, only for judging proportion; shapes_four likewise
    crops      crops/*.png from master.png at window room-area shapes (no render)
    checks     checks.json and checks.txt: visibility, draw order, foreground, booth window, safe frame, gaps
               (ray casts against the block-out geometry, no render)

Default jobs: plain labels four crops checks. Outputs go to <out dir> (use build-art/blockout, git-ignored).
Renders refuse to start while the band's installed app is running.
Everything that imports bpy stays in art/ (a build tool; never compiled into or shipped with the app).
"""
import bpy, bmesh, sys, os, json, math, time, subprocess
import numpy as np
from mathutils import Vector, Matrix, Euler
from mathutils.bvhtree import BVHTree

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import pngio

argv = sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else []
OUT = os.path.abspath(argv[0] if argv else os.path.join(HERE, "..", "build-art", "blockout"))
SAMPLES = int(argv[1]) if len(argv) > 1 else 32
SCALE = float(argv[2]) if len(argv) > 2 else 0.5
DEVICE = argv[3] if len(argv) > 3 else "GPU"
JOBS = argv[4:] or ["plain", "labels", "four", "shapes", "shapes_four", "crops", "checks"]
ROOM_JSON = os.environ.get("LIVEROOM_ROOM_JSON", os.path.join(HERE, "stage", "room.json"))
os.makedirs(OUT, exist_ok=True)

R = json.load(open(ROOM_JSON))


def merged(base, over):
    """A room file may name a base room and override parts of it: dicts merge key by key, anything else is replaced."""
    out = dict(base)
    for k, v in over.items():
        out[k] = merged(base[k], v) if isinstance(v, dict) and isinstance(base.get(k), dict) else v
    return out


while "base" in R:     # e.g. art/stage/study.json: the cleaned room of the camera study, on room.json
    R = merged(json.load(open(os.path.join(os.path.dirname(ROOM_JSON), R["base"]))), {k: v for k, v in R.items() if k != "base"})
if os.environ.get("LIVEROOM_ROOM_STYLE"):   # a style mock-up (art/room_styles.py): its "room" block over the room
    _st = (R.get("styles") or {}).get(os.environ["LIVEROOM_ROOM_STYLE"])
    if _st is None:
        raise SystemExit("no style %r in %s" % (os.environ["LIVEROOM_ROOM_STYLE"], ROOM_JSON))
    R = merged(R, _st.get("room", {}))
MW, MH = R["master"]
SAFE = R["safe"]
W, H = round(MW * SCALE), round(MH * SCALE)

bpy.ops.wm.read_factory_settings(use_empty=True)
scene = bpy.context.scene
ROOM_COLL = bpy.data.collections.new("room")
LABEL_COLL = bpy.data.collections.new("labels")
scene.collection.children.link(ROOM_COLL)
scene.collection.children.link(LABEL_COLL)

# ----------------------------------------------------------------------------- materials (grey block-out)
MATS = {}


LOOK = os.environ.get("LIVEROOM_LOOK", "grey")
# The "colour" look (phase 2, art/stage_catalogue.py): plain colours of the brief's materials (4.6), no textures yet
COLOUR = {"floor": ((0.33, 0.19, 0.09), 0.42), "plaster": ((0.66, 0.63, 0.58), 0.9), "dado": ((0.10, 0.04, 0.025), 0.45),
          "slat": ((0.50, 0.33, 0.17), 0.55), "black_cloth": ((0.015, 0.015, 0.015), 0.95), "panel_oatmeal": ((0.46, 0.41, 0.32), 0.95),
          "panel_charcoal": ((0.06, 0.06, 0.065), 0.95), "trap": ((0.07, 0.07, 0.075), 0.95), "qrd": ((0.55, 0.42, 0.27), 0.55),
          "riser": ((0.07, 0.04, 0.025), 0.5), "rug": ((0.20, 0.07, 0.05), 0.95), "cloud": ((0.06, 0.06, 0.065), 0.95),
          "door": ((0.13, 0.06, 0.03), 0.45), "gobo": ((0.25, 0.23, 0.20), 0.9), "drape": ((0.05, 0.05, 0.055), 0.95),
          "control_room": ((0.05, 0.05, 0.05), 0.6)}

for k_, v_ in R.get("colours", {}).items():      # a room file may retint the colour look (the study's darker upper walls)
    COLOUR[k_] = (tuple(v_[0]), v_[1])


def grey(name, v, rough=0.75, emit=None, strength=1.0, transmission=0.0, color=None):
    if name in MATS:
        return MATS[name]
    if LOOK == "colour" and name in COLOUR:
        color, rough = COLOUR[name]
    m = bpy.data.materials.new(name)
    m.use_nodes = True
    b = m.node_tree.nodes["Principled BSDF"]
    c = color or (v, v, v)
    b.inputs["Base Color"].default_value = (*c, 1)
    b.inputs["Roughness"].default_value = rough
    if transmission:
        b.inputs["Transmission"].default_value = transmission
        b.inputs["IOR"].default_value = 1.5
    if emit:
        b.inputs["Emission"].default_value = (*emit, 1)
        b.inputs["Emission Strength"].default_value = strength
    m.diffuse_color = (*c, 1)
    MATS[name] = m
    return m


def emission(name, color, strength):
    if name in MATS:
        return MATS[name]
    m = bpy.data.materials.new(name)
    m.use_nodes = True
    nt = m.node_tree
    nt.nodes.remove(nt.nodes["Principled BSDF"])
    e = nt.nodes.new("ShaderNodeEmission")
    e.inputs["Color"].default_value = (*color, 1)
    e.inputs["Strength"].default_value = strength
    nt.links.new(e.outputs[0], nt.nodes["Material Output"].inputs["Surface"])
    MATS[name] = m
    return m


M_FLOOR = grey("floor", 0.30, 0.6)
STUDY = R.get("study", {})


def oak_boards(m):
    """Our own procedural floor (no texture): honey oak boards along Y, 0.14 wide and 1.2 to 2.4 long, per-board tone,
    grain, fine seams, satin finish. Used by the camera study (art/stage/study.json, room.floorLook "oak")."""
    nt = m.node_tree
    b = nt.nodes["Principled BSDF"]
    n = nt.nodes.new
    tc = n("ShaderNodeTexCoord")
    mp = n("ShaderNodeMapping")
    mp.inputs["Rotation"].default_value = (0, 0, math.radians(90))
    nt.links.new(tc.outputs["Object"], mp.inputs["Vector"])
    # each row of boards slides along its length by its own random amount, so the board ends never line up
    sep, comb = n("ShaderNodeSeparateXYZ"), n("ShaderNodeCombineXYZ")
    nt.links.new(mp.outputs["Vector"], sep.inputs[0])
    row = n("ShaderNodeMath")
    row.operation, row.inputs[1].default_value = "DIVIDE", 0.14
    nt.links.new(sep.outputs["Y"], row.inputs[0])
    flo = n("ShaderNodeMath")
    flo.operation = "FLOOR"
    nt.links.new(row.outputs[0], flo.inputs[0])
    wn = n("ShaderNodeTexWhiteNoise")
    wn.noise_dimensions = "1D"
    nt.links.new(flo.outputs[0], wn.inputs["W"])
    sh = n("ShaderNodeMath")
    sh.operation = "MULTIPLY_ADD"
    sh.inputs[1].default_value = 1.8
    nt.links.new(wn.outputs["Value"], sh.inputs[0])
    nt.links.new(sep.outputs["X"], sh.inputs[2])
    nt.links.new(sh.outputs[0], comb.inputs["X"])
    nt.links.new(sep.outputs["Y"], comb.inputs["Y"])
    nt.links.new(sep.outputs["Z"], comb.inputs["Z"])
    br = n("ShaderNodeTexBrick")
    br.offset, br.offset_frequency, br.squash, br.squash_frequency = 0.0, 1, 1.0, 1
    br.inputs["Scale"].default_value = 1.0
    br.inputs["Mortar Size"].default_value = 0.0025
    br.inputs["Mortar Smooth"].default_value = 0.3
    br.inputs["Bias"].default_value = 0.0
    br.inputs["Brick Width"].default_value = 1.8
    br.inputs["Row Height"].default_value = 0.14
    br.inputs["Color1"].default_value = (0.36, 0.20, 0.085, 1)
    br.inputs["Color2"].default_value = (0.46, 0.28, 0.13, 1)
    br.inputs["Mortar"].default_value = (0.06, 0.035, 0.02, 1)
    nt.links.new(comb.outputs[0], br.inputs["Vector"])
    wv = n("ShaderNodeTexWave")
    wv.wave_type, wv.bands_direction = "BANDS", "Y"
    wv.inputs["Scale"].default_value = 9.0
    wv.inputs["Distortion"].default_value = 6.0
    wv.inputs["Detail"].default_value = 3.0
    wv.inputs["Detail Scale"].default_value = 1.5
    nt.links.new(mp.outputs["Vector"], wv.inputs["Vector"])
    st = n("ShaderNodeVectorMath")
    st.operation = "MULTIPLY"
    st.inputs[1].default_value = (0.25, 7.0, 1.0)
    nt.links.new(mp.outputs["Vector"], st.inputs[0])
    nt.links.new(st.outputs[0], wv.inputs["Vector"])
    gr = n("ShaderNodeMapRange")
    gr.inputs["To Min"].default_value, gr.inputs["To Max"].default_value = 0.82, 1.08
    nt.links.new(wv.outputs["Fac"], gr.inputs["Value"])
    mix = n("ShaderNodeMixRGB")
    mix.blend_type = "MULTIPLY"
    mix.inputs["Fac"].default_value = 1.0
    nt.links.new(br.outputs["Color"], mix.inputs[1])
    nt.links.new(gr.outputs["Result"], mix.inputs[2])
    nt.links.new(mix.outputs["Color"], b.inputs["Base Color"])
    wear = n("ShaderNodeTexNoise")
    wear.inputs["Scale"].default_value = 0.6
    wear.inputs["Detail"].default_value = 6.0
    rr = n("ShaderNodeMapRange")
    rr.inputs["To Min"].default_value, rr.inputs["To Max"].default_value = 0.28, 0.5
    nt.links.new(tc.outputs["Object"], wear.inputs["Vector"])
    nt.links.new(wear.outputs["Fac"], rr.inputs["Value"])
    nt.links.new(rr.outputs["Result"], b.inputs["Roughness"])
    bump = n("ShaderNodeBump")
    bump.inputs["Strength"].default_value = 0.35
    bump.inputs["Distance"].default_value = 0.002
    nt.links.new(br.outputs["Fac"], bump.inputs["Height"])
    nt.links.new(bump.outputs["Normal"], b.inputs["Normal"])
    b.inputs["Specular"].default_value = 0.45
    return m


def image_rug(m, path):
    """A rug from one of our CC0 carpet photographs (Assets/room/rug_*, the Met's open access)."""
    nt = m.node_tree
    im = nt.nodes.new("ShaderNodeTexImage")
    im.image = bpy.data.images.load(path)
    tc = nt.nodes.new("ShaderNodeTexCoord")
    mp = nt.nodes.new("ShaderNodeMapping")       # trim the photograph's edges (backdrop and worn fringe)
    mp.inputs["Location"].default_value = (0.03, 0.025, 0)
    mp.inputs["Scale"].default_value = (0.94, 0.95, 1)
    nt.links.new(tc.outputs["Generated"], mp.inputs["Vector"])
    nt.links.new(mp.outputs["Vector"], im.inputs["Vector"])
    hsv = nt.nodes.new("ShaderNodeHueSaturation")
    hsv.inputs["Value"].default_value = 0.8
    nt.links.new(im.outputs["Color"], hsv.inputs["Color"])
    nt.links.new(hsv.outputs["Color"], nt.nodes["Principled BSDF"].inputs["Base Color"])
    nt.nodes["Principled BSDF"].inputs["Roughness"].default_value = 0.95
    return m


if R["room"].get("floorLook") == "oak":
    oak_boards(M_FLOOR)
M_WALL = grey("plaster", 0.62, 0.9)
M_DADO = grey("dado", 0.16, 0.5)
M_SLAT = grey("slat", 0.46, 0.6)
M_CLOTH = grey("black_cloth", 0.03, 0.95)
M_PANEL_A = grey("panel_oatmeal", 0.50, 0.95)
M_PANEL_B = grey("panel_charcoal", 0.12, 0.95)
M_TRAP = grey("trap", 0.20, 0.95)
M_QRD = grey("qrd", 0.48, 0.6)
M_RISER = grey("riser", 0.22, 0.6)
M_RUG = grey("rug", 0.17, 0.95)
M_CLOUD = grey("cloud", 0.13, 0.95)
M_DOOR = grey("door", 0.20, 0.5)
M_METAL = grey("metal", 0.03, 0.4)
M_GOBO = grey("gobo", 0.28, 0.9)
M_DRAPE = grey("drape", 0.09, 0.95)
M_GEAR = grey("stand_in", 0.45, 0.6)
M_SHAPE = grey("shape", 0.40, 0.5)
M_GLASS = grey("glass", 0.9, 0.02, transmission=1.0)
M_LAMP = grey("lamp", 0.8, 0.5, emit=(1.0, 0.62, 0.30), strength=6.0)
M_SIGN = grey("sign_off", 0.06, 0.3)
M_CTRL = grey("control_room", 0.10, 0.6)
KIND_TINT = {"kit": (0.75, 0.18, 0.14), "amp": (0.85, 0.48, 0.08), "stand": (0.15, 0.40, 0.85),
             "mic": (0.15, 0.65, 0.25), "keys": (0.55, 0.25, 0.75)}

# ----------------------------------------------------------------------------- geometry (all in world coordinates, identity matrices)
OBJS = {"room": [], "spot": {}, "fg": {}, "glass": [], "ctrl": [], "label": [], "outline": [], "lamp": []}


def mesh(name, verts, faces, m, coll=None, role="room"):
    me = bpy.data.meshes.new(name)
    me.from_pydata([tuple(v) for v in verts], [], faces)
    me.update()
    o = bpy.data.objects.new(name, me)
    (coll or ROOM_COLL).objects.link(o)
    o.data.materials.append(m)
    o["role"] = role
    return o


BOX_FACES = [(0, 1, 2, 3), (4, 7, 6, 5), (0, 4, 5, 1), (1, 5, 6, 2), (2, 6, 7, 3), (3, 7, 4, 0)]


def box(name, x0, x1, y0, y1, z0, z1, m, coll=None, role="room", turn=0.0):
    c = Vector(((x0 + x1) / 2, (y0 + y1) / 2, 0))
    rot = Matrix.Rotation(math.radians(turn), 3, "Z")
    vs = [Vector((x, y, z)) for z in (z0, z1) for (x, y) in ((x0, y0), (x1, y0), (x1, y1), (x0, y1))]
    vs = [c + rot @ (v - c) if turn else v for v in vs]
    return mesh(name, vs, BOX_FACES, m, coll, role)


def boxc(name, cx, cy, z0, w, d, h, m, **kw):
    return box(name, cx - w / 2, cx + w / 2, cy - d / 2, cy + d / 2, z0, z0 + h, m, **kw)


def rod(name, p1, p2, r, m, seg=10, coll=None, role="room"):
    p1, p2 = Vector(p1), Vector(p2)
    axis = (p2 - p1).normalized()
    q = axis.to_track_quat("Z", "Y")
    vs, faces = [], []
    for p in (p1, p2):
        for i in range(seg):
            a = 2 * math.pi * i / seg
            vs.append(p + q @ Vector((r * math.cos(a), r * math.sin(a), 0)))
    for i in range(seg):
        j = (i + 1) % seg
        faces.append((i, j, seg + j, seg + i))
    faces.append(tuple(range(seg - 1, -1, -1)))
    faces.append(tuple(range(seg, 2 * seg)))
    return mesh(name, vs, faces, m, coll, role)


def prism(name, pts, z0, z1, m, role="room"):
    n = len(pts)
    vs = [Vector((x, y, z0)) for x, y in pts] + [Vector((x, y, z1)) for x, y in pts]
    faces = [tuple(range(n - 1, -1, -1)), tuple(range(n, 2 * n))]
    faces += [(i, (i + 1) % n, n + (i + 1) % n, n + i) for i in range(n)]
    return mesh(name, vs, faces, m, role=role)


def wall_with_holes(name, axis, plane, t, span, zspan, holes, m, role="room"):
    """A wall slab: axis 'y' means the wall lies along X at y = plane .. plane + t; holes are (a0, a1, z0, z1)."""
    cuts_a = sorted({span[0], span[1], *[h[0] for h in holes], *[h[1] for h in holes]})
    cuts_z = sorted({zspan[0], zspan[1], *[h[2] for h in holes], *[h[3] for h in holes]})
    objs = []
    for i in range(len(cuts_a) - 1):
        for k in range(len(cuts_z) - 1):
            a0, a1, z0, z1 = cuts_a[i], cuts_a[i + 1], cuts_z[k], cuts_z[k + 1]
            am, zm = (a0 + a1) / 2, (z0 + z1) / 2
            if any(h[0] <= am <= h[1] and h[2] <= zm <= h[3] for h in holes):
                continue
            if axis == "y":
                objs.append(box("%s_%d_%d" % (name, i, k), a0, a1, plane, plane + t, z0, z1, m, role=role))
            else:
                objs.append(box("%s_%d_%d" % (name, i, k), plane, plane + t, a0, a1, z0, z1, m, role=role))
    return objs


def array_slats(name, x0, x1, along, z0, z1, width, depth, gap, m):
    """Slats on a side wall between x0 and x1; they run vertically and repeat along Y."""
    pitch = width + gap
    n = int((along[1] - along[0] + gap) / pitch)
    o = box(name, x0, x1, along[0], along[0] + width, z0, z1, m)
    mod = o.modifiers.new("array", "ARRAY")
    mod.count = n
    mod.use_relative_offset = False
    mod.use_constant_offset = True
    mod.constant_offset_displace = (0, pitch, 0)
    return o


rm = R["room"]
HW, D, HT, T = rm["width"] / 2, rm["depth"], rm["height"], rm["treatment"]
UX = rm["usableFloor"]["x"][1]


def build_room():
    # floor (through under the glass line, and under the booth), ceiling, side and back walls
    box("floor", -HW - 0.3, HW + 0.3, rm["floorTowardCamera"], D + 2.7, -0.1, 0.0, M_FLOOR)
    box("ceiling", -HW - 0.3, HW + 0.3, -0.3, D + 0.3, HT, HT + 0.2, grey("ceiling", 0.1) if "ceiling" in COLOUR else M_WALL)
    box("wall_left", -HW - 0.2, -HW, -0.3, D + 0.3, 0, HT, M_WALL)
    box("wall_right", HW, HW + 0.2, -0.3, D + 0.3, 0, HT, M_WALL)
    b = R["booth"]
    wall_with_holes("wall_back", "y", D, 0.10, (-HW, HW), (0, HT),
                    [(b["window"]["x"][0], b["window"]["x"][1], b["window"]["z"][0], b["window"]["z"][1]),
                     (b["door"]["x"][0], b["door"]["x"][1], 0.0, b["door"]["z"][1])], M_WALL)

    # control-room glass wall at Y = 0 and the control room behind it: hidden from camera rays
    cr = R["controlRoom"]
    win = cr["window"]
    for o in wall_with_holes("ctrl_wall", "y", -0.25, 0.25, (-HW, HW), (0, HT), [(win["x"][0], win["x"][1], win["z"][0], win["z"][1])], M_WALL, role="ctrl"):
        OBJS["ctrl"].append(o)
    OBJS["ctrl"].append(box("ctrl_glass", win["x"][0], win["x"][1], -0.13, -0.12, win["z"][0], win["z"][1], M_GLASS, role="ctrl"))
    OBJS["ctrl"].append(box("ctrl_floor", -HW, HW, cr["box"]["y"][0], -0.25, cr["box"]["floorZ"] - 0.1, cr["box"]["floorZ"], M_CTRL, role="ctrl"))
    c = cr["console"]
    OBJS["ctrl"].append(boxc("ctrl_console", c["centre"][0], c["centre"][1], c["centre"][2], *c["size"], M_CTRL, role="ctrl"))
    for i, s in enumerate(cr["screens"]):
        OBJS["ctrl"].append(boxc("ctrl_screen%d" % i, s["centre"][0], s["centre"][1], s["centre"][2] - s["size"][2] / 2, *s["size"],
                                 grey("screen", 0.05, 0.2, emit=(0.5, 0.6, 0.8), strength=1.5), role="ctrl"))

    # side-wall treatment: dado, cloth, slats, panels (the left wall leaves the iso door open)
    iso = R["isoDoor"]
    trapL = R["treatment"]["cornerTraps"][0]["face"]
    trapR = R["treatment"]["cornerTraps"][1]["face"]
    sl = rm["slats"]
    for side, sgn in (("left", -1), ("right", 1)):
        wallx = sgn * HW
        drp = R["treatment"]["drape"]["y"] if R["treatment"].get("drape") else None
        runs = [(T, iso["y"][0] - 0.05), (iso["y"][1] + 0.05, D - trapL)] if side == "left" else \
            ([(T, drp[0] - 0.05), (drp[1] + 0.05, D - trapR)] if drp else [(T, D - trapR)])
        for j, (y0, y1) in enumerate(runs):
            xs = sorted((wallx, wallx - sgn * T))
            box("dado_%s%d" % (side, j), xs[0], xs[1], y0, y1, 0, rm["dado"]["z"][1], M_DADO)
            xc = sorted((wallx, wallx - sgn * (T - sl["depth"])))
            box("cloth_%s%d" % (side, j), xc[0], xc[1], y0, y1, sl["z"][0], sl["z"][1], M_CLOTH)
            xf = sorted((sgn * (HW - T), sgn * (HW - T + sl["depth"])))
            array_slats("slats_%s%d" % (side, j), xf[0], xf[1], (y0, y1),
                        sl["z"][0], sl["z"][1], sl["width"], sl["depth"], sl["gap"], M_SLAT)
        p = rm["panels"]
        y, k = 0.55, 0
        while y + p["size"][0] < D - 0.6:
            if not (side == "left" and iso["y"][0] - 0.2 < y + 0.3 < iso["y"][1] + 0.2):
                xs = sorted((wallx, wallx - sgn * p["size"][2]))
                tilt = 0.01 if (side == "left" and k == 5 and p.get("offLevel", True)) else 0.0     # one panel hung 1 cm off level
                box("panel_%s%d" % (side, k), xs[0], xs[1], y, y + p["size"][0], p["z"][0] + tilt, p["z"][1] + tilt,
                    M_PANEL_A if k % 2 == 0 else M_PANEL_B)
            y += p["pitch"]
            k += 1

    # back wall: dado and slats between the left trap and the QRD; QRD; corner traps
    q = R["treatment"]["qrd"]
    x0, x1 = -HW + trapL, q["x"][0]
    box("dado_back", x0, x1, D - T, D, 0, rm["dado"]["z"][1], M_DADO)
    box("cloth_back", x0, x1, D - T + sl["depth"], D, sl["z"][0], sl["z"][1], M_CLOTH)
    pitch = sl["width"] + sl["gap"]
    o = box("slats_back", x0, x0 + sl["width"], D - T, D - T + sl["depth"], sl["z"][0], sl["z"][1], M_SLAT)
    mod = o.modifiers.new("array", "ARRAY")
    mod.count, mod.use_relative_offset, mod.use_constant_offset = int((x1 - x0) / pitch), False, True
    mod.constant_offset_displace = (pitch, 0, 0)
    n = q["prime"]
    well = (q["x"][1] - q["x"][0]) / n
    front = D - q["depth"]
    for i in range(n):
        dep = (i * i % n) / (n - 1) * (q["depth"] - 0.02)
        wx0 = q["x"][0] + i * well
        box("qrd_well%d" % i, wx0, wx0 + well, front + dep, D, q["z"][0], q["z"][1], M_QRD)
        box("qrd_fin%d" % i, wx0, wx0 + q["fin"], front, D, q["z"][0], q["z"][1], M_QRD)
    box("qrd_fin%d" % n, q["x"][1] - q["fin"], q["x"][1], front, D, q["z"][0], q["z"][1], M_QRD)
    box("qrd_top", q["x"][0], q["x"][1], front, D, q["z"][1], q["z"][1] + 0.03, M_QRD)
    box("qrd_bottom", q["x"][0], q["x"][1], front, D, q["z"][0] - 0.03, q["z"][0], M_QRD)
    for t in R["treatment"]["cornerTraps"]:
        f, z = t["face"], t["z"]
        if t["corner"] == "back-left":
            prism("trap_left", [(-HW, D), (-HW + f, D), (-HW, D - f)], z[0], z[1], M_TRAP)
        else:
            prism("trap_right", [(HW, D), (HW, D - f), (HW - f, D)], z[0], z[1], M_TRAP)

    # the booth: walls, ceiling, double glass, door, sign
    bi = b["interior"]
    box("booth_back", bi["x"][0] - 0.1, bi["x"][1] + 0.1, bi["y"][1], bi["y"][1] + 0.1, 0, bi["height"] + 0.1, M_WALL)
    box("booth_left", bi["x"][0] - 0.1, bi["x"][0], D, bi["y"][1], 0, bi["height"] + 0.1, M_WALL)
    box("booth_right", bi["x"][1], bi["x"][1] + 0.1, D, bi["y"][1], 0, bi["height"] + 0.1, M_WALL)
    box("booth_ceiling", bi["x"][0] - 0.1, bi["x"][1] + 0.1, D, bi["y"][1] + 0.1, bi["height"], bi["height"] + 0.1, M_WALL)
    box("booth_dado", bi["x"][0], bi["x"][1], bi["y"][1] - 0.08, bi["y"][1], 0, 1.0, M_DADO)
    box("booth_panel", bi["x"][0] + 0.3, bi["x"][1] - 0.3, bi["y"][1] - 0.08, bi["y"][1], 1.1, 2.6, M_PANEL_B)
    bw = b["window"]
    OBJS["glass"].append(box("booth_glass_front", bw["x"][0], bw["x"][1], D + 0.005, D + 0.015, bw["z"][0], bw["z"][1], M_GLASS, role="glass"))
    OBJS["glass"].append(box("booth_glass_back", bw["x"][0], bw["x"][1], D + 0.085, D + 0.095, bw["z"][0], bw["z"][1], M_GLASS, role="glass"))
    for nm, (a0, a1, z0, z1) in {"sill": (bw["x"][0] - 0.05, bw["x"][1] + 0.05, bw["z"][0] - 0.06, bw["z"][0]),
                                  "head": (bw["x"][0] - 0.05, bw["x"][1] + 0.05, bw["z"][1], bw["z"][1] + 0.06),
                                  "jambL": (bw["x"][0] - 0.05, bw["x"][0], bw["z"][0], bw["z"][1]),
                                  "jambR": (bw["x"][1], bw["x"][1] + 0.05, bw["z"][0], bw["z"][1])}.items():
        box("booth_frame_" + nm, a0, a1, D - 0.02, D + 0.1, z0, z1, M_DOOR)
    bd = b["door"]
    box("booth_door", bd["x"][0], bd["x"][1], D + 0.03, D + 0.08, 0, bd["z"][1], M_DOOR)
    box("booth_door_handle", bd["x"][0] + 0.06, bd["x"][0] + 0.18, D + 0.0, D + 0.03, 1.0, 1.03, M_METAL)
    s = b["recordingSign"]
    boxc("rec_sign", s["centre"][0], s["centre"][1], s["centre"][2] - s["size"][2] / 2, *s["size"], M_SIGN)
    box("iso_door", -HW + 0.02, -HW + 0.07, iso["y"][0], iso["y"][1], 0, iso["z"][1], M_DOOR)
    box("iso_door_frame_top", -HW, -HW + 0.09, iso["y"][0] - 0.06, iso["y"][1] + 0.06, iso["z"][1], iso["z"][1] + 0.06, M_DOOR)

    # riser, rugs, clouds with cables, gobos, drape
    r = R["riser"]
    if r["size"][2] > 0:                                    # (the equipment room has none: its kit stands on the rug)
        boxc("riser", r["centre"][0], r["centre"][1], 0.0, *r["size"], M_RISER)
    for g in R["rugs"]:
        if g.get("image"):      # built at the origin and then placed, so the photograph follows the rug's turn
            o = boxc(g["id"], 0, 0, 0, g["size"][0], g["size"][1], 0.010, image_rug(grey("rug_" + g["id"], 0.2), os.path.join(HERE, "..", g["image"])))
            o.location = (g["centre"][0], g["centre"][1], g["z"])
            o.rotation_euler = (0, 0, math.radians(g["turn"]))
        else:
            boxc(g["id"], g["centre"][0], g["centre"][1], g["z"], g["size"][0], g["size"][1], 0.012, M_RUG, turn=g["turn"])
    for i, c in enumerate(R["treatment"]["clouds"]):
        w_, d_, h_ = c["size"]
        boxc("cloud%d" % i, c["centre"][0], c["centre"][1], c["bottom"], w_, d_, h_, M_CLOUD)
        for dx in (-1, 1):
            for dy in (-1, 1):
                p = (c["centre"][0] + dx * (w_ / 2 - 0.1), c["centre"][1] + dy * (d_ / 2 - 0.1))
                rod("cloud%d_cable" % i, (p[0], p[1], c["bottom"] + h_), (p[0], p[1], HT), 0.003, M_METAL, seg=4)
    for g in R["treatment"].get("gobos", []):
        o = boxc(g["id"], g["centre"][0], g["centre"][1], 0.08, *g["size"][:2], g["size"][2] - 0.08, M_GOBO)
    dr = R["treatment"].get("drape")
    # folds: a row of thin slabs at alternating depths
    k, y = 0, dr["y"][0] if dr else 0.0
    while dr and y < dr["y"][1]:
        inset = 0.03 if k % 2 else 0.0
        box("drape%d" % k, HW - dr["depth"] - 0.02 + inset, HW - 0.02, y, y + 0.16, dr["z"][0], dr["z"][1], M_DRAPE)
        y += 0.16
        k += 1
    if dr:
        rod("drape_track", (HW - 0.08, dr["y"][0], dr["z"][1] + 0.05), (HW - 0.08, dr["y"][1], dr["z"][1] + 0.05), 0.015, M_METAL)

    # stage boxes just below the safe frame
    for x in ((-1.8, 1.8) if R.get("stageBoxes", True) else ()):
        boxc("stagebox", x, 0.6, 0.0, 0.30, 0.20, 0.14, M_METAL)


def build_front_wall():
    """The study's front wall (Y = 0): dado and slats below the control-room glass, and a door to the control room."""
    fw = R.get("frontWall")
    if not fw:
        return
    sl, dx = rm["slats"], fw["door"]["x"]
    win_z = R["controlRoom"]["window"]["z"][0]
    for j, (x0, x1) in enumerate(((-HW + 0.0, dx[0] - 0.08), (dx[1] + 0.08, HW))):
        box("dado_front%d" % j, x0, x1, 0, T, 0, rm["dado"]["z"][1], M_DADO)
        box("cloth_front%d" % j, x0, x1, 0, T - sl["depth"], rm["dado"]["z"][1], win_z - 0.1, M_CLOTH)
        o = box("slats_front%d" % j, x0, x0 + sl["width"], T - sl["depth"], T, rm["dado"]["z"][1], win_z - 0.1, M_SLAT)
        pitch = sl["width"] + sl["gap"]
        mod = o.modifiers.new("array", "ARRAY")
        mod.count, mod.use_relative_offset, mod.use_constant_offset = int((x1 - x0) / pitch), False, True
        mod.constant_offset_displace = (pitch, 0, 0)
        box("sill_front%d" % j, x0, x1, 0, T + 0.03, win_z - 0.1, win_z - 0.05, M_DOOR)
    z1 = fw["door"]["z"][1]
    box("ctrl_door", dx[0], dx[1], 0.0, 0.06, 0, z1, M_DOOR)
    for nm, (a0, a1, b0, b1) in {"head": (dx[0] - 0.08, dx[1] + 0.08, z1, z1 + 0.08), "jambL": (dx[0] - 0.08, dx[0], 0, z1),
                                 "jambR": (dx[1], dx[1] + 0.08, 0, z1)}.items():
        box("ctrl_door_" + nm, a0, a1, 0.0, T + 0.02, b0, b1, M_DOOR)
    box("ctrl_door_handle", dx[1] - 0.18, dx[1] - 0.06, 0.06, 0.09, 1.0, 1.03, M_METAL)
    box("ctrl_door_window", dx[0] + 0.25, dx[1] - 0.25, 0.055, 0.065, 1.35, 1.75, grey("door_window", 0.02, 0.1))


def build_fabric_panels():
    """The study's framed fabric panels in front of the side-wall slats, in a fixed rhythm (R["fabricPanels"])."""
    fp = R.get("fabricPanels")
    if not fp:
        return
    w, z0, z1, th, fr = fp["width"], fp["z"][0], fp["z"][1], fp["thickness"], fp["frame"]
    for side, sgn in (("left", -1), ("right", 1)):
        face = sgn * (HW - T)
        for i, yc in enumerate(fp["y"][side]):
            col = fp["colours"][i % len(fp["colours"])]
            m = grey("fabric_%s" % "_".join("%.2f" % c for c in col), 0, 0.95, color=tuple(col))
            xs = sorted((face, face - sgn * th))
            box("fabric_%s%d" % (side, i), xs[0], xs[1], yc - w / 2 + fr, yc + w / 2 - fr, z0 + fr, z1 - fr, m)
            xf = sorted((face, face - sgn * (th + 0.015)))
            for nm, (a0, a1, b0, b1) in {"top": (yc - w / 2, yc + w / 2, z1 - fr, z1), "bottom": (yc - w / 2, yc + w / 2, z0, z0 + fr),
                                         "near": (yc - w / 2, yc - w / 2 + fr, z0, z1), "far": (yc + w / 2 - fr, yc + w / 2, z0, z1)}.items():
                box("fabric_%s%d_%s" % (side, i, nm), xf[0], xf[1], a0, a1, b0, b1, M_DOOR)


def build_track_lights():
    """The study's ceiling tracks with spotlights aimed at the gear: warm pools of light and visible lamps."""
    for k, tr in enumerate(R["lights"].get("tracks", [])):
        (x0, y0), (x1, y1), z = tr["rail"][0], tr["rail"][1], tr["z"]
        rod("track%d" % k, (x0, y0, z), (x1, y1, z), 0.018, M_METAL, seg=8)
        for yy in (y0 + 0.3, y1 - 0.3):
            rod("track%d_hanger" % k, (x0 + (x1 - x0) * (yy - y0) / (y1 - y0 or 1), yy, z), (x0, yy, HT), 0.004, M_METAL, seg=4)
        for j, f in enumerate(tr["fixtures"]):
            p = Vector((f["at"][0], f["at"][1], z - 0.02))
            aim = (Vector(f["aim"]) - p).normalized()
            front = p + aim * 0.20
            rod("track%d_can%d" % (k, j), p + aim * 0.04, front, 0.045, M_METAL, seg=16)
            rod("track%d_lens%d" % (k, j), front - aim * 0.004, front + aim * 0.002, 0.036, grey("track_lens", 0.9, 0.3, emit=(1.0, 0.75, 0.45), strength=40.0), seg=16)
            ld = bpy.data.lights.new("track%d_%d" % (k, j), "SPOT")
            ld.energy, ld.color = f["watts"], kelvin(tr.get("kelvin", 2700))
            ld.spot_size, ld.spot_blend, ld.shadow_soft_size = math.radians(f.get("cone", 38)), 0.6, 0.03
            o = bpy.data.objects.new("track%d_%d" % (k, j), ld)
            ROOM_COLL.objects.link(o)
            o.location = front + aim * 0.01
            o.rotation_euler = aim.to_track_quat("-Z", "Y").to_euler()
            o["role"] = "light"


def build_practicals():
    L = R["lights"]
    for i, s in enumerate(L["sconces"]):
        x = s["pos"][0]
        sg = 1 if x > 0 else -1
        o = boxc("sconce%d" % i, x - sg * 0.07, s["pos"][1], s["pos"][2] - 0.15, 0.12, 0.18, 0.3, M_LAMP)
        OBJS["lamp"].append(o)
    for i, p in enumerate(L["pendants"]):
        cx, cy = p["centre"]
        o = boxc("pendant%d" % i, cx, cy, p["bottom"], p["length"], 0.12, 0.10, M_LAMP)
        OBJS["lamp"].append(o)
        # The camera looks down on the pendants, so it sees their housing, not the diffuser underneath: the glowing
        # box still lights the room (and shows in the floor) but is hidden from the camera, and a dark housing that
        # only the camera sees stands in for it (phase 2: it read as a white banner at the top of the room).
        if L.get("pendantDiffuserSeen"):
            # seen from eye height: a dark housing over a thin glowing diffuser
            bpy.data.objects.remove(o, do_unlink=True)
            OBJS["lamp"][-1] = boxc("pendant%d" % i, cx, cy, p["bottom"], p["length"] - 0.02, 0.10, 0.02, M_LAMP)
            boxc("pendant%d_housing" % i, cx, cy, p["bottom"] + 0.02, p["length"], 0.12, 0.08, M_METAL)
            for dx in (-p["length"] / 2 + 0.1, p["length"] / 2 - 0.1):
                rod("pendant%d_cable" % i, (cx + dx, cy, p["bottom"] + 0.1), (cx + dx, cy, HT), 0.003, M_METAL, seg=4)
            continue
        o.visible_camera = False
        h = boxc("pendant%d_housing" % i, cx, cy, p["bottom"], p["length"], 0.12, 0.10, M_METAL)
        h.visible_diffuse = h.visible_glossy = h.visible_transmission = h.visible_volume_scatter = h.visible_shadow = False
        for dx in (-p["length"] / 2 + 0.1, p["length"] / 2 - 0.1):
            rod("pendant%d_cable" % i, (cx + dx, cy, p["bottom"] + 0.1), (cx + dx, cy, HT), 0.003, M_METAL, seg=4)
    fl = L.get("floorLamp")
    if fl:
        rod("floorlamp_pole", (fl["pos"][0], fl["pos"][1], 0), (fl["pos"][0], fl["pos"][1], fl["height"] - 0.2), 0.012, M_METAL)
        boxc("floorlamp_base", fl["pos"][0], fl["pos"][1], 0, 0.3, 0.3, 0.03, M_METAL)
        OBJS["lamp"].append(boxc("floorlamp_shade", fl["pos"][0], fl["pos"][1], fl["height"] - 0.3, 0.32, 0.32, 0.3, M_LAMP))
    cl = L.get("clipLamp")
    if cl:
        OBJS["lamp"].append(boxc("cliplamp", cl["pos"][0] - 0.08, cl["pos"][1], cl["pos"][2], 0.1, 0.1, 0.12, M_LAMP))


def kelvin(k):
    t = {2400: (1.0, 0.58, 0.28), 2700: (1.0, 0.64, 0.33), 3500: (1.0, 0.76, 0.54), 4000: (1.0, 0.82, 0.64), 5000: (1.0, 0.91, 0.83)}
    return t[min(t, key=lambda x: abs(x - k))]


def light(name, kind, loc, watts, color, size=None, rot=(0, 0, 0), size_y=None):
    ld = bpy.data.lights.new(name, kind)
    ld.energy = watts
    ld.color = color
    if kind == "AREA":
        ld.shape = "RECTANGLE"
        ld.size, ld.size_y = size, size_y or size
    elif size:
        ld.shadow_soft_size = size
    o = bpy.data.objects.new(name, ld)
    ROOM_COLL.objects.link(o)
    o.location = loc
    o.rotation_euler = rot
    o.visible_camera = False
    o["role"] = "light"
    return o


def build_lights():
    L = R["lights"]
    cf = L["cloudFill"]
    for i, c in enumerate(R["treatment"]["clouds"]):
        light("cloudfill%d" % i, "AREA", (c["centre"][0], c["centre"][1], c["bottom"] - 0.02), cf["watts"], kelvin(cf["kelvin"]),
              size=c["size"][0], size_y=c["size"][1])
    ww = L["wallWash"]
    for sgn in (-1, 1):
        light("wallwash%d" % sgn, "AREA", (sgn * (HW - 0.4), D / 2, ww["z"] + 0.9), ww["watts"], kelvin(ww["kelvin"]),
              size=0.3, size_y=D - 1.0, rot=(0, -sgn * math.radians(25), 0))
    wf = L["windowFill"]
    light("windowfill", "AREA", tuple(wf["centre"]), wf["watts"], kelvin(wf["kelvin"]), size=wf["size"][0], size_y=wf["size"][1],
          rot=(math.radians(80), 0, 0))
    for i, s in enumerate(L["sconces"]):
        sg = 1 if s["pos"][0] > 0 else -1
        light("sconce%d" % i, "POINT", (s["pos"][0] - sg * 0.2, s["pos"][1], s["pos"][2]), s["watts"], kelvin(2700), size=0.08)
    for i, p in enumerate(L["pendants"]):
        light("pendant%d" % i, "AREA", (p["centre"][0], p["centre"][1], p["bottom"] - 0.01), p["watts"], kelvin(2500),
              size=p["length"], size_y=0.1)
    fl = L.get("floorLamp") or {"pos": (0, 0), "height": 0, "watts": 0}
    light("floorlamp", "POINT", (fl["pos"][0], fl["pos"][1], fl["height"] - 0.15), fl["watts"], kelvin(2700), size=0.12)
    cl = L.get("clipLamp") or {"pos": (0, 0, 0), "watts": 0}
    light("cliplamp", "SPOT", (cl["pos"][0] - 0.15, cl["pos"][1], cl["pos"][2]), cl["watts"], kelvin(2700), size=0.05,
          rot=(0, math.radians(45), 0))
    bp = L["boothPendant"]
    light("boothpendant", "POINT", tuple(bp["pos"]), bp["watts"], kelvin(2700), size=0.15)


# ----------------------------------------------------------------------------- spots and foreground
SPOTS = []      # dicts: id, station, kind, pos, fp (w, d, h)
for st in R["stations"]:
    for s in st["spots"]:
        fp = s.get("footprint", R["kinds"][s["kind"]]["footprint"])
        SPOTS.append(dict(id=s["id"], station=st["id"], skind=st["kind"], kind=s["kind"], pos=s["pos"], yaw=s.get("yaw", 0), fp=fp))
SPOT = {s["id"]: s for s in SPOTS}


def build_spots():
    for s in SPOTS:
        x, y, z = s["pos"]
        w, d, h = s["fp"]
        o = boxc("spot_" + s["id"], x, y, z, w, d, h, M_GEAR, role="spot", turn=s["yaw"])
        o["spot"] = s["id"]
        OBJS["spot"][s["id"]] = o


def build_foreground():
    for f in R["foreground"]:
        parts = []
        if f["kind"] == "overhead":
            b, m = Vector(f["base"]), Vector(f["mic"])
            top = b + Vector((0, 0, f.get("pole", 1.75)))
            parts.append(rod(f["id"] + "_pole", b + Vector((0, 0, 0.05)), top, 0.013, M_METAL, role="fg"))
            parts.append(rod(f["id"] + "_boom", top, m, 0.009, M_METAL, role="fg"))
            parts.append(rod(f["id"] + "_mic", m, m + (m - top).normalized() * 0.16, 0.02, M_METAL, role="fg"))
            spread, turn = f.get("legs", [0.32, math.degrees(0.4)])          # how far its feet reach, and the first one's direction
            for a in range(3):
                ang = a * 2 * math.pi / 3 + math.radians(turn)
                parts.append(rod(f["id"] + "_leg%d" % a, b + Vector((0, 0, 0.35)), b + Vector((spread * math.cos(ang), spread * math.sin(ang), 0.0)), 0.009, M_METAL, role="fg"))
        elif f["kind"] == "tallStand":
            b, m = Vector(f["base"]), Vector(f["mic"])
            parts.append(rod(f["id"] + "_pole", b, m, 0.011, M_METAL, role="fg"))
            parts.append(rod(f["id"] + "_mic", m, m + Vector((0, 0.16, -0.03)), 0.022, M_METAL, role="fg"))
            for a in range(3):
                ang = a * 2 * math.pi / 3 + 0.4
                parts.append(rod(f["id"] + "_leg%d" % a, b + Vector((0, 0, 0.3)), b + Vector((0.3 * math.cos(ang), 0.3 * math.sin(ang), 0.0)), 0.008, M_METAL, role="fg"))
        elif f["kind"] == "cueMixer":
            x, y, z = f["pos"]
            parts.append(rod(f["id"] + "_pole", (x, y, z), (x, y, z + 1.12), 0.011, M_METAL, role="fg"))
            parts.append(boxc(f["id"] + "_box", x, y, z + 1.2 - 0.075, 0.25, 0.08, 0.15, M_DADO, role="fg"))
            for a in range(3):
                ang = a * 2 * math.pi / 3 + 0.4
                parts.append(rod(f["id"] + "_leg%d" % a, (x, y, z + 0.22), (x + 0.15 * math.cos(ang), y + 0.15 * math.sin(ang), z), 0.007, M_METAL, role="fg"))
        else:
            continue        # the booth glass is built with the booth
        OBJS["fg"][f["id"]] = parts
        if f.get("occupiedOnly"):
            for o in parts:
                o.hide_render = True          # not in the plate: shown only at an occupied place


def build_shapes():
    """Rough silhouettes of each kind at every spot, inside its footprint: only for judging proportion (job 'shapes')."""
    def cyl(name, p1, p2, rad):
        o = rod(name, p1, p2, rad, M_SHAPE, seg=24, role="shape")
        made.append(o)

    def blk(name, cx, cy, z0, w, d, h):
        made.append(boxc(name, cx, cy, z0, w, d, h, M_SHAPE, role="shape"))

    def tripod(n, x, y, z, top, spread=0.28):
        cyl(n + "_pole", (x, y, z), (x, y, z + top), 0.012)
        for a in range(3):
            ang = a * 2 * math.pi / 3 + 0.5
            cyl(n + "_leg%d" % a, (x, y, z + 0.3), (x + spread * math.cos(ang), y + spread * math.sin(ang), z), 0.008)

    for s in SPOTS:
        made = []
        x, y, z = s["pos"]
        n = "shape_" + s["id"]
        k = s["kind"]
        if k == "kit":
            cyl(n + "_kick", (x, y - 0.45, z + 0.28), (x, y - 0.0, z + 0.28), 0.28)
            cyl(n + "_snare", (x - 0.42, y - 0.05, z + 0.58), (x - 0.42, y - 0.05, z + 0.72), 0.18)
            cyl(n + "_tom1", (x - 0.17, y - 0.12, z + 0.78), (x - 0.15, y - 0.02, z + 0.98), 0.15)
            cyl(n + "_tom2", (x + 0.17, y - 0.12, z + 0.78), (x + 0.15, y - 0.02, z + 0.98), 0.17)
            cyl(n + "_floortom", (x + 0.52, y + 0.12, z + 0.22), (x + 0.52, y + 0.12, z + 0.66), 0.22)
            cyl(n + "_throne", (x, y + 0.55, z), (x, y + 0.55, z + 0.55), 0.18)
            for nm, cx, cy, cz, rr in (("hat", -0.78, 0.05, 0.95, 0.18), ("crashL", -0.62, -0.45, 1.55, 0.25),
                                        ("crashR", 0.55, -0.42, 1.65, 0.26), ("ride", 0.85, 0.15, 1.2, 0.30)):
                cyl(n + "_" + nm, (x + cx, y + cy, z + cz), (x + cx, y + cy, z + cz + 0.012), rr)
                cyl(n + "_" + nm + "_st", (x + cx, y + cy, z), (x + cx, y + cy, z + cz), 0.012)
        elif k == "amp":
            blk(n + "_cab", x, y, z, 0.78, 0.40, 1.05)
            blk(n + "_head", x, y + 0.02, z + 1.05, 0.74, 0.30, 0.30)
        elif k == "stand":
            tripod(n, x, y + 0.08, z, 0.55, 0.18)
            blk(n + "_body", x, y, z + 0.22, 0.36, 0.09, 0.46)
            blk(n + "_neck", x, y + 0.03, z + 0.68, 0.05, 0.03, 0.38)
            blk(n + "_head", x, y + 0.04, z + 1.04, 0.08, 0.03, 0.10)
        elif k == "mic":
            top = s["fp"][2] - 0.15
            pole = top - 0.45
            tripod(n, x, y, z, pole)
            end = (x + 0.20, y - 0.16, z + top)
            cyl(n + "_boom", (x - 0.12, y + 0.10, z + pole - 0.10), end, 0.009)
            cyl(n + "_mic", end, (end[0] + 0.02, end[1] - 0.09, end[2] - 0.02), 0.025)
        elif k == "keys":
            blk(n + "_board", x, y, z + 0.86, 1.30, 0.34, 0.12)
            for sg in (-1, 1):
                cyl(n + "_x%d" % sg, (x - 0.45, y - sg * 0.2, z), (x - 0.45, y + sg * 0.2, z + 0.84), 0.015)
                cyl(n + "_y%d" % sg, (x + 0.45, y - sg * 0.2, z), (x + 0.45, y + sg * 0.2, z + 0.84), 0.015)
            cyl(n + "_stool", (x, y + 0.10, z), (x, y + 0.10, z + 0.5), 0.15)
        OBJS.setdefault("shape", {})[s["id"]] = made
        for o in made:
            o.hide_render = True


# ----------------------------------------------------------------------------- camera
cam_cfg = R["camera"]
CAM_POS = Vector(cam_cfg["position"])
CAM_ROT = Euler([math.radians(a) for a in cam_cfg["rotation"]], "XYZ").to_matrix()
FOCAL = cam_cfg["lens"] / cam_cfg["sensor"] * MW     # master pixels


def build_camera():
    cd = bpy.data.cameras.new("cam")
    cam = bpy.data.objects.new("cam", cd)
    scene.collection.objects.link(cam)
    scene.camera = cam
    cam.location = CAM_POS
    cam.rotation_euler = [math.radians(a) for a in cam_cfg["rotation"]]
    cd.lens, cd.sensor_width, cd.sensor_fit = cam_cfg["lens"], cam_cfg["sensor"], cam_cfg["sensorFit"]
    cd.clip_start, cd.clip_end = cam_cfg["clip"]
    cd.dof.use_dof = False
    return cam


def project(p):
    """World point -> master pixel (x right, y down)."""
    c = CAM_ROT.transposed() @ (Vector(p) - CAM_POS)
    return MW / 2 + FOCAL * c.x / -c.z, MH / 2 - FOCAL * c.y / -c.z


def ray_dir(px, py):
    return (CAM_ROT @ Vector(((px - MW / 2) / FOCAL, -(py - MH / 2) / FOCAL, -1.0))).normalized()


FORWARD = (CAM_ROT @ Vector((0, 0, -1))).normalized()

# ----------------------------------------------------------------------------- build
build_room()
build_front_wall()
build_fabric_panels()
build_practicals()
build_lights()
build_track_lights()
build_spots()
build_foreground()
build_shapes()
cam = build_camera()
for o in OBJS["ctrl"]:
    o.visible_camera = bool(R["controlRoom"].get("seenByCamera"))

r = scene.render
r.engine = "CYCLES"
r.resolution_x, r.resolution_y, r.resolution_percentage = W, H, 100
scene.cycles.use_denoising = True
scene.cycles.denoiser = "OPENIMAGEDENOISE"
scene.cycles.max_bounces = 6
scene.cycles.caustics_reflective = scene.cycles.caustics_refractive = False
scene.cycles.sample_clamp_indirect = 10
scene.cycles.seed = 0
scene.view_settings.view_transform = "Filmic"
scene.view_settings.look = "Medium High Contrast"
scene.view_settings.exposure = float(os.environ.get("LIVEROOM_EXPOSURE", R["lights"].get("exposure", 0.0)))
world = bpy.data.worlds.new("world")
world.use_nodes = True
world.node_tree.nodes["Background"].inputs["Color"].default_value = (0.02, 0.02, 0.022, 1)
scene.world = world
if DEVICE == "GPU":
    prefs = bpy.context.preferences.addons["cycles"].preferences
    prefs.compute_device_type = "METAL"
    prefs.get_devices()
    for dev in prefs.devices:
        dev.use = dev.type == "METAL"
    scene.cycles.device = "GPU"

# the labels' own view layer, drawn over the room by the compositor
VL_ROOM = scene.view_layers[0]
VL_ROOM.name = "room"
VL_LAB = scene.view_layers.new("labels")
VL_ROOM.layer_collection.children["labels"].exclude = True
VL_LAB.layer_collection.children["room"].exclude = True
VL_LAB.use = False
bpy.context.view_layer.update()


def band_app_running():
    """The band's installed app: any Live Room that is not a test copy from build-drums."""
    lines = subprocess.run(["ps", "-axo", "comm"], capture_output=True, text=True).stdout.splitlines()
    return [l for l in lines if l.strip().endswith("/Contents/MacOS/Live Room") and "/build-drums/" not in l]


TIMES = []


def render(path, label):
    running = band_app_running()
    if running:
        raise SystemExit("STOPPED: the band's app is running (%s). Rendering paused." % running[0])
    s = r.image_settings
    s.file_format, s.color_mode, s.color_depth, s.compression = "PNG", "RGB", "8", 15
    scene.cycles.samples = SAMPLES
    t = time.time()
    bpy.ops.render.render(write_still=False)
    sec = time.time() - t
    bpy.data.images["Render Result"].save_render(path)
    TIMES.append(dict(label=label, seconds=round(sec, 1), size=[W, H], samples=SAMPLES, device=DEVICE))
    print("RENDERED %-12s %7.1f s  %dx%d, %d samples, %s" % (label, sec, W, H, SAMPLES, DEVICE))
    return path


def load_png(path):
    im = bpy.data.images.load(path)
    im.colorspace_settings.name = "Non-Color"
    w, h = im.size
    a = np.empty(w * h * im.channels, dtype=np.float32)
    im.pixels.foreach_get(a)
    c = im.channels
    bpy.data.images.remove(im)
    return np.clip(np.round(a.reshape(h, w, c)[::-1, :, :3] * 255), 0, 255).astype(np.uint8)


def mark_safe(a, color=(255, 214, 0), t=None):
    a = a.copy()
    t = t or max(2, round(4 * SCALE))
    x0, y0, w, h = [round(v * SCALE) for v in SAFE]
    a[y0:y0 + t, x0:x0 + w] = color
    a[y0 + h - t:y0 + h, x0:x0 + w] = color
    a[y0:y0 + h, x0:x0 + t] = color
    a[y0:y0 + h, x0 + w - t:x0 + w] = color
    return a


# ----------------------------------------------------------------------------- jobs
def job_plain():
    p = render(os.path.join(OUT, "master.png"), "master")
    pngio.write(os.path.join(OUT, "master_safe.png"), mark_safe(load_png(p)))


def job_four():
    keep = FOUR
    for sid, o in OBJS["spot"].items():
        o.hide_render = SPOT[sid]["station"] not in keep
    show_cues(keep)
    p = render(os.path.join(OUT, "four.png"), "four")
    pngio.write(os.path.join(OUT, "four_safe.png"), mark_safe(load_png(p)))
    for o in OBJS["spot"].values():
        o.hide_render = False
    show_cues(set())


FOUR = {"d1", "s3", "s4", "v1"}     # drums, guitar, bass, singer by the order of preference


def show_cues(stations):
    for f in R["foreground"]:
        if f.get("occupiedOnly"):
            st = f["id"].split(".")[1]
            on = st in stations or (st == "v" and bool(stations & {"v1", "v2", "v3"}))
            for o in OBJS["fg"][f["id"]]:
                o.hide_render = not on


def job_shapes(stations=None, name="shapes"):
    show_cues(stations if stations is not None else {st["id"] for st in R["stations"]})
    for sid, o in OBJS["spot"].items():
        o.hide_render = True
        for p in OBJS["shape"][sid]:
            p.hide_render = stations is not None and SPOT[sid]["station"] not in stations
    p = render(os.path.join(OUT, name + ".png"), name)
    pngio.write(os.path.join(OUT, name + "_safe.png"), mark_safe(load_png(p)))
    show_cues(set())
    for sid, o in OBJS["spot"].items():
        o.hide_render = False
        for p in OBJS["shape"][sid]:
            p.hide_render = True


def job_labels():
    tinted = {}
    for sid, o in OBJS["spot"].items():
        k = SPOT[sid]["kind"]
        tinted[k] = tinted.get(k) or grey("tint_" + k, 0, 0.6, color=KIND_TINT[k])
        o.data.materials[0] = tinted[k]
    made = []
    for s in SPOTS:
        x, y, z = s["pos"]
        w, d, h = s["fp"]
        m = emission("line_" + s["kind"], KIND_TINT[s["kind"]], 4.0)
        lw, lz = 0.03, z + 0.004
        for nm, (a0, a1, b0, b1) in {"f": (x - w / 2, x + w / 2, y - d / 2, y - d / 2 + lw), "b": (x - w / 2, x + w / 2, y + d / 2 - lw, y + d / 2),
                                       "l": (x - w / 2, x - w / 2 + lw, y - d / 2, y + d / 2), "r": (x + w / 2 - lw, x + w / 2, y - d / 2, y + d / 2)}.items():
            made.append(box("fp_%s_%s" % (s["id"], nm), a0, a1, b0, b1, z, lz + 0.006 if z == 0 else z + 0.01, m))
        # the label: in its own layer (always on top), facing the camera, sized by distance
        dist = (Vector((x, y - d / 2, z + h)) - CAM_POS).dot(FORWARD)
        cu = bpy.data.curves.new("lab_" + s["id"], "FONT")
        cu.body = s["id"]
        cu.size = 0.0115 * dist
        cu.align_x, cu.align_y = "CENTER", "BOTTOM"
        lo = bpy.data.objects.new("lab_" + s["id"], cu)
        LABEL_COLL.objects.link(lo)
        lo.data.materials.append(emission("label_text", (1.0, 1.0, 1.0), 6.0))
        lo.location = (x, y - d / 2, z + h + 0.03 * dist / 10)
        lo.rotation_euler = [math.radians(a) for a in cam_cfg["rotation"]]
        bg = bpy.data.curves.new("labbg_" + s["id"], "FONT")
        bg.body = s["id"]
        bg.size, bg.align_x, bg.align_y = cu.size, "CENTER", "BOTTOM"
        bg.offset = 0.0
        bg.extrude = 0.0
        bg.bevel_depth = 0.006 * dist / 10
        bo = bpy.data.objects.new("labbg_" + s["id"], bg)
        LABEL_COLL.objects.link(bo)
        bo.data.materials.append(emission("label_halo", (0.0, 0.0, 0.0), 0.0))
        bo.location = lo.location - FORWARD * -0.01      # just behind the text
        bo.rotation_euler = lo.rotation_euler
        made += [lo, bo]
    VL_LAB.use = True
    scene.use_nodes = True
    nt = scene.node_tree
    for n in list(nt.nodes):
        nt.nodes.remove(n)
    rl_room = nt.nodes.new("CompositorNodeRLayers")
    rl_room.layer = "room"
    rl_lab = nt.nodes.new("CompositorNodeRLayers")
    rl_lab.layer = "labels"
    over = nt.nodes.new("CompositorNodeAlphaOver")
    comp = nt.nodes.new("CompositorNodeComposite")
    nt.links.new(rl_room.outputs["Image"], over.inputs[1])
    nt.links.new(rl_lab.outputs["Image"], over.inputs[2])
    nt.links.new(over.outputs["Image"], comp.inputs["Image"])
    r.film_transparent = True
    p = render(os.path.join(OUT, "labels.png"), "labels")
    pngio.write(os.path.join(OUT, "labels_safe.png"), mark_safe(load_png(p)))
    # restore
    r.film_transparent = False
    scene.use_nodes = False
    VL_LAB.use = False
    for sid, o in OBJS["spot"].items():
        o.data.materials[0] = M_GEAR
    for o in made:
        bpy.data.objects.remove(o)


# Room-area shapes for the crops: the window less the shell strip (36), Stage toolbar (32), hover-help line (22),
# the marker strip under the picture (72, an assumption until the phase-1 design sets it) and, for windows with
# a title bar, 28. Player settings closed (the room takes the full width); the 380 px open case is the narrowest shape.
CHROME = 36 + 32 + 22 + 72 + 28
WINDOWS = [("1240x775_16x10", 1240, 775, 0), ("1240x698_16x9", 1240, 698, 0), ("2560x1600_16x10", 2560, 1600, 0),
           ("2560x1440_16x9", 2560, 1440, 0), ("1240x775_16x10_settings380", 1240, 775, 380)]


def crop_box(aspect):
    """The plan's rule (3.5): the safe frame whole and as large as possible; the rest from the master's margin."""
    sx, sy, sw, sh = SAFE
    if aspect >= sw / sh:
        h, w = sh, sh * aspect
    else:
        w, h = sw, sw / aspect
    x0 = sx + sw / 2 - w / 2
    above = (h - sh) * SAFE[1] / (MH - sh) if MH > sh else 0      # spare height split as the master's own margins
    y0 = sy - above
    x0 = min(max(x0, 0), MW - w) if w <= MW else (MW - w) / 2
    y0 = min(max(y0, 0), MH - h) if h <= MH else (MH - h) / 2
    return x0, y0, w, h


def job_crops():
    src = os.path.join(OUT, "master.png")
    a = load_png(src)
    os.makedirs(os.path.join(OUT, "crops"), exist_ok=True)
    info = []
    for name, ww, wh, settings in WINDOWS:
        rw, rh = ww - settings, wh - CHROME
        x0, y0, w, h = crop_box(rw / rh)
        X0, Y0 = round(max(x0, 0) * SCALE), round(max(y0, 0) * SCALE)
        X1, Y1 = round(min(x0 + w, MW) * SCALE), round(min(y0 + h, MH) * SCALE)
        c = a[Y0:Y1, X0:X1]
        pngio.write(os.path.join(OUT, "crops", name + ".png"), c)
        fits = x0 >= 0 and y0 >= 0 and x0 + w <= MW and y0 + h <= MH
        info.append(dict(window=name, roomArea=[rw, rh], aspect=round(rw / rh, 3), masterBox=[round(x0), round(y0), round(w), round(h)],
                         withinMaster=fits, safeScale=round(min(rw / SAFE[2], rh / SAFE[3]), 3)))
        print("CROP %-28s room %4dx%-4d aspect %.2f  master box %s  within master %s" % (name, rw, rh, rw / rh, [round(v) for v in (x0, y0, w, h)], fits))
    json.dump(info, open(os.path.join(OUT, "crops", "crops.json"), "w"), indent=1)


# ----------------------------------------------------------------------------- checks (ray casts against the block-out)
def bvh_of(objs):
    dg = bpy.context.evaluated_depsgraph_get()
    verts, polys = [], []
    for o in objs:
        oe = o.evaluated_get(dg)
        me = oe.to_mesh()
        mw = o.matrix_world
        base = len(verts)
        verts += [mw @ v.co for v in me.vertices]
        polys += [[base + i for i in p.vertices] for p in me.polygons]
        oe.to_mesh_clear()
    return BVHTree.FromPolygons(verts, polys) if polys else None


def corners(s):
    x, y, z = s["pos"]
    w, d, h = s["fp"]
    return [(x + sx * w / 2, y + sy * d / 2, z + sz * h) for sx in (-1, 1) for sy in (-1, 1) for sz in (0, 1)]


def pbox(points, step):
    ps = [project(p) for p in points]
    xs, ys = [p[0] for p in ps], [p[1] for p in ps]
    return (max(0, int(min(xs) // step)), max(0, int(min(ys) // step)), min(MW // step, int(max(xs) // step) + 1), min(MH // step, int(max(ys) // step) + 1))


def cast(tree, o, dvec):
    if tree is None:
        return math.inf
    hit = tree.ray_cast(o, dvec)
    return hit[3] if hit[0] is not None else math.inf


def cue_home(fid):
    st = fid.split(".")[1]
    if st == "v":
        return (0.05, 2.70)
    if st == "d1":
        return (1.45, 11.15)
    for sp in SPOTS:
        if sp["station"] == st and sp["kind"] in ("amp", "keys", "kit"):
            return tuple(sp["pos"][:2])


def cue_search(depth, step):
    """For each cue mixer: the nearest place around its station's home whose box (0.25 x 0.08 x 0.15 at 1.2 m)
    covers the fewest spot pixels (shape mode), 0.12 m clear of every footprint, inside the usable floor."""
    rz = R["riser"]
    rx0, rx1 = rz["centre"][0] - rz["size"][0] / 2, rz["centre"][0] + rz["size"][0] / 2
    ry0, ry1 = rz["centre"][1] - rz["size"][1] / 2, rz["centre"][1] + rz["size"][1] / 2
    out = {}
    for f in R["foreground"]:
        if f["kind"] != "cueMixer":
            continue
        hx, hy = cue_home(f["id"])
        best = None
        for dxi in range(-14, 15):
            for dyi in range(-8, 13):
                x, y = hx + dxi * 0.1, hy + dyi * 0.1
                if not (-UX + 0.15 < x < UX - 0.15 and 0.4 < y < D - T - 0.15):
                    continue
                if any(abs(x - sp["pos"][0]) < sp["fp"][0] / 2 + 0.12 + 0.125 and abs(y - sp["pos"][1]) < sp["fp"][1] / 2 + 0.12 + 0.04 for sp in SPOTS):
                    continue
                on_riser = rx0 + 0.15 < x < rx1 - 0.15 and ry0 + 0.15 < y < ry1 - 0.15
                if (rx0 - 0.2 < x < rx1 + 0.2 and ry0 - 0.2 < y < ry1 + 0.2) and not on_riser:
                    continue
                z = rz["size"][2] if on_riser else 0.0
                c = [(x + sx * 0.125, y + sy * 0.04, z + 1.2 + sz * 0.075) for sx in (-1, 1) for sy in (-1, 1) for sz in (-1, 1)]
                bx0, by0, bx1, by1 = pbox(c, step)
                dist = (Vector((x, y, z + 1.2)) - CAM_POS).length
                cover = 0
                for sid, ((ax0, ay0, ax1, ay1), da) in depth.items():
                    X0, Y0, X1, Y1 = max(ax0, bx0), max(ay0, by0), min(ax1, bx1), min(ay1, by1)
                    if X0 < X1 and Y0 < Y1:
                        a = da[Y0 - ay0:Y1 - ay0, X0 - ax0:X1 - ax0]
                        cover += int((np.isfinite(a) & (a > dist)).sum()) * step * step
                key = (cover // 100, math.hypot(x - f["pos"][0], y - f["pos"][1]))
                if best is None or key < best[0]:
                    best = (key, [round(x, 2), round(y, 2), z], cover)
        out[f["id"]] = dict(now=f["pos"], best=best[1], coverPx=best[2])
    return out


def tag_checks(depth, step):
    """Design/03-stage.md P2: each place's name tag at the smallest room area. On the floor just in front of the
    place's front-most item; if nearer gear (largest items, silhouettes) hides that floor, above its largest item.
    Checks: inside the safe frame; tags 4 pt apart (each tag's width 64 to 120 pt is the widest that keeps that
    gap); a tag covers at most 15% of any item; a floating tag never over a nearer place's gear. A place that fails
    gets a suggested tag offset (sideways first) for room.json."""
    tg = R["tags"]
    pt = SAFE[2] / tg["safeWidthPt"]               # master px per pt
    tw, th, gap = tg["widthPt"] * pt, tg["heightPt"] * pt, tg["gapPt"] * pt
    pix_total = {sid: max(1, int(np.isfinite(dm[1]).sum())) for sid, dm in depth.items()}

    def gear_pixels(rect, nearer_than=None, skip_station=None):
        gx0, gy0, gx1, gy1 = [int(v // step) for v in rect]
        out = {}
        for sid, ((ax0, ay0, ax1, ay1), da) in depth.items():
            if skip_station and SPOT[sid]["station"] == skip_station:
                continue
            X0, Y0, X1, Y1 = max(ax0, gx0), max(ay0, gy0), min(ax1, gx1), min(ay1, gy1)
            if X0 < X1 and Y0 < Y1:
                a = da[Y0 - ay0:Y1 - ay0, X0 - ax0:X1 - ax0]
                m = np.isfinite(a) if nearer_than is None else (np.isfinite(a) & (a < nearer_than))
                n = int(m.sum())
                if n:
                    out[sid] = n
        return out

    def place(st, ov):
        spots = [SPOT[sp["id"]] for sp in st["spots"]]
        cx = sum(s["pos"][0] for s in spots) / len(spots)
        if st["id"] == "d1":
            r = R["riser"]
            fy, fz = r["centre"][1] - r["size"][1] / 2 - tg["floorInFront"], 0.0
        elif st["id"] == "v4":
            w = R["booth"]["window"]
            cx, fy, fz = (w["x"][0] + w["x"][1]) / 2, D - T - 0.02, w["z"][0]
        else:
            front = min(spots, key=lambda s: s["pos"][1] - s["fp"][1] / 2)
            fy, fz = front["pos"][1] - front["fp"][1] / 2 - tg["floorInFront"], 0.0
        cx += ov.get("dx", 0.0)
        fy += ov.get("dy", 0.0)
        ax, ay = project((cx, fy, fz))
        floor_rect = (ax - tw / 2, ay - th / 2, ax + tw / 2, ay + th / 2)
        hid = sum(gear_pixels(floor_rect, (Vector((cx, fy, fz)) - CAM_POS).length, st["id"]).values()) * step * step / (tw * th)
        floating = ov.get("float", st["id"] != "v4" and hid > tg["floatIfFloorHidden"])
        over = {}
        if floating:
            big = max(spots, key=lambda s: s["fp"][0] * s["fp"][1] * s["fp"][2])
            top = min(project(c)[1] for c in corners(big))
            bx = project((big["pos"][0] + ov.get("floatDx", 0.0), big["pos"][1], big["pos"][2] + big["fp"][2]))[0]
            bottom = top - (tg["floatAbovePt"] + tg["tickPt"]) * pt
            rect = (bx - tw / 2, bottom - th, bx + tw / 2, bottom)
            gdist = (Vector((big["pos"][0], big["pos"][1], big["pos"][2] + big["fp"][2])) - CAM_POS).length
            over = gear_pixels(rect, gdist, st["id"])
        else:
            rect = floor_rect
        cover = ("", 0.0)
        for sid, n in gear_pixels(rect, None, st["id"]).items():
            if n / pix_total[sid] > cover[1]:
                cover = (sid, round(n / pix_total[sid], 3))
        inside = rect[0] >= SAFE[0] and rect[1] >= SAFE[1] and rect[2] <= SAFE[0] + SAFE[2] and rect[3] <= SAFE[1] + SAFE[3]
        return dict(name=st.get("name", st["id"]), floating=bool(floating), floorHidden=round(hid, 2), offset=ov,
                    rect=[round(v) for v in rect], anchor=[round((rect[0] + rect[2]) / 2), round(rect[3] if floating else (rect[1] + rect[3]) / 2)],
                    overNearerGearPx=sum(over.values()) * step * step, overNearer=sorted(over), itemCover=list(cover), insideSafe=inside)

    def widths(res):
        for k, q in res.items():
            cx = (q["rect"][0] + q["rect"][2]) / 2
            width, near = tg["widthPt"], []
            for o, r2 in res.items():
                if o != k and q["rect"][1] < r2["rect"][3] + gap and r2["rect"][1] < q["rect"][3] + gap:
                    room = (abs(cx - (r2["rect"][0] + r2["rect"][2]) / 2) - gap) / pt
                    if room < tg["widthPt"]:
                        near.append(o)
                        width = min(width, room)
            q["tagWidthPt"] = round(max(tg["minWidthPt"], width))
            q["narrowedBy"] = near
            q["tooClose"] = width < tg["minWidthPt"]
            q["ok"] = q["insideSafe"] and not q["overNearerGearPx"] and q["itemCover"][1] <= tg["maxItemCover"] and not q["tooClose"]

    res = {st["id"]: place(st, st.get("tag", {})) for st in R["stations"]}
    widths(res)
    for st in R["stations"]:
        k = st["id"]
        if res[k]["ok"]:
            continue
        best = None
        for fl in (False, True):
            for dyi in (0, 1, -1, 2, 3):
                for dxi in range(-14, 15):
                    ov = dict(float=fl, dy=dyi * 0.1) if not fl else dict(float=True, floatDx=dxi * 0.1)
                    if not fl:
                        ov["dx"] = dxi * 0.1
                    elif dyi:
                        continue
                    trial = dict(res)
                    trial[k] = place(st, ov)
                    widths(trial)
                    if trial[k]["ok"] and all(trial[o]["ok"] or not res[o]["ok"] for o in trial):
                        key = (abs(dxi) + 2 * abs(dyi), fl)
                        if best is None or key < best[0]:
                            best = (key, ov)
        res[k]["suggest"] = best[1] if best else None
    return res


def job_checks(step=2, mode="box"):
    """mode 'box': every spot's footprint as a solid box, target and occluders (the conservative bound).
    mode 'shape': the rough silhouettes (build_shapes) as target and occluders (closer to real gear)."""
    t0 = time.time()
    geo = {sid: ([o] if mode == "box" else OBJS["shape"][sid]) for sid, o in OBJS["spot"].items()}
    spot_tree = {sid: bvh_of(g) for sid, g in geo.items()}
    others_tree = {sid: bvh_of([o for k, g in geo.items() if k != sid for o in g]) for sid in geo}
    fixed = [o for o in ROOM_COLL.objects if o.type == "MESH" and o.get("role") == "room"]
    room_tree = bvh_of(fixed)
    fg_tree = {fid: bvh_of(parts) for fid, parts in OBJS["fg"].items()}
    fg_all = bvh_of([p for parts in OBJS["fg"].values() for p in parts])
    win = R["booth"]["window"]
    win_obj = box("check_window", win["x"][0], win["x"][1], D - 0.001, D, win["z"][0], win["z"][1], M_GLASS, role="check")
    win_tree = bvh_of([win_obj])
    bpy.data.objects.remove(win_obj)

    depth = {}         # sid -> (bbox, array of own depth, inf = miss)
    res = {}
    for s in SPOTS:
        sid = s["id"]
        bx0, by0, bx1, by1 = pbox(corners(s), step)
        own = np.full((by1 - by0, bx1 - bx0), np.inf, dtype=np.float32)
        occ_n = np.zeros_like(own, dtype=bool)
        occ_room = np.zeros_like(own, dtype=bool)
        occ_fg = np.zeros_like(own, dtype=bool)
        through_win = np.zeros_like(own, dtype=bool)
        covers_win = np.zeros_like(own, dtype=bool)
        fg_cover = {}
        for j in range(by0, by1):
            for i in range(bx0, bx1):
                dv = ray_dir((i + 0.5) * step, (j + 0.5) * step)
                ds = cast(spot_tree[sid], CAM_POS, dv)
                if ds == math.inf:
                    continue
                jj, ii = j - by0, i - bx0
                own[jj, ii] = ds
                occ_n[jj, ii] = cast(others_tree[sid], CAM_POS, dv) < ds
                occ_room[jj, ii] = cast(room_tree, CAM_POS, dv) < ds
                if cast(fg_all, CAM_POS, dv) < ds:
                    occ_fg[jj, ii] = True
                    for fid, tr in fg_tree.items():
                        if cast(tr, CAM_POS, dv) < ds:
                            fg_cover[fid] = fg_cover.get(fid, 0) + 1
                dw = cast(win_tree, CAM_POS, dv)
                through_win[jj, ii] = dw < ds
                covers_win[jj, ii] = ds < dw < math.inf
        hit = np.isfinite(own)
        n = int(hit.sum())
        depth[sid] = ((bx0, by0, bx1, by1), own)
        vis_n = hit & ~occ_n
        vis_nr = vis_n & ~occ_room
        vis_all = vis_nr & ~occ_fg
        res[sid] = dict(pixels=n, step=step,
                        visibleNeighbours=round(float(vis_n.sum()) / n, 3) if n else 0.0,
                        visibleNeighboursRoom=round(float(vis_nr.sum()) / n, 3) if n else 0.0,
                        visibleAll=round(float(vis_all.sum()) / n, 3) if n else 0.0,
                        foreground={k: round(v / n, 3) for k, v in sorted(fg_cover.items(), key=lambda kv: -kv[1])},
                        coversBoothWindow=int((hit & covers_win).sum()) * step * step)
        if sid == "v4.mic":
            res[sid]["seenThroughWindow"] = round(float((hit & through_win).sum()) / n, 3)
            res[sid]["seenThroughWindowClear"] = round(float((hit & through_win & ~occ_n & ~occ_fg).sum()) / n, 3)
    print("visibility casts: %.1f s" % (time.time() - t0))

    # who blocks whom (pixels of the neighbour in front, as a share of the spot)
    blockers = {}
    for s in SPOTS:
        sid = s["id"]
        (ax0, ay0, ax1, ay1), da = depth[sid]
        for t in SPOTS:
            if t["id"] == sid:
                continue
            (bx0, by0, bx1, by1), db = depth[t["id"]]
            x0, y0, x1, y1 = max(ax0, bx0), max(ay0, by0), min(ax1, bx1), min(ay1, by1)
            if x0 >= x1 or y0 >= y1:
                continue
            a = da[y0 - ay0:y1 - ay0, x0 - ax0:x1 - ax0]
            b = db[y0 - by0:y1 - by0, x0 - bx0:x1 - bx0]
            infront = int((np.isfinite(a) & (b < a)).sum())
            if infront:
                blockers.setdefault(sid, {})[t["id"]] = round(infront / res[sid]["pixels"], 3)
    for sid in res:
        res[sid]["blockedBy"] = dict(sorted(blockers.get(sid, {}).items(), key=lambda kv: -kv[1]))

    # draw order: by the floor point's distance along the view; checked against per-pixel depth for every overlapping pair
    def view_depth(s):
        x, y, z = s["pos"]
        return (Vector((x, y, z)) - CAM_POS).dot(FORWARD)
    ranked = sorted(SPOTS, key=lambda s: -view_depth(s))      # far first
    order = {s["id"]: i + 1 for i, s in enumerate(ranked)}   # larger = nearer the camera
    pairs = []
    for i, s in enumerate(SPOTS):
        for t in SPOTS[i + 1:]:
            (ax0, ay0, ax1, ay1), da = depth[s["id"]]
            (bx0, by0, bx1, by1), db = depth[t["id"]]
            x0, y0, x1, y1 = max(ax0, bx0), max(ay0, by0), min(ax1, bx1), min(ay1, by1)
            if x0 >= x1 or y0 >= y1:
                continue
            a = da[y0 - ay0:y1 - ay0, x0 - ax0:x1 - ax0]
            b = db[y0 - by0:y1 - by0, x0 - bx0:x1 - bx0]
            both = np.isfinite(a) & np.isfinite(b)
            nb = int(both.sum())
            if not nb:
                continue
            a_front = int((both & (a < b)).sum())
            near, far = (s, t) if order[s["id"]] > order[t["id"]] else (t, s)
            near_front = a_front if near is s else nb - a_front
            pairs.append(dict(near=near["id"], far=far["id"], overlap=nb, nearInFront=near_front,
                              ok=near_front == nb, orderNear=order[near["id"]], orderFar=order[far["id"]]))

    # safe frame margins (box corners), wall clearance and footprint gaps
    sx, sy, sw, sh = SAFE
    for s in SPOTS:
        ps = [project(p) for p in corners(s)]
        xs, ys = [p[0] for p in ps], [p[1] for p in ps]
        m = dict(left=round(min(xs) - sx), right=round(sx + sw - max(xs)), top=round(min(ys) - sy), bottom=round(sy + sh - max(ys)))
        x, y, z = s["pos"]
        w, d, h = s["fp"]
        res[s["id"]].update(order=order[s["id"]], safeMargins=m, insideSafe=min(m.values()) >= 0,
                            anchor=[round(v) for v in project((x, y, z))],
                            wallClearance=round(min(UX - (x + w / 2), (x - w / 2) + UX), 3) if s["id"] != "v4.mic" else None)

    def rect(s):
        x, y, _ = s["pos"]
        w, d, _ = s["fp"]
        return (x - w / 2, x + w / 2, y - d / 2, y + d / 2)

    def gap(a, b):
        dx = max(b[0] - a[1], a[0] - b[1], 0)
        dy = max(b[2] - a[3], a[2] - b[3], 0)
        return math.hypot(dx, dy)
    gaps = sorted(({"a": s["id"], "b": t["id"], "gap": round(gap(rect(s), rect(t)), 3)}
                   for i, s in enumerate(SPOTS) for t in SPOTS[i + 1:] if s["station"] != "v4" and t["station"] != "v4"), key=lambda g: g["gap"])
    fixtures = {g["id"]: (g["centre"][0] - g["size"][0] / 2, g["centre"][0] + g["size"][0] / 2, g["centre"][1] - g["size"][1] / 2, g["centre"][1] + g["size"][1] / 2)
                for g in R["treatment"]["gobos"]}
    dr = R["treatment"]["drape"]
    fixtures["drape"] = (HW - dr["depth"] - 0.02, HW - 0.02, dr["y"][0], dr["y"][1])
    fixtures["isoDoorSwing"] = (-HW + T, -HW + T + 0.9, R["isoDoor"]["y"][0], R["isoDoor"]["y"][1])
    for f in R["foreground"]:
        if f["kind"] == "cueMixer":
            x, y, _ = f["pos"]
            fixtures[f["id"]] = (x - 0.15, x + 0.15, y - 0.15, y + 0.15)
    fix_gaps = sorted(({"spot": s["id"], "fixture": k, "gap": round(gap(rect(s), fr), 3)} for s in SPOTS for k, fr in fixtures.items()),
                      key=lambda g: g["gap"])

    cues = cue_search(depth, step) if mode == "shape" else None
    tags = tag_checks(depth, step) if mode == "shape" else None
    src = os.path.join(OUT, "shapes.png")
    if tags and os.path.exists(src):
        a = load_png(src)
        for k, q in tags.items():
            x0, y0, x1, y1 = [round(v * SCALE) for v in q["rect"]]
            col = (255, 140, 0) if q["floating"] else (0, 200, 255)
            if not q["ok"]:
                col = (255, 0, 0)
            a[max(y0, 0):y1, max(x0, 0):x1] = (a[max(y0, 0):y1, max(x0, 0):x1] * 0.35 + np.array(col) * 0.65).astype(np.uint8)
        pngio.write(os.path.join(OUT, "tags.png"), mark_safe(a))
    if "v4.mic" in res:
        q = res["v4.mic"]
        L_v4 = "v4.mic through the booth window: %.0f%% of it is in the window's opening; %.0f%% seen with every neighbour and the foreground present" % (q["seenThroughWindow"] * 100, q["seenThroughWindowClear"] * 100)
    out = dict(mode=mode, step=step, safe=SAFE, cueSearch=cues, tags=tags, master=[MW, MH], spots=res, drawOrder=pairs, gaps=gaps[:12], fixtureGaps=fix_gaps[:12],
               seconds=round(time.time() - t0, 1))
    json.dump(out, open(os.path.join(OUT, "checks_%s.json" % mode), "w"), indent=1)

    # a readable table
    L = []
    L.append("%-10s %5s %6s %6s %6s  %-22s %-30s %-5s %s" % ("spot", "order", "vis.n", "+room", "+fg", "blocked by", "foreground", "safe", "margins L/R/T/B px"))
    for s in SPOTS:
        q = res[s["id"]]
        bl = ", ".join("%s %d%%" % (k, round(v * 100)) for k, v in list(q["blockedBy"].items())[:2])
        fg = ", ".join("%s %d%%" % (k, round(v * 100)) for k, v in list(q["foreground"].items())[:2])
        m = q["safeMargins"]
        L.append("%-10s %5d %5.0f%% %5.0f%% %5.0f%%  %-22s %-30s %-5s %d/%d/%d/%d%s" % (
            s["id"], q["order"], q["visibleNeighbours"] * 100, q["visibleNeighboursRoom"] * 100, q["visibleAll"] * 100, bl, fg,
            "yes" if q["insideSafe"] else "NO", m["left"], m["right"], m["top"], m["bottom"],
            "   COVERS BOOTH WINDOW %d master px" % q["coversBoothWindow"] if q["coversBoothWindow"] else ""))
    bad = [p for p in pairs if not p["ok"]]
    L.append("")
    L.append("draw order: %d overlapping pairs, %d with the far spot in front somewhere" % (len(pairs), len(bad)))
    for p in bad:
        L.append("  %s (order %d) over %s (order %d): near in front on %d of %d px" % (p["near"], p["orderNear"], p["far"], p["orderFar"], p["nearInFront"], p["overlap"]))
    L.append("closest footprint gaps: " + "; ".join("%s-%s %.2f" % (g["a"], g["b"], g["gap"]) for g in gaps[:8]))
    L.append(L_v4)
    if cues:
        L.append("cue mixer places covering the least (master px): " + "; ".join("%s %s -> %s (%d)" % (k, v["now"][:2], v["best"][:2], v["coverPx"]) for k, v in cues.items()))
    if tags:
        L.append("")
        L.append("name tags (Design/03-stage.md P2, at 816 pt of safe frame):")
        L.append("%-6s %-17s %-9s %6s  %-24s %-20s %5s %-5s %s" % ("place", "name", "tag", "hidden", "over nearer gear", "covers item", "width", "safe", "ok"))
        for k, q in tags.items():
            L.append("%-6s %-17s %-9s %5.0f%%  %-24s %-20s %4dpt %-5s %s%s" % (
                k, q["name"], "floating" if q["floating"] else "floor", q["floorHidden"] * 100,
                ("%d px %s" % (q["overNearerGearPx"], ",".join(q["overNearer"]))) if q["overNearerGearPx"] else "none",
                ("%s %d%%" % (q["itemCover"][0], round(q["itemCover"][1] * 100))) if q["itemCover"][0] else "none",
                q["tagWidthPt"], "yes" if q["insideSafe"] else "NO", "yes" if q["ok"] else "NO",
                (("  narrowed by " + ",".join(q["narrowedBy"])) if q["narrowedBy"] else "") +
                (("  offset " + json.dumps(q["offset"])) if q["offset"] else "") +
                (("  SUGGEST " + json.dumps(q["suggest"])) if not q["ok"] else "")))
        L.append("")
    L.append("closest fixtures: " + "; ".join("%s-%s %.2f" % (g["spot"], g["fixture"], g["gap"]) for g in fix_gaps[:8]))
    L.insert(0, "visibility mode: %s (ray casts every %d master px)" % (mode, step))
    open(os.path.join(OUT, "checks_%s.txt" % mode), "w").write("\n".join(L) + "\n")
    print("\n".join(L))


JOB = {"none": lambda: None, "shapes": job_shapes, "shapes_four": lambda: job_shapes(FOUR, "shapes_four"), "plain": job_plain, "labels": job_labels, "four": job_four, "crops": job_crops, "checks_shape": lambda: job_checks(mode="shape"), "checks_box": lambda: job_checks(mode="box"), "checks": lambda: (job_checks(mode="box"), job_checks(mode="shape"))}
for j in JOBS:
    JOB[j]()
if TIMES:
    old = json.load(open(os.path.join(OUT, "times.json"))) if os.path.exists(os.path.join(OUT, "times.json")) else []
    json.dump(old + TIMES, open(os.path.join(OUT, "times.json"), "w"), indent=1)
print("DONE", OUT)

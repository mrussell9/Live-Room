"""The built-in amp's page (Design/07-built-in-amp.md A16): generic heads, cabs and the Boost, rendered front on and photoreal
in the rooms' light, as plates with the moving parts as their own layers.

    /Applications/Blender.app/Contents/MacOS/Blender -b --factory-startup -P art/amp_page.py -- <out dir> <job> [<job> ...]

Jobs:
    amp:<head>:<cab>      the Amp page: the head on the top of its cab (plate, ON light off and on)
    cab:<cab>             the Cab page: the cab with no mic (plate) and a crop per mic position (Middle, Halfway, Edge)
    pedals                the Pedals page: the board with the Boost (plate, footswitch up/down, LED off/on)
    knobs:<style>         a knob turned from 0 to 10 in 101 frames, in the page's light, on a transparent ground
    preview               puts the layers together as the app would, for looking at (preview/*.png)
Heads: plain, bright, dark, bass. Cabs: 1x12, 2x12, 4x12, 4x10. Knob styles: amp (black), cream (the bright head's), boost.

Everything here is our own, built from numbers (art/amp_shapes.py's parts; Roboto, Apache-2.0, for the few printed figures):
no maker's name, logo, badge, script plate, piping or panel layout of a known make. The panel carries no words; the app
draws the knob names. Writes <out dir>/page.json with every plate's size and, in plate pixels, the knob centres and radius,
the ON light, the input jack, the footswitch, the LED and each mic position. Refuses to render while the band's installed
app is running. Imports bpy: a build tool in art/, never in the app.
"""
import bpy, sys, os, math, json, time, subprocess
import numpy as np
from math import radians, pi, cos, sin
from mathutils import Vector
from bpy_extras.object_utils import world_to_camera_view

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
argv = sys.argv[sys.argv.index("--") + 1:]
OUT = os.path.abspath(argv[0])
JOBS = argv[1:]
os.makedirs(OUT, exist_ok=True)

saved = sys.argv
src = open(os.path.join(HERE, "render.py")).read().split("# ----------------------------------------------------------------------------- render setup")[0]
sys.argv = [saved[0], "--", "room", "unused"]
RS = {"__file__": os.path.join(HERE, "render.py"), "__name__": "render_defs"}
exec(compile(src, RS["__file__"], "exec"), RS)
sys.argv = saved
import amp_shapes as A
from pedal_shapes import Shapes

group, pbr, scene = RS["group"], RS["pbr"], bpy.context.scene
MM = 0.001
W, H = 2240, 1136                                   # a plate: 1120 x 568 points at 2x (A16)
SAMPLES = int(os.environ.get("PAGE_SAMPLES", "256"))
SCALE = float(os.environ.get("PAGE_SCALE", "1"))   # under 1: a quick look at a smaller size


def band_app_running():
    lines = subprocess.run(["ps", "-axo", "comm"], capture_output=True, text=True).stdout.splitlines()
    return [l for l in lines if l.strip().endswith("/Contents/MacOS/Live Room") and "/build-drums/" not in l]


# ----------------------------------------------------------------------------- looks
def lin(h):
    return A.lin(h)


A.MATS.update({
    "page_tolex_black": A.M((.030, .030, .032), .52, tile="tolex"), "page_tolex_cream": A.M("#D9CFB8", .50, tile="tolex"),
    "page_tolex_dark": A.M((.022, .022, .023), .58, tile="croc"), "page_tolex_grey": A.M((.075, .075, .080), .50, tile="tolex"),
    "page_cloth_dark": A.M((1, 1, 1), .80, tile="page_black"), "page_cloth_thin": A.M((1, 1, 1), .80, tile="page_black_thin"), "page_cloth_wheat": A.M((1, 1, 1), .85, tile="page_wheat"),
    "page_mesh": A.M((.045, .045, .048), .40, .7, tile="expanded"),
    "page_panel": A.M((.5, .5, .5), .35, .8), "page_panel_bright": A.M((.6, .6, .6), .3, .85), "page_panel_black": A.M((.030, .030, .032), .45, .3),
    "page_panel_bass": A.M((.11, .11, .115), .40, .5),
    "page_rail": A.M((.020, .020, .021), .50),
    "page_jewel": A.M((.30, .03, .02), .12),
    "brushed_plain": A.M((.42, .42, .43), .34, .8), "brushed_bright": A.M((.62, .61, .58), .30, .85),
})


def brushed(S):
    """The brushed metal panels, made before the parts that use them (Scene.material takes a material already there):
    fine horizontal brushing (the noise stretched along x, fast across z), its roughness following the grain."""
    for name, colour, rough in (("amp2_brushed_plain", (.30, .30, .31), .30), ("amp2_brushed_bright", (.55, .54, .51), .28)):
        if name in bpy.data.materials:
            continue
        m = pbr(name, colour, rough=rough, metallic=.85, spec=.4, aniso=.6)
        nt = m.node_tree
        b = nt.nodes["Principled BSDF"]
        co, mp, nz = nt.nodes.new("ShaderNodeTexCoord"), nt.nodes.new("ShaderNodeMapping"), nt.nodes.new("ShaderNodeTexNoise")
        mp.inputs["Scale"].default_value = (25, 25, 6000)
        nz.inputs["Detail"].default_value, nz.inputs["Scale"].default_value = 4.0, 1.0
        col, rr = nt.nodes.new("ShaderNodeMapRange"), nt.nodes.new("ShaderNodeMapRange")
        col.inputs["To Min"].default_value, col.inputs["To Max"].default_value = .88, 1.10
        rr.inputs["To Min"].default_value, rr.inputs["To Max"].default_value = rough - .06, rough + .10
        mul = nt.nodes.new("ShaderNodeMixRGB")
        mul.blend_type, mul.inputs[0].default_value, mul.inputs[1].default_value = "MULTIPLY", 1.0, (*colour, 1)
        tg = nt.nodes.new("ShaderNodeTangent")
        tg.direction_type, tg.axis = "RADIAL", "Z"
        for a, bb in ((co.outputs["Object"], mp.inputs[0]), (mp.outputs[0], nz.inputs["Vector"]), (nz.outputs["Fac"], col.inputs["Value"]), (nz.outputs["Fac"], rr.inputs["Value"]),
                      (col.outputs[0], mul.inputs[2]), (mul.outputs[0], b.inputs["Base Color"]), (rr.outputs[0], b.inputs["Roughness"])):
            nt.links.new(a, bb)


def tile_wheat(n=512):
    """A light wheat-coloured grille cloth: a plain weave in two pale threads, a little dirt."""
    u, v = A.grid(n)
    c, h = A.woven(n, 52, [np.array(A.lin(x)) for x in ("#B9A57E", "#C8B58C", "#AE9A72", "#C2AE85")], [np.array(A.lin("#A8946C")), np.array(A.lin("#BDA982"))], seed=57)
    return dict(size=(0.05, 0.05), height=h * 0.3, colour=c, alpha=0.70 + 0.28 * A.step(0.1, 0.5, h))


def tile_black(n=512, thin=False):
    """A fine black grille cloth: a basket weave of even threads, a faint sheen on the raised ones. thin: open enough that
    the speakers behind it show faintly."""
    u, v = A.grid(n)
    c, h = A.woven(n, 64, [np.array((x,) * 3) for x in (.024, .026, .025, .027)], [np.array((.019,) * 3), np.array((.022,) * 3)], dirt=.03, seed=61)
    a = (0.46 + 0.44 * A.step(0.15, 0.55, h)) if thin else (0.70 + 0.28 * A.step(0.1, 0.5, h))
    return dict(size=(0.05, 0.05), height=h * 0.3, colour=c * (1 + .35 * h[..., None]), alpha=a)


A.TILES["page_wheat"] = tile_wheat
A.TILES["page_black"] = tile_black
A.TILES["page_black_thin"] = lambda: tile_black(thin=True)

HEADS = {     # shell, grille, panel, ink (the printed scale), knob style, corners
    "plain": dict(shell="page_tolex_black", grille="page_cloth_dark", panel="brushed_plain", ink="amp_ink_dark", knob="amp", corner="amp_black_steel", h=.265),
    "bright": dict(shell="page_tolex_cream", grille="page_cloth_wheat", panel="brushed_bright", ink="amp_ink_dark", knob="cream", corner="amp_chrome2", h=.265),
    "dark": dict(shell="page_tolex_dark", grille="page_mesh", panel="page_panel_black", ink="amp_ink_white", knob="amp", corner="amp_black_steel", h=.265),
    "bass": dict(shell="page_tolex_grey", grille="page_cloth_dark", panel="page_panel_bass", ink="amp_ink_white", knob="amp", corner="amp_black_steel", h=.300, d=.30),
}
CABS = {      # width, height, depth, speakers (columns, rows, radius), open back
    "1x12": dict(w=.66, h=.46, d=.28, cols=1, rows=1, r=.150, open=True),
    "2x12": dict(w=.70, h=.50, d=.30, cols=2, rows=1, r=.150),
    "4x12": dict(w=.76, h=.76, d=.36, cols=2, rows=2, r=.152),
    "4x10": dict(w=.66, h=.64, d=.38, cols=2, rows=2, r=.127),
}
HEAD_W, HEAD_D, PANEL_H = .66, .25, .092
KNOB_X = [-.185 + k * .066 for k in range(6)]          # Gain, Bass, Middle, Treble, Presence, Volume
JACK_X, LAMP_X, SWITCH_X = -.262, .222, .272
KNOB_R = {"amp": 12.5 * MM, "cream": 12.5 * MM, "boost": 9.0 * MM}


# ----------------------------------------------------------------------------- the knob (each a group of its own: it turns)
def knob(S, name, loc, rot, style, value=5.0):
    """A skirted bakelite knob: a flat skirt with a line, a knurled body, a flat top with a white pointer line. Its axis is the
    group's +Z; its pointer the group's +Y at value 5 (12 o'clock), from 7 o'clock (0) to 5 o'clock (10)."""
    R = KNOB_R[style]
    s = R / (12.5 * MM)
    Rb = 9.4 * MM * s
    body = pbr("page_knob_" + style, (.80, .74, .60) if style == "cream" else (.011, .011, .012), rough=.30 if style == "cream" else .27, spec=.5, clearcoat=.35, cc_rough=.12)
    white = pbr("page_knob_line" + ("_dark" if style == "cream" else ""), (.02, .02, .02) if style == "cream" else (.86, .85, .82), rough=.45)
    with group(name + "_at", loc, rot):
        with group(name, (0, 0, 0), (0, 0, turn_for(value))) as g:
            S.lathe("knob_skirt", [(R, 0.0), (R, .0021 * s), (R * .975, .0029 * s), (Rb + .0004, .0033 * s)], body, seg=64, bottom=False)
            ribs = 40

            def flute(a, r, z):
                if not .0040 * s < z < .0146 * s:
                    return r
                t = (a * ribs / (2 * pi)) % 1.0
                return r - .00042 * s * max(0.0, 1 - (abs(t - .5) / .34) ** 2)
            S.lathe("knob_body", [(Rb + .0004, .0033 * s), (Rb, .0037 * s), (Rb, .0146 * s), (Rb * .975, .0156 * s), (Rb * .93, .0160 * s), (Rb * .4, .0162 * s), (.0001, .0162 * s)],
                    body, seg=ribs * 4, flute=flute, smooth=55, bottom=False)
            S.obj("knob_line", [(-.00055 * s, Rb * .18, .01625 * s), (.00055 * s, Rb * .18, .01625 * s), (.00055 * s, Rb * .86, .01612 * s), (-.00055 * s, Rb * .86, .01612 * s)], [(0, 1, 2, 3)], white)
            S.obj("knob_skirt_line", [(-.0005 * s, Rb + .0007, .00318 * s), (.0005 * s, Rb + .0007, .00318 * s), (.0005 * s, R - .0006, .00245 * s), (-.0005 * s, R - .0006, .00245 * s)], [(0, 1, 2, 3)], white)
    return g


def turn_for(value):
    return radians(150 - 300 * value / 10)


# ----------------------------------------------------------------------------- a head and a cab
def panel_print(b, y, zc, ink):
    """Round each knob: eleven ticks and the figures 0 to 10, open at the bottom; the names are the app's, under the knob."""
    for x in KNOB_X:
        b.scale(x, y - .00005, zc, .0168, ink, dots=11, size=.00055)
        for k in (0, 2, 4, 6, 8, 10):
            a = radians(240 - 30 * k)
            b.word(str(k), x + .0222 * cos(a), zc + .0222 * sin(a), y - .00005, 2.1, ink)


def head(b, look):
    L = HEADS[look]
    w, h, d, t = HEAD_W, L["h"], L.get("d", HEAD_D), .018
    front, iw = -d / 2, HEAD_W - 2 * .018
    ph = PANEL_H
    with b.at("head_" + look):
        b.shell(w, h, d, t, d - .03, L["shell"], r=.010, edge=.009)
        b.mesh("liner", [(-iw / 2, front + .030, t), (iw / 2, front + .030, t), (iw / 2, front + .030, h - t), (-iw / 2, front + .030, h - t)], [(0, 1, 2, 3)], "baffle_black")
        y0 = front + .010                                              # the panel's face, set back in the mouth
        b.block("panel", iw - .001, ph, y0 + .008, y0, L["panel"], cz=t + ph / 2, r=.0012, e=.0006, seg=1)
        y, zc = y0 - .0002, t + ph * .60
        # a covered rail between panel and grille, the grille in a frame above it
        gz0 = t + ph + .010
        b.block("rail", iw - .001, .010, y0 + .010, y0 - .004, L["shell"], cz=t + ph + .005, r=.002, e=.002, seg=2)
        gh, gz = h - t - gz0, (gz0 + h - t) / 2
        b.see_through("grille", iw - .002, gh, 0, gz, front + .006, L["grille"], None)
        b.mesh("grille_back", [(-iw / 2, front + .012, gz0), (iw / 2, front + .012, gz0), (iw / 2, front + .012, h - t), (-iw / 2, front + .012, h - t)], [(0, 1, 2, 3)], "baffle_black")
        panel_print(b, y, zc, L["ink"])
        b.jack(JACK_X, y, zc)
        with b.facing("lamp_at", LAMP_X, y, zc):
            b.turned("lamp_bezel", [(.0105, 0), (.0105, .0030), (.0096, .0042), (.0078, .0046)], "amp_chrome2", 32, close=False)
            b.turned("lamp_jewel", [(.0078, .0040), (.0074, .0068), (.0058, .0092), (.0030, .0104), (.0005, .0107)], "page_jewel", 32)
        b.toggle(SWITCH_X, y, zc, up=True, size=1.2)
        b.strap(.105, h + .0055, .013, "leather_black2", w=.024, h=.007)
        for sx in (-1, 1):
            b.slab("handle_cap", (.044, .030, .009), (sx * .118, 0, h), "amp_black_steel", .0015)
            for sz, z in ((1, h), (-1, 0.0)):
                for sy, cy in ((-1, front), (1, d / 2)):
                    b.corner(sx * w / 2, cy, z, sx, sy, sz, L["corner"], L=.032, r=.009)
            for cy in (front + .05, d / 2 - .05):
                b.foot(sx * (w / 2 - .07), cy, 0.0, .018, .014)
    return dict(w=w, h=h, d=d, zc=zc, y=y)


def cab(b, kind, look="plain"):
    C = CABS[kind]
    L = HEADS[look]
    w, h, d, t, foot = C["w"], C["h"], C["d"], .020, .020
    front = -d / 2
    with b.at("cab_" + kind):
        H_, cz = h - foot, foot + (h - foot) / 2
        b.shell(w, H_, d, t, .060, L["shell"], r=.012, edge=.011, z0=foot)
        iw, ih = w - 2 * t, H_ - 2 * t
        yb = front + .040
        b.mesh("liner", [(-iw / 2, yb + .0005, cz - ih / 2), (iw / 2, yb + .0005, cz - ih / 2), (iw / 2, yb + .0005, cz + ih / 2), (-iw / 2, yb + .0005, cz + ih / 2)], [(0, 1, 2, 3)], "baffle_black")
        b.see_through("grille", iw - .002, ih - .002, 0, cz, front + .012, "page_cloth_thin" if L["grille"] == "page_cloth_dark" else L["grille"], None)
        speakers = []
        for row in range(C["rows"]):
            for col in range(C["cols"]):
                x = (col - (C["cols"] - 1) / 2) * iw / C["cols"]
                z = cz + ((C["rows"] - 1) / 2 - row) * ih / C["rows"]
                b.baffle(x, yb, z, iw / C["cols"], ih / C["rows"], x, z, C["r"] * .99)
                b.speaker(x, yb, z, C["r"])
                speakers.append((x, yb, z))
        for sx in (-1, 1):
            if C["rows"] > 1:
                b.side_handle(sx * w / 2, sx, cz + .05)
            for sz, z in ((1, h), (-1, foot)):
                for sy, y in ((-1, front), (1, d / 2)):
                    b.corner(sx * w / 2, y, z, sx, sy, sz, L["corner"], L=.040, r=.011)
            for y in (front + .06, d / 2 - .06):
                b.foot(sx * (w / 2 - .07), y, foot)
        if C.get("open"):
            b.strap(.11, h + .005, .012, "leather_black2", w=.022, h=.007)
    return dict(w=w, h=h, d=d, speakers=speakers, r=C["r"], front=front)


def mic_stand(S, at, aim):
    """A dynamic microphone on a short boom stand, as an engineer sets one on a cab: the round iron base on the floor to the
    right and in front, a short pole, a boom to the mic's tail; the mic level with the speaker's middle, its front 3 cm off
    the grille, pointing at the spot (aim) from 30 degrees to the right, so its body shows from the front."""
    black = pbr("page_stand_black", (.012, .012, .013), rough=.35, metallic=.6)
    body = pbr("page_mic_body", (.030, .030, .032), rough=.30, metallic=.55, clearcoat=.3)
    grille = pbr("page_mic_grille", (.50, .50, .51), rough=.28, metallic=1.0)
    aim = Vector(aim)
    a, e = radians(30), radians(4)
    d = Vector((-sin(a) * cos(e), cos(a) * cos(e), -sin(e))).normalized()      # the way the mic points
    front = aim - d * (.030 / d.y)
    L = .166
    tail = front - d * L
    rot = d.to_track_quat("Z", "Y").to_euler()
    with group("mic", (0, 0, 0)) as g:
        base = (tail.x + .14, tail.y - .16, 0.0)
        S.lathe("stand_base", [(.115, 0), (.115, .010), (.108, .016), (.020, .022), (.012, .026)], black, base, seg=48)
        pole_top = tail.z + .10
        RS["cyl"](.0095, pole_top - .02, (base[0], base[1], .02 + (pole_top - .02) / 2), m=black, seg=20)
        RS["cyl"](.012, .03, (base[0], base[1], pole_top - .015), m=black, seg=20)              # the clutch
        p0 = Vector((base[0], base[1], pole_top))
        end = tail - d * .02
        arm = end - p0
        RS["cyl"](.0065, arm.length + .02, tuple(p0 + arm / 2), arm.to_track_quat("Z", "Y").to_euler(), black, seg=16)
        RS["cyl"](.009, .03, tuple(end), rot, black, seg=16)                                      # the clip
        S.lathe("mic_body", [(.0001, -.004), (.0098, -.002), (.0105, 0), (.0118, .005), (.0128, .060), (.0138, .118), (.0150, .124)], body, tuple(tail), rot, seg=36)
        S.lathe("mic_ring", [(.0152, .124), (.0158, .128), (.0158, .136), (.0150, .140)], grille, tuple(tail), rot, seg=36)
        S.lathe("mic_head", [(.0150, .140), (.0160, .150), (.0160, .158), (.0140, .162), (.0060, .1655), (.0001, .1660)], grille, tuple(tail), rot, seg=40)
    return g


def boost(S):
    """The Boost on its board: a slate enclosure, two knob places, a footswitch, one LED, the word Boost. The knobs are layers."""
    w, d, h = .066, .118, .046
    paint = pbr("boost_paint", lin("#3E4A57"), rough=.32, metallic=.35, clearcoat=.4, cc_rough=.12)
    edge = pbr("boost_base", lin("#20262D"), rough=.5, metallic=.3)
    S.slab("pedal_base", w, d, .0045, S.edge(.0004, .002, h - .011, 1, .0012), edge)
    S.slab("pedal_body", w, d, .0045, S.edge(.0024, h - .0106, h, 5), paint, seg=8, bottom=False)
    for sx in (-1, 1):
        for sy in (-1, 1):
            RS["cyl"](.005, .002, (sx * (w / 2 - .010), sy * (d / 2 - .010), .001), m=S.black, seg=12)
    sp = dict(id="boost", size=(w, d))
    S.begin_print(sp)
    S.of = "pedal"
    ang = lambda t: radians(240 - 300 * t)
    knobs = [(-.0165, d / 2 - .022), (.0165, d / 2 - .022)]
    for x, y in knobs:
        S.of = "scale"
        for j in range(11):
            a = ang(j / 10)
            S.stroke([(x + .0112 * cos(a), y + .0112 * sin(a)), (x + .0122 * cos(a), y + .0122 * sin(a))], .00028)
    S.of = "pedal"
    S.text("Boost", 0, -.010, 6.0, spaced=1.08)
    S.end_print("#E9E6DE", h)
    foot = (0, -d / 2 + .024)
    S.footswitch(foot[0], foot[1], h)
    led = (0, d / 2 - .046)
    with group("led_at", (led[0], led[1], h)):
        S.lathe("bezel", [(2.6 * MM, 0.0), (2.6 * MM, 0.0007), (2.2 * MM, 0.0011), (1.9 * MM, 0.0007)], S.chrome, seg=24, top=False)
        S.lathe("led", [(1.95 * MM, 0.0003), (1.9 * MM, 0.0011), (1.4 * MM, 0.0019), (.6 * MM, 0.0022)], pbr("page_led", (.02, .10, .03), rough=.08, spec=.8), seg=20)
    for sx in (-1, 1):
        RS["cyl"](0.0074, 0.0022, (sx * (w / 2 - .016), d / 2 + .0011, h * .5), (radians(-90), 0, 0), S.chrome, seg=6)
        RS["cyl"](0.0056, 0.005, (sx * (w / 2 - .016), d / 2 + .0030, h * .5), (radians(-90), 0, 0), S.chrome, seg=16)
    return dict(w=w, d=d, h=h, knobs=knobs, foot=foot, led=led)


# ----------------------------------------------------------------------------- the set: a dark stage, the rooms' light
def stage():
    floor = pbr("page_floor", (.030, .024, .019), rough=.78, spec=.06)
    nt = floor.node_tree
    bsdf = nt.nodes["Principled BSDF"]
    co, nz, ramp = nt.nodes.new("ShaderNodeTexCoord"), nt.nodes.new("ShaderNodeTexNoise"), nt.nodes.new("ShaderNodeValToRGB")
    mp = nt.nodes.new("ShaderNodeMapping")
    mp.inputs["Scale"].default_value = (2.0, 60.0, 2.0)                      # long boards' grain running away from the player
    nz.inputs["Scale"].default_value, nz.inputs["Detail"].default_value = 3.0, 6.0
    ramp.color_ramp.elements[0].color, ramp.color_ramp.elements[1].color = (.010, .008, .0065, 1), (.022, .017, .013, 1)
    nt.links.new(co.outputs["Object"], mp.inputs[0])
    nt.links.new(mp.outputs[0], nz.inputs["Vector"])
    nt.links.new(nz.outputs["Fac"], ramp.inputs["Fac"])
    # darker toward the camera, as a stage floor goes out of the light: the eye stays on the gear
    geo, sep, fall, mul = nt.nodes.new("ShaderNodeNewGeometry"), nt.nodes.new("ShaderNodeSeparateXYZ"), nt.nodes.new("ShaderNodeMapRange"), nt.nodes.new("ShaderNodeMixRGB")
    fall.inputs["From Min"].default_value, fall.inputs["From Max"].default_value = -1.6, -0.35
    fall.inputs["To Min"].default_value, fall.inputs["To Max"].default_value = .18, 1.0
    mul.blend_type, mul.inputs[0].default_value = "MULTIPLY", 1.0
    nt.links.new(geo.outputs["Position"], sep.inputs[0])
    nt.links.new(sep.outputs["Y"], fall.inputs["Value"])
    nt.links.new(ramp.outputs["Color"], mul.inputs[1])
    nt.links.new(fall.outputs[0], mul.inputs[2])
    nt.links.new(mul.outputs[0], bsdf.inputs["Base Color"])
    RS["box"]((8, 12, .02), (0, -3.0, -.01), m=floor, name="stage_floor")
    wall = pbr("page_wall", (.006, .005, .0045), rough=.9)
    RS["box"]((8, .05, 4), (0, 2.6, 2.0), m=wall, name="stage_back")
    w = bpy.data.worlds.new("page")
    w.use_nodes = True
    w.node_tree.nodes["Background"].inputs["Color"].default_value = (.004, .0035, .003, 1)
    scene.world = w


def area(name, loc, aim, watts, size, kelvin, spread=None):
    d = bpy.data.lights.new(name, "AREA")
    d.energy, d.size = watts, size
    d.color = kelvin_rgb(kelvin)
    if spread:
        d.spread = radians(spread)
    o = bpy.data.objects.new(name, d)
    scene.collection.objects.link(o)
    o.location = loc
    o.rotation_euler = (Vector(aim) - Vector(loc)).to_track_quat("-Z", "Y").to_euler()
    return o


def kelvin_rgb(k):
    return {2700: (1.0, .72, .45), 3000: (1.0, .77, .55), 3200: (1.0, .80, .60), 4000: (1.0, .87, .74), 5000: (.96, .94, .90)}[k]


def lights(target, size):
    """Warm key from the upper left, a soft fill from the right, a warm pool on the back behind, a rim from above behind."""
    t = Vector(target)
    s = max(size, .5)
    area("key", t + Vector((-1.7, -1.8, 1.7)) * s * 1.6, t, 300 * s * s, .9 * s, 3000)
    area("fill", t + Vector((2.0, -1.6, .2)) * s * 1.6, t, 18 * s * s, 2.0 * s, 4000)
    area("rim", t + Vector((.6, 1.4, 1.8)) * s * 1.4, t, 150 * s * s, 1.0 * s, 3200)
    area("pool", (t.x - .3 * s, 1.2, 1.9 * s), (t.x, 2.6, t.z + .25 * s), 45 * s * s, 1.8 * s, 2700, spread=60)


def camera(loc, aim, width_m, centre=None):
    """A long lens: the frame is width_m wide at the aim's distance. centre (x, z): front on instead, the camera looking
    straight along +Y (no tilt, so the front is not keystoned) and the frame shifted to have that point in its middle."""
    cd = bpy.data.cameras.new("page")
    cam = bpy.data.objects.new("page", cd)
    scene.collection.objects.link(cam)
    scene.camera = cam
    cam.location = loc
    cd.sensor_fit, cd.sensor_width = "HORIZONTAL", 36
    if centre is None:
        cam.rotation_euler = (Vector(aim) - Vector(loc)).to_track_quat("-Z", "Y").to_euler()
        dist = (Vector(aim) - Vector(loc)).length
    else:
        cam.rotation_euler = (radians(90), 0, 0)
        dist = aim[1] - loc[1]
        cd.shift_x = (centre[0] - loc[0]) / width_m
        cd.shift_y = (centre[1] - loc[2]) / width_m
    cd.lens = 36 * dist / width_m
    cd.clip_start, cd.clip_end = .1, 50
    setup_render()
    bpy.context.view_layer.update()
    return cam


def setup_render():
    r = scene.render
    r.engine = "CYCLES"
    r.resolution_x, r.resolution_y, r.resolution_percentage = int(W * SCALE), int(H * SCALE), 100
    scene.cycles.samples = SAMPLES
    scene.cycles.use_denoising, scene.cycles.denoiser = True, "OPENIMAGEDENOISE"
    scene.cycles.max_bounces = 8
    scene.view_settings.view_transform, scene.view_settings.look = "Filmic", "Medium High Contrast"
    scene.view_settings.exposure = 0.0
    r.image_settings.file_format, r.image_settings.color_mode, r.image_settings.color_depth = "PNG", "RGBA", "8"
    r.film_transparent = False
    prefs = bpy.context.preferences.addons["cycles"].preferences
    prefs.compute_device_type = "METAL"
    prefs.get_devices()
    for dev in prefs.devices:
        dev.use = dev.type == "METAL"
    scene.cycles.device = "GPU"


def clear():
    for o in list(bpy.data.objects):
        bpy.data.objects.remove(o, do_unlink=True)


def px(p):
    """A world point in plate pixels (x right, y down), at full plate size."""
    c = world_to_camera_view(scene, scene.camera, Vector(p))
    return [round(c.x * W, 1), round((1 - c.y) * H, 1)]


def render(path, border=None):
    if band_app_running():
        raise SystemExit("STOPPED before %s: the band's app is running." % os.path.basename(path))
    r = scene.render
    r.use_border = border is not None
    if border:
        x0, y0, x1, y1 = border
        r.border_min_x, r.border_max_x = x0 / W, x1 / W
        r.border_min_y, r.border_max_y = 1 - y1 / H, 1 - y0 / H
        r.use_crop_to_border = True
    t = time.time()
    bpy.ops.render.render(write_still=False)
    bpy.data.images["Render Result"].save_render(path)
    print("RENDERED %-34s %6.1f s" % (os.path.relpath(path, OUT), time.time() - t), flush=True)
    return round(time.time() - t, 1)


def tagged(prefix):
    """Every mesh under a group whose name starts with prefix."""
    out = []
    for o in bpy.data.objects:
        p = o
        while p is not None:
            if p.name.startswith(prefix):
                out.append(o)
                break
            p = p.parent
    return [o for o in out if o.type in ("MESH", "CURVE")]


def box_of(objs, pad=6):
    pts = [px(o.matrix_world @ Vector(c)) for o in objs for c in o.bound_box]
    xs, ys = [p[0] for p in pts], [p[1] for p in pts]
    return [max(0, int(min(xs)) - pad), max(0, int(min(ys)) - pad), min(W, int(max(xs)) + pad + 1), min(H, int(max(ys)) + pad + 1)]


TABLE_PATH = os.path.join(OUT, "page.json")
TABLE = json.load(open(TABLE_PATH)) if os.path.exists(TABLE_PATH) else {"note": "Design/07-built-in-amp.md A16; pixels in the plate's own (2240 x 1136, x right, y down)", "plates": {}}


def save_table():
    json.dump(TABLE, open(TABLE_PATH, "w"), indent=1)


# ----------------------------------------------------------------------------- jobs
def job_amp(look, kind):
    clear()
    stage()
    b, S = A.Build(A.Scene(RS)), Shapes(RS)
    brushed(S)
    c = cab(b, kind, "bright" if look == "bright" else "plain")
    lift = c["h"] + .014
    with group("head_on", (0, -.01, lift)):
        hd = head(b, look)
        style = HEADS[look]["knob"]
        knobs = [knob(S, "pageknob%d" % i, (x, hd["y"], hd["zc"]), (radians(90), 0, 0), style) for i, x in enumerate(KNOB_X)]
    bpy.context.view_layer.update()
    zc = lift + hd["zc"]
    aim = (0, -.01 - hd["d"] / 2, lift + hd["h"] * .40)
    fw = HEAD_W / .84                                   # the head 84 % of the frame's width
    top = lift + hd["h"] + .030                          # its handle's top, then a little air
    camera((0, -7.0, zc), aim, fw, centre=(0, top - fw * H / W / 2 - .012))
    # (the camera level with the panel; the frame's foot cuts the cab)
    lights(aim, .9)
    setup_render()
    name = "amp_%s_%s" % (look, kind)
    d = os.path.join(OUT, name)
    os.makedirs(d, exist_ok=True)
    for k in knobs:
        for o in tagged(k.name):
            o.visible_camera = o.visible_glossy = False      # the knob caps are the filmstrip's; their shadows stay
    jewel = bpy.data.materials["amp2_page_jewel"]
    bsdf = jewel.node_tree.nodes["Principled BSDF"]
    lamp = tagged("lamp_at")
    times = {}
    bsdf.inputs["Emission Strength"].default_value = 0.0
    times["plate"] = render(os.path.join(d, "plate.png"))
    lb = box_of(lamp, 70)
    bsdf.inputs["Emission"].default_value = (1.0, .07, .02, 1)
    bsdf.inputs["Emission Strength"].default_value = 3.0
    times["on"] = render(os.path.join(d, "on.png"), lb)
    head_obj = [o for o in bpy.data.objects if o.name.startswith("head_on")][0]
    rec = dict(file=name + "/plate.png", size=[W, H], head=look, cab=kind,
               knobs=[dict(name=n, centre=px(k.matrix_world.translation), radius=round(abs(px(k.matrix_world @ Vector((KNOB_R[style], 0, 0)))[0] - px(k.matrix_world.translation)[0]), 1))
                      for n, k in zip(("Gain", "Bass", "Middle", "Treble", "Presence", "Volume"), knobs)],
               knobStyle=style, on=dict(file=name + "/on.png", at=lb[:2], size=[lb[2] - lb[0], lb[3] - lb[1]], centre=px(head_obj.matrix_world @ Vector((LAMP_X, hd["y"], hd["zc"])))),
               jack=px(head_obj.matrix_world @ Vector((JACK_X, hd["y"], hd["zc"]))), seconds=times)
    TABLE["plates"][name] = rec
    save_table()


def job_cab(kind):
    clear()
    stage()
    b, S = A.Build(A.Scene(RS)), Shapes(RS)
    c = cab(b, kind)
    bpy.context.view_layer.update()
    mid = (0, c["front"], c["h"] * .5)
    fw = max(c["w"] / .58, c["h"] / .84 * W / H)
    camera((0, -7.0, c["h"] * .5), (0, c["front"], 0), fw, centre=(0, c["h"] * .5 - .03))
    lights(mid, max(.9, c["h"] * 1.2))
    setup_render()
    name = "cab_" + kind
    d = os.path.join(OUT, name)
    os.makedirs(d, exist_ok=True)
    times = {"plate": render(os.path.join(d, "plate.png"))}
    sx, sy, sz = c["speakers"][-1 if len(c["speakers"]) < 4 else 3]           # the lower right speaker (the only one in a 1x12)
    r = c["r"]
    spots = {"Middle": 0.0, "Halfway": .45, "Edge": .82}
    rec = dict(file=name + "/plate.png", size=[W, H], cab=kind, speaker=dict(centre=px((sx, c["front"], sz)), radius=round(px((sx + r, c["front"], sz))[0] - px((sx, c["front"], sz))[0], 1)), mics={}, seconds=times)
    for word, f in spots.items():
        m = mic_stand(S, None, (sx - f * r, c["front"], sz))      # toward the cab's middle, as an engineer would move it
        bpy.context.view_layer.update()
        bx = box_of(tagged("mic"), 14)
        bx = [max(0, bx[0] - 90), max(0, bx[1] - 40), min(W, bx[2] + 90), H]   # with its shadow, down to the frame's foot
        times[word] = render(os.path.join(d, "mic_%s.png" % word.lower()), bx)
        rec["mics"][word] = dict(file="%s/mic_%s.png" % (name, word.lower()), at=bx[:2], size=[bx[2] - bx[0], bx[3] - bx[1]], dot=px((sx - f * r, c["front"], sz)))
        for o in tagged("mic"):
            bpy.data.objects.remove(o, do_unlink=True)
        for o in [o for o in bpy.data.objects if o.name.startswith("mic")]:
            bpy.data.objects.remove(o, do_unlink=True)
    TABLE["plates"][name] = rec
    save_table()


def job_pedals():
    clear()
    stage()
    S = Shapes(RS)
    deck = pbr("page_deck", (.018, .018, .019), rough=.42, metallic=.55)
    bw, bd = .44, .26
    with group("board", (0, 0, 0), (radians(5), 0, 0)):
        RS["box"]((bw, bd, .012), (0, 0, .034), m=deck, bev=.003, name="deck")
        for sx in (-1, 1):
            RS["box"]((.012, bd, .05), (sx * bw / 2, 0, .025), m=deck, bev=.002, name="deck_side")
        for k in range(5):                                             # the rails' slots, dark, under the deck's face
            RS["box"]((bw - .04, .010, .002), (0, -bd / 2 + .04 + k * .055, .0405), m=pbr("page_slot", (.004, .004, .004), rough=.8), name="slot")
        with group("pedal", (0, .005, .0405)) as ped:
            p = boost(S)
            knobs = [knob(S, "pageknob%d" % i, (x, y, p["h"]), (0, 0, 0), "boost") for i, (x, y) in enumerate(p["knobs"])]
    bpy.context.view_layer.update()
    aim = (0, .005, .07)
    camera((0, -1.10, 4.3), aim, .40)
    lights(aim, .6)
    setup_render()
    d = os.path.join(OUT, "pedals")
    os.makedirs(d, exist_ok=True)
    for k in knobs:
        for o in tagged(k.name):
            o.visible_camera = o.visible_glossy = False
    led_m = bpy.data.materials["page_led"].node_tree.nodes["Principled BSDF"]
    times = {"plate": render(os.path.join(d, "plate.png"))}
    lb = box_of(tagged("led_at"), 70)
    led_m.inputs["Emission"].default_value, led_m.inputs["Emission Strength"].default_value = (.10, 1.0, .20, 1), 6.0
    times["led_on"] = render(os.path.join(d, "led_on.png"), lb)
    led_m.inputs["Emission Strength"].default_value = 0.0
    fs = [o for o in bpy.data.objects if o.name.startswith("pedal_footswitch")][0]
    fb = box_of(tagged("pedal_footswitch") + tagged("footswitch_fixed"), 24)
    fs.location.z -= .0022
    times["footswitch_down"] = render(os.path.join(d, "footswitch_down.png"), fb)
    fs.location.z += .0022
    ped = [o for o in bpy.data.objects if o.name.startswith("pedal") and o.type == "EMPTY" and o.parent and o.parent.name.startswith("board")][0]
    TABLE["plates"]["pedals"] = dict(file="pedals/plate.png", size=[W, H], knobStyle="boost",
                                     knobs=[dict(name=n, centre=px(k.matrix_world.translation), radius=round(abs(px(k.matrix_world @ Vector((KNOB_R["boost"], 0, 0)))[0] - px(k.matrix_world.translation)[0]), 1)) for n, k in zip(("Drive", "Tight"), knobs)],
                                     led=dict(file="pedals/led_on.png", at=lb[:2], size=[lb[2] - lb[0], lb[3] - lb[1]], centre=px(ped.matrix_world @ Vector((p["led"][0], p["led"][1], p["h"])))),
                                     footswitch=dict(down="pedals/footswitch_down.png", at=fb[:2], size=[fb[2] - fb[0], fb[3] - fb[1]], centre=px(ped.matrix_world @ Vector((p["foot"][0], p["foot"][1], p["h"])))),
                                     seconds=times)
    save_table()


def job_knobs(style):
    """101 frames of one knob, 0 to 10, from the page's camera in the page's light, on a transparent ground; the plate's
    panel and everything else as holdouts, so the cap's own reflections and the light on it are as in the plate."""
    if style == "boost":
        job_pedals_scene()
    else:
        job_amp_scene("bright" if style == "cream" else "plain")
    k = [o for o in bpy.data.objects if o.name.startswith("pageknob2" if style != "boost" else "pageknob0") and o.type == "EMPTY" and not o.name.endswith("_at") and "_at" not in o.name][0]
    mine = set(tagged(k.name))
    for o in mine:
        o.visible_camera = o.visible_glossy = True
    for o in bpy.data.objects:
        if o.type in ("MESH", "CURVE") and o not in mine:
            o.is_holdout = True
    scene.render.film_transparent = True
    bx = box_of(list(mine), 8)
    c = px(k.matrix_world.translation)
    half = int(max(c[0] - bx[0], bx[2] - c[0], c[1] - bx[1], bx[3] - c[1])) + 2
    bx = [int(c[0]) - half, int(c[1]) - half, int(c[0]) + half, int(c[1]) + half]
    scene.render.use_persistent_data = True
    d = os.path.join(OUT, "knobs_" + style)
    os.makedirs(d, exist_ok=True)
    t0 = time.time()
    for f in range(101):
        k.rotation_euler.z = turn_for(f / 10)
        path = os.path.join(d, "%03d.png" % f)
        if not os.path.exists(path):
            render(path, bx)
    TABLE.setdefault("knobs", {})[style] = dict(frames=101, size=[bx[2] - bx[0], bx[3] - bx[1]], centre=[c[0] - bx[0], c[1] - bx[1]], turn="0 at 7 o'clock to 10 at 5 o'clock, 300 degrees",
                                                 seconds=round(time.time() - t0, 1))
    save_table()


def job_amp_scene(look):
    """The amp's set without rendering (for the knobs)."""
    global render
    keep = render
    render = lambda *a, **k: 0.0
    try:
        job_amp(look, "2x12")
    finally:
        render = keep


def job_pedals_scene():
    global render
    keep = render
    render = lambda *a, **k: 0.0
    try:
        job_pedals()
    finally:
        render = keep


def job_preview():
    """The layers put together as the app would: knobs at their starting values, the ON light lit, the LED on, a mic in place."""
    import pngio
    os.makedirs(os.path.join(OUT, "preview"), exist_ok=True)

    def load(p):
        im = bpy.data.images.load(p)
        im.colorspace_settings.name = "Non-Color"
        w, h = im.size
        a = np.array(im.pixels[:], np.float32).reshape(h, w, im.channels)[::-1]
        bpy.data.images.remove(im)
        return a

    def over(base, layer, at):
        x, y = int(at[0]), int(at[1])
        h, w = layer.shape[:2]
        if layer.shape[2] == 4:
            a = layer[..., 3:4]
            base[y:y + h, x:x + w, :3] = base[y:y + h, x:x + w, :3] * (1 - a) + layer[..., :3] * a
        else:
            base[y:y + h, x:x + w, :3] = layer[..., :3]

    def strip(style):
        k = TABLE.get("knobs", {}).get(style)
        return (k, os.path.join(OUT, "knobs_" + style)) if k else (None, None)

    def knobs_on(img, rec, value):
        k, d = strip(rec["knobStyle"])
        if not k:
            return
        f = load(os.path.join(d, "%03d.png" % round(value * 10)))
        for kn in rec["knobs"]:
            v = {"Gain": 6.0, "Volume": 4.0, "Drive": 6.0, "Tight": 3.5}.get(kn["name"], value)
            f = load(os.path.join(d, "%03d.png" % round(v * 10)))
            over(img, f, (kn["centre"][0] - k["centre"][0], kn["centre"][1] - k["centre"][1]))

    for name, rec in TABLE["plates"].items():
        img = load(os.path.join(OUT, rec["file"]))
        if "on" in rec:
            over(img, load(os.path.join(OUT, rec["on"]["file"])), rec["on"]["at"])
        if "led" in rec:
            over(img, load(os.path.join(OUT, rec["led"]["file"])), rec["led"]["at"])
        if "mics" in rec and "Halfway" in rec["mics"]:
            m = rec["mics"]["Halfway"]
            over(img, load(os.path.join(OUT, m["file"])), m["at"])
        if "knobs" in rec:
            knobs_on(img, rec, 5.0)
        pngio.write(os.path.join(OUT, "preview", name + ".png"), np.clip(img[..., :3] * 255 + .5, 0, 255).astype(np.uint8))
        print("PREVIEW", name, flush=True)


started = time.time()
for j in JOBS:
    name, *args = j.split(":")
    {"amp": job_amp, "cab": job_cab, "pedals": job_pedals, "knobs": job_knobs, "preview": job_preview}[name](*args)
print("DONE in %.1f s" % (time.time() - started))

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
    "page_tolex_black": A.M((.040, .040, .043), .40, tile="tolex"), "page_tolex_cream": A.M("#D9CFB8", .50, tile="tolex"),
    "page_tolex_dark": A.M((.022, .022, .023), .58, tile="croc"), "page_tolex_grey": A.M((.14, .14, .145), .48, tile="tolex"),
    "page_cloth_dark": A.M((1, 1, 1), .78, tile="page_sp"), "page_cloth_thin": A.M((1, 1, 1), .78, tile="page_sp_thin"),
    "page_piping": A.M("#D6CDB6", .42, clearcoat=.2), "page_cloth_black": A.M((1, 1, 1), .80, tile="page_black"), "page_cloth_wheat": A.M((1, 1, 1), .85, tile="page_wheat"),
    "page_mesh": A.M((.045, .045, .048), .40, .7, tile="expanded"),
    "page_panel": A.M((.5, .5, .5), .35, .8), "page_panel_bright": A.M((.6, .6, .6), .3, .85), "page_panel_black": A.M((.030, .030, .032), .45, .3),
    "page_panel_bass": A.M((.028, .028, .030), .42, .4),
    "page_rail": A.M((.020, .020, .021), .50),
    "page_jewel": A.M((.30, .03, .02), .12), "page_alu": A.M((.62, .62, .63), .24, .95),
    "page_bulb": A.M((1, .5, .2), .3), "page_bulb_socket": A.M((.02, .02, .02), .4, .6), "page_jewel_glass": A.M((1, .16, .05), .04),
    "page_baffle": A.M((.080, .075, .070), .85), "page_cone": A.M((.006, .006, .006), .9), "page_surround": A.M((.016, .015, .015), .9),
    "page_cap": A.M((.075, .072, .068), .6),
    "brushed_plain": A.M((.42, .42, .43), .34, .8), "brushed_bright": A.M((.62, .61, .58), .30, .85),
})


def brushed(S):
    """The brushed metal panels, made before the parts that use them (Scene.material takes a material already there):
    fine horizontal brushing (the noise stretched along x, fast across z), its roughness following the grain."""
    for name, colour, rough in (("amp2_brushed_plain", (.30, .30, .31), .30), ("amp2_brushed_bright", (.55, .54, .51), .28)):
        if name in bpy.data.materials:
            continue
        m = pbr(name, colour, rough=rough, metallic=.85, spec=.4, aniso=0.0)
        nt = m.node_tree
        b = nt.nodes["Principled BSDF"]
        co, mp, nz = nt.nodes.new("ShaderNodeTexCoord"), nt.nodes.new("ShaderNodeMapping"), nt.nodes.new("ShaderNodeTexNoise")
        mp.inputs["Scale"].default_value = (8, 8, 9000)
        nz.inputs["Detail"].default_value, nz.inputs["Scale"].default_value, nz.inputs["Roughness"].default_value = 8.0, 1.0, .65
        col, rr = nt.nodes.new("ShaderNodeMapRange"), nt.nodes.new("ShaderNodeMapRange")
        col.inputs["To Min"].default_value, col.inputs["To Max"].default_value = .72, 1.25
        rr.inputs["To Min"].default_value, rr.inputs["To Max"].default_value = rough - .10, rough + .14
        bump = nt.nodes.new("ShaderNodeBump")
        bump.inputs["Strength"].default_value, bump.inputs["Distance"].default_value = .25, .00004
        nt.links.new(nz.outputs["Fac"], bump.inputs["Height"])
        nt.links.new(bump.outputs["Normal"], b.inputs["Normal"])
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


def tile_saltpepper(n=768, thin=False):
    """Salt-and-pepper grille cloth: a fine plain weave of black threads flecked with grey and silver ones at random, so
    it reads a little lighter than the covering, speckled rather than striped, and its weave catches the light.
    thin: open enough that the speakers behind it show."""
    u, v = A.grid(n)
    threads = 96
    x, y = u * threads + 0.08 * A.wave(u, v, 71, 1, 5), v * threads + 0.08 * A.wave(u, v, 72, 1, 5)
    i, j = np.floor(x).astype(int) % threads, np.floor(y).astype(int) % threads
    fx, fy = x % 1 - 0.5, y % 1 - 0.5
    over = (i + j) % 2 == 0
    across, along = np.where(over, fx, fy), np.where(over, fy, fx)
    h = np.sqrt(np.clip(1 - (across / 0.50) ** 2, 0, 1)) * (0.55 + 0.45 * np.cos(along * pi))
    rng = np.random.default_rng(73)
    pick = rng.random((threads, threads))
    k = lambda c: np.array(A.lin(c))
    pal = np.where(pick[..., None] > .90, k("#8E8B85"), np.where(pick[..., None] > .66, k("#4A4844"), np.where(pick[..., None] > .33, k("#1E1D1C"), k("#141413"))))
    c = pal[i, j] * (0.30 + 0.70 * h[..., None]) * (1 + 0.05 * A.wave(u, v, 74, 8, 60, 40)[..., None])
    a = (0.44 + 0.30 * A.step(0.2, 0.6, h)) if thin else (0.82 + 0.18 * A.step(0.1, 0.5, h))
    return dict(size=(0.06, 0.06), height=h * 0.45, colour=c, alpha=a)


A.TILES["page_sp"] = tile_saltpepper
A.TILES["page_sp_thin"] = lambda: tile_saltpepper(thin=True)
A.TILES["page_wheat"] = tile_wheat
A.TILES["page_black"] = tile_black
A.TILES["page_black_thin"] = lambda: tile_black(thin=True)

def finish():
    """After building: the covering's grain deeper (it catches the light), every normal map of the page's tiles stronger."""
    for m in bpy.data.materials:
        if not m.use_nodes:
            continue
        for n in m.node_tree.nodes:
            if n.type == "NORMAL_MAP":
                n.inputs["Strength"].default_value = 2.6 if "tolex" in m.name or "leather" in m.name else (1.6 if "cloth" in m.name else n.inputs["Strength"].default_value)


def special_materials():
    """Made before the parts that use them: the jewel's faceted glass and the lamp behind it, a sharper chrome."""
    if "amp2_page_jewel_glass" not in bpy.data.materials:
        m = pbr("amp2_page_jewel_glass", (1.0, .16, .05), rough=.04)
        b = m.node_tree.nodes["Principled BSDF"]
        b.inputs["Transmission"].default_value, b.inputs["IOR"].default_value = 1.0, 1.55
        m2 = pbr("amp2_page_bulb", (1.0, .55, .25), rough=.3)
        m2.node_tree.nodes["Principled BSDF"].inputs["Emission"].default_value = (1.0, .42, .12, 1)
        pbr("amp2_page_bulb_socket", (.02, .02, .02), rough=.4, metallic=.6)
    return bpy.data.materials["amp2_page_bulb"]


def bumped(m, scale, strength, kind="noise", detail=6.0):
    """A fine surface on a material: noise (powder coat, fabric) or a wire mesh (the mic's head), in object space."""
    nt = m.node_tree
    b = nt.nodes["Principled BSDF"]
    co, mp = nt.nodes.new("ShaderNodeTexCoord"), nt.nodes.new("ShaderNodeMapping")
    mp.inputs["Scale"].default_value = (scale,) * 3
    nt.links.new(co.outputs["Object"], mp.inputs[0])
    if kind == "mesh":
        t = nt.nodes.new("ShaderNodeTexBrick")
        t.inputs["Mortar Size"].default_value, t.inputs["Brick Width"].default_value, t.inputs["Row Height"].default_value = .18, .5, .5
        t.offset = 0.0
        out = t.outputs["Fac"]
    else:
        t = nt.nodes.new("ShaderNodeTexNoise")
        t.inputs["Detail"].default_value, t.inputs["Roughness"].default_value = detail, .6
        out = t.outputs["Fac"]
    nt.links.new(mp.outputs[0], t.inputs["Vector"])
    bump = nt.nodes.new("ShaderNodeBump")
    bump.inputs["Strength"].default_value = strength
    nt.links.new(out, bump.inputs["Height"])
    nt.links.new(bump.outputs["Normal"], b.inputs["Normal"])
    return m


def powder(name, colour, bare=(.55, .55, .56)):
    """Satin powder coat on cast aluminium: a fine orange-peel, the paint worn to the metal along the edges in places
    (the bevel's normal against the face's finds the edges; a noise breaks the wear up)."""
    m = pbr(name, colour, rough=.48, metallic=.15, spec=.5, clearcoat=.15, cc_rough=.3)
    nt = m.node_tree
    b = nt.nodes["Principled BSDF"]
    new, link = nt.nodes.new, nt.links.new
    bev, geo, dot = new("ShaderNodeBevel"), new("ShaderNodeNewGeometry"), new("ShaderNodeVectorMath")
    bev.inputs["Radius"].default_value = .0016
    dot.operation = "DOT_PRODUCT"
    link(bev.outputs[0], dot.inputs[0])
    link(geo.outputs["Normal"], dot.inputs[1])
    edge = new("ShaderNodeMapRange")
    edge.inputs["From Min"].default_value, edge.inputs["From Max"].default_value = .995, .90
    link(dot.outputs["Value"], edge.inputs["Value"])
    co, nz = new("ShaderNodeTexCoord"), new("ShaderNodeTexNoise")
    nz.inputs["Scale"].default_value, nz.inputs["Detail"].default_value = 180.0, 8.0
    link(co.outputs["Object"], nz.inputs["Vector"])
    chip = new("ShaderNodeMapRange")
    chip.inputs["From Min"].default_value, chip.inputs["From Max"].default_value = .42, .62
    link(nz.outputs["Fac"], chip.inputs["Value"])
    wear = new("ShaderNodeMath")
    wear.operation, wear.use_clamp = "MULTIPLY", True
    link(edge.outputs[0], wear.inputs[0])
    link(chip.outputs[0], wear.inputs[1])
    mix = new("ShaderNodeMixRGB")
    mix.inputs[1].default_value, mix.inputs[2].default_value = (*colour, 1), (*bare, 1)
    link(wear.outputs[0], mix.inputs[0])
    link(mix.outputs[0], b.inputs["Base Color"])
    for inp, lo, hi in (("Metallic", .15, 1.0), ("Roughness", .48, .30)):
        r = new("ShaderNodeMapRange")
        r.inputs["To Min"].default_value, r.inputs["To Max"].default_value = lo, hi
        link(wear.outputs[0], r.inputs["Value"])
        link(r.outputs[0], b.inputs[inp])
    peel = new("ShaderNodeTexNoise")
    peel.inputs["Scale"].default_value, peel.inputs["Detail"].default_value = 2500.0, 3.0
    link(co.outputs["Object"], peel.inputs["Vector"])
    bump = new("ShaderNodeBump")
    bump.inputs["Strength"].default_value = .08
    link(peel.outputs["Fac"], bump.inputs["Height"])
    link(bev.outputs[0], bump.inputs["Normal"])
    link(bump.outputs["Normal"], b.inputs["Normal"])
    return m


HEADS = {     # shell, grille, panel, ink (the printed scale), knob style, corners
    "plain": dict(shell="page_tolex_black", grille="page_cloth_dark", panel="brushed_plain", ink="amp_ink_dark", knob="amp", corner="amp_black_steel", h=.265, piping=True),
    "bright": dict(shell="page_tolex_cream", grille="page_cloth_wheat", panel="brushed_bright", ink="amp_ink_dark", knob="cream", corner="amp_chrome2", h=.265),
    "dark": dict(shell="page_tolex_dark", grille="page_mesh", panel="page_panel_black", ink="amp_ink_white", knob="amp", corner="amp_black_steel", h=.265),
    "bass": dict(shell="page_tolex_grey", grille="page_cloth_black", panel="page_panel_bass", ink="amp_ink_white", knob="amp", corner="amp_black_steel", h=.300, d=.30),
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
    if style != "boost":                                    # the amps': a bright turned-aluminium skirt with a black line
        skirt, sline = pbr("page_knob_skirt_alu", (.66, .66, .67), rough=.20, metallic=1.0, aniso=.5), pbr("page_knob_line_black", (.01, .01, .01), rough=.4)
    else:
        skirt, sline = body, white
    with group(name + "_at", loc, rot):
        with group(name, (0, 0, 0), (0, 0, turn_for(value))) as g:
            S.lathe("knob_skirt", [(R, 0.0), (R, .0021 * s), (R * .975, .0029 * s), (Rb + .0004, .0033 * s)], skirt, seg=64, bottom=False)
            ribs = 40

            def flute(a, r, z):
                if not .0040 * s < z < .0146 * s:
                    return r
                t = (a * ribs / (2 * pi)) % 1.0
                return r - .00042 * s * max(0.0, 1 - (abs(t - .5) / .34) ** 2)
            S.lathe("knob_body", [(Rb + .0004, .0033 * s), (Rb, .0037 * s), (Rb, .0146 * s), (Rb * .975, .0156 * s), (Rb * .93, .0160 * s), (Rb * .4, .0162 * s), (.0001, .0162 * s)],
                    body, seg=ribs * 4, flute=flute, smooth=55, bottom=False)
            S.obj("knob_line", [(-.00055 * s, Rb * .18, .01625 * s), (.00055 * s, Rb * .18, .01625 * s), (.00055 * s, Rb * .86, .01612 * s), (-.00055 * s, Rb * .86, .01612 * s)], [(0, 1, 2, 3)], white)
            S.obj("knob_skirt_line", [(-.0005 * s, Rb + .0007, .00318 * s), (.0005 * s, Rb + .0007, .00318 * s), (.0005 * s, R - .0006, .00245 * s), (-.0005 * s, R - .0006, .00245 * s)], [(0, 1, 2, 3)], sline)
    return g


def turn_for(value):
    return radians(150 - 300 * value / 10)


# ----------------------------------------------------------------------------- a head and a cab
def panel_print(b, y, zc, ink):
    """Round each knob: eleven ticks and the figures 0 to 10, open at the bottom; the names are the app's, under the knob."""
    for x in KNOB_X:
        b.scale(x, y - .00005, zc, .0160, ink, dots=11, size=.00072, line=.0005)
        for k in (0, 2, 4, 6, 8, 10):
            a = radians(240 - 30 * k)
            b.word(str(k), x + .0222 * cos(a), zc + .0222 * sin(a) - .0011, y - .00005, 2.9, ink)


def piping(b, w, h, cz, y, r=.0016):
    """A thin pale cord round the grille, its corners a little round."""
    path, rr = [], .004
    for sx, sz, a0 in ((1, 1, 0), (-1, 1, 90), (-1, -1, 180), (1, -1, 270)):
        for k in range(5):
            a = radians(a0 + 90 * k / 4)
            path.append((sx * (w / 2 - rr) + rr * cos(a), y, cz + sz * (h / 2 - rr) + rr * sin(a)))
    path.append(path[0])
    b.rod("piping", path, r, "page_piping", seg=10)


def head(b, look):
    L = HEADS[look]
    w, h, d, t = HEAD_W, L["h"], L.get("d", HEAD_D), .018
    front, iw = -d / 2, HEAD_W - 2 * .018
    ph = PANEL_H
    with b.at("head_" + look):
        b.shell(w, h, d, t, d - .03, L["shell"], r=.010, edge=.009)
        b.mesh("liner", [(-iw / 2, front + .030, t), (iw / 2, front + .030, t), (iw / 2, front + .030, h - t), (-iw / 2, front + .030, h - t)], [(0, 1, 2, 3)], "baffle_black")
        y0 = front + .010                                              # the panel's face, set back in the mouth
        b.block("panel", iw - .001, ph, y0 + .008, y0, L["panel"], cz=t + ph / 2, r=.0015, e=.0018, seg=2)
        y, zc = y0 - .0002, t + ph * .60
        # a covered rail between panel and grille, the grille in a frame above it
        gz0 = t + ph + .010
        b.block("rail", iw - .001, .010, y0 + .010, y0 - .004, L["shell"], cz=t + ph + .005, r=.002, e=.002, seg=2)
        gh, gz = h - t - gz0, (gz0 + h - t) / 2
        b.see_through("grille", iw - .002, gh, 0, gz, front + .006, L["grille"], None)
        b.mesh("grille_back", [(-iw / 2, front + .012, gz0), (iw / 2, front + .012, gz0), (iw / 2, front + .012, h - t), (-iw / 2, front + .012, h - t)], [(0, 1, 2, 3)], "baffle_black")
        if L.get("piping"):
            piping(b, iw - .003, gh - .001, gz, front + .0050)
        panel_print(b, y, zc, L["ink"])
        b.jack(JACK_X, y, zc)
        with b.facing("lamp_at", LAMP_X, y, zc):
            b.turned("lamp_bezel", [(.0105, 0), (.0105, .0030), (.0096, .0042), (.0078, .0046)], "amp_chrome2", 32, close=False)
            b.turned("lamp_socket", [(.0074, .0005), (.0074, .0040)], "page_bulb_socket", 24, close=False)
            b.turned("lamp_bulb", [(.0001, .0012), (.0030, .0016), (.0034, .0040), (.0022, .0060), (.0001, .0064)], "page_bulb", 16)
            b.turned("lamp_jewel", [(.0080, .0040), (.0080, .0056), (.0066, .0084), (.0040, .0100), (.0001, .0105)], "page_jewel_glass", 10, smooth=1)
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


def flat_speaker(b, x, y, z, r):
    """A speaker as it shows through grille cloth: no relief, only tone. A dark cone, a slightly lighter surround ring
    and a pale dust cap, flat discs just in front of the baffle board, which is a little lighter than the cone."""
    with b.facing("speaker", x, y, z):
        b.turned("surround", [(r, .0004), (r * .80, .0004)], "page_surround", 64, close=False)
        b.turned("cone", [(r * .80, .0006), (r * .19, .0006)], "page_cone", 64, close=False)
        b.turned("cap", [(r * .19, .0008), (r * .0001, .0008)], "page_cap", 48, close=False)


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
        b.mesh("liner", [(-iw / 2, yb + .0005, cz - ih / 2), (iw / 2, yb + .0005, cz - ih / 2), (iw / 2, yb + .0005, cz + ih / 2), (-iw / 2, yb + .0005, cz + ih / 2)], [(0, 1, 2, 3)], "page_baffle")
        b.see_through("grille", iw - .002, ih - .002, 0, cz, front + .012, "page_cloth_thin" if L["grille"] == "page_cloth_dark" else L["grille"], None)
        piping(b, iw - .004, ih - .004, cz, front + .0105, r=.0018)
        speakers = []
        for row in range(C["rows"]):
            for col in range(C["cols"]):
                x = (col - (C["cols"] - 1) / 2) * iw / C["cols"]
                z = cz + ((C["rows"] - 1) / 2 - row) * ih / C["rows"]
                flat_speaker(b, x, yb, z, C["r"])
                speakers.append((x, yb, z))
        for sx in (-1, 1):
            if C["rows"] > 1:
                b.side_handle(sx * w / 2, sx, cz + .05)
            for sz, z in ((1, h), (-1, foot)):
                for sy, y in ((-1, front), (1, d / 2)):
                    b.corner(sx * w / 2, y, z, sx, sy, sz, L["corner"], L=.040, r=.011)
            for y in (front + .06, d / 2 - .06):
                b.foot(sx * (w / 2 - .07), y, foot)
    return dict(w=w, h=h, d=d, speakers=speakers, r=C["r"], front=front)


def mic_stand(S, at, aim):
    """A dynamic instrument microphone as engineers set one on a cab: a short floor stand with a horizontal boom, the mic
    on the boom's end, level, its grille an inch off the cloth at the chosen spot, turned 35 degrees in plan toward the
    camera's right so its body shows three-quarter on from the front."""
    black = pbr("page_stand_black", (.014, .014, .015), rough=.38, metallic=.6)
    body = bumped(pbr("page_mic_body", (.022, .022, .024), rough=.36, metallic=.5, clearcoat=.4, cc_rough=.1), 900, .04)
    grille = bumped(pbr("page_mic_grille", (.58, .58, .59), rough=.30, metallic=1.0), 700, .6, kind="mesh")
    chrome = pbr("page_chrome", (.80, .80, .80), rough=.05, metallic=1.0)
    aim = Vector(aim)
    a = radians(35)
    d = Vector((-sin(a), cos(a), 0.0))                                   # the way the mic points: into the cab, leftward
    front = aim - d * (.025 / d.y)
    L = .160
    tail = front - d * L
    rot = d.to_track_quat("Z", "Y").to_euler()
    with group("mic", (0, 0, 0)) as g:
        clip = tail + d * .040
        end = tail - d * .020                                            # the boom's end, just behind the mic's tail
        pole_at = end - d * .20                                          # the boom runs back along the mic's line
        top = end.z + .012
        base = (pole_at.x, pole_at.y, 0.0)
        S.lathe("stand_base", [(.105, 0), (.105, .009), (.098, .015), (.020, .021), (.012, .025)], black, base, seg=48)
        RS["cyl"](.0095, top - .045, (base[0], base[1], .02 + (top - .045) / 2), m=black, seg=20)
        RS["cyl"](.012, .03, (base[0], base[1], top - .035), m=black, seg=20)                    # the height clutch
        RS["sphere"](.013, (pole_at.x, pole_at.y, top - .012), m=black)                         # the boom's clutch
        boom = Vector((end.x, end.y, end.z)) - Vector((pole_at.x, pole_at.y, end.z))
        RS["cyl"](.0060, boom.length + .035, tuple(Vector((pole_at.x, pole_at.y, end.z)) + boom / 2 - d * .0175), rot, black, seg=16)
        S.lathe("mic_clip", [(.0150, -.012), (.0150, .012)], black, tuple(clip), rot, seg=28, top=False, bottom=False)
        # the mic along d: the connector end, a plain body, a bright ring, a flat-faced mesh head
        S.lathe("mic_tail", [(.0001, -.001), (.0095, 0), (.0110, .004), (.0110, .010)], chrome, tuple(tail), rot, seg=36)
        S.lathe("mic_body", [(.0112, .010), (.0118, .030), (.0125, .095), (.0128, .112)], body, tuple(tail), rot, seg=36)
        S.lathe("mic_ring", [(.0132, .112), (.0136, .116), (.0136, .121), (.0132, .124)], chrome, tuple(tail), rot, seg=36)
        S.lathe("mic_head", [(.0138, .124), (.0146, .130), (.0146, .152), (.0140, .157), (.0100, .1595), (.0001, .1600)], grille, tuple(tail), rot, seg=40)
    return g


def boost(S):
    """The Boost on its board: a slate enclosure, two knob places, a footswitch, one LED, the word Boost. The knobs are layers."""
    w, d, h = .066, .118, .046
    paint = powder("boost_paint", lin("#3E4A57"))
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
        S.lathe("led", [(1.95 * MM, 0.0003), (1.9 * MM, 0.0011), (1.4 * MM, 0.0019), (.6 * MM, 0.0022)], pbr("page_led", (.10, .30, .14), rough=.35, spec=.6), seg=20)
    for sx in (-1, 1):
        RS["cyl"](0.0074, 0.0022, (sx * (w / 2 - .016), d / 2 + .0011, h * .5), (radians(-90), 0, 0), S.chrome, seg=6)
        RS["cyl"](0.0056, 0.005, (sx * (w / 2 - .016), d / 2 + .0030, h * .5), (radians(-90), 0, 0), S.chrome, seg=16)
    return dict(w=w, d=d, h=h, knobs=knobs, foot=foot, led=led)


# ----------------------------------------------------------------------------- the set: a dark stage, the rooms' light
FLOOR_TINT = (1.0, .83, .63)            # the oak's colour times this: what the 2700 K key used to add
WALL = (.0036, .0028, .0019)            # and its sheen (it is mostly sheen, so dark) takes the same hue: WALL_TINT
WALL_TINT = .55


def stage(floor_light=1.0):
    """A studio floor of oiled oak boards running across, darker toward the camera; a dark back wall; behind the camera a
    large dim card for the chrome and the panel to reflect (it lights a little too). The floor and the wall are a little
    warmer in themselves than before, so under the near-white key they keep the colour they had under the old 2700 K one."""
    wr, wg, wb = FLOOR_TINT
    floor = pbr("page_floor", (.06, .04, .025), rough=.70, spec=0.0)
    nt = floor.node_tree
    bsdf = nt.nodes["Principled BSDF"]
    new, link = nt.nodes.new, nt.links.new
    co, mp, br, nz = new("ShaderNodeTexCoord"), new("ShaderNodeMapping"), new("ShaderNodeTexBrick"), new("ShaderNodeTexNoise")
    link(co.outputs["Object"], mp.inputs[0])
    link(mp.outputs[0], br.inputs["Vector"])
    br.offset, br.squash_frequency = .5, 1
    mp.inputs["Location"].default_value = (.43, 0, 0)
    br.inputs["Scale"].default_value, br.inputs["Mortar Size"].default_value, br.inputs["Brick Width"].default_value, br.inputs["Row Height"].default_value = 1.0, .0012, 2.3, .14
    br.inputs["Color1"].default_value = (.070 * floor_light * wr, .045 * floor_light * wg, .027 * floor_light * wb, 1)
    br.inputs["Color2"].default_value = (.052 * floor_light * wr, .033 * floor_light * wg, .020 * floor_light * wb, 1)
    br.inputs["Mortar"].default_value = (.008 * wr, .006 * wg, .004 * wb, 1)
    br.inputs["Bias"].default_value = 0.0
    mg = new("ShaderNodeMapping")
    mg.inputs["Scale"].default_value = (3.0, 90.0, 3.0)
    link(co.outputs["Object"], mg.inputs[0])
    link(mg.outputs[0], nz.inputs["Vector"])
    nz.inputs["Scale"].default_value, nz.inputs["Detail"].default_value = 2.0, 8.0
    grain = new("ShaderNodeMapRange")
    grain.inputs["To Min"].default_value, grain.inputs["To Max"].default_value = .70, 1.25
    link(nz.outputs["Fac"], grain.inputs["Value"])
    mul1 = new("ShaderNodeMixRGB")
    mul1.blend_type, mul1.inputs[0].default_value = "MULTIPLY", 1.0
    link(br.outputs["Color"], mul1.inputs[1])
    link(grain.outputs[0], mul1.inputs[2])
    geo, sep, fall, mul = new("ShaderNodeNewGeometry"), new("ShaderNodeSeparateXYZ"), new("ShaderNodeMapRange"), new("ShaderNodeMixRGB")
    fall.inputs["From Min"].default_value, fall.inputs["From Max"].default_value = -1.7, -0.30
    fall.inputs["To Min"].default_value, fall.inputs["To Max"].default_value = .12, 1.0
    mul.blend_type, mul.inputs[0].default_value = "MULTIPLY", 1.0
    link(geo.outputs["Position"], sep.inputs[0])
    link(sep.outputs["Y"], fall.inputs["Value"])
    link(mul1.outputs[0], mul.inputs[1])
    link(fall.outputs[0], mul.inputs[2])
    link(mul.outputs[0], bsdf.inputs["Base Color"])
    bump = new("ShaderNodeBump")
    bump.inputs["Strength"].default_value = .35
    inv = new("ShaderNodeMath")
    inv.operation = "SUBTRACT"
    inv.inputs[0].default_value = 1.0
    link(br.outputs["Fac"], inv.inputs[1])
    link(inv.outputs[0], bump.inputs["Height"])
    link(bump.outputs["Normal"], bsdf.inputs["Normal"])
    RS["box"]((8, 12, .02), (0, -3.0, -.01), m=floor, name="stage_floor")
    wall = pbr("page_wall", WALL, rough=.95)
    wall.node_tree.nodes["Principled BSDF"].inputs["Specular Tint"].default_value = WALL_TINT
    RS["box"]((8, .05, 4), (0, 2.6, 2.0), m=wall, name="stage_back")
    card = pbr("page_card", (0, 0, 0), emission=(.97, .96, .95), strength=.07)
    o = RS["box"]((4.0, .02, 2.2), (0, -8.5, 1.6), m=card, name="reflection_card")
    o.visible_camera = False
    w = bpy.data.worlds.new("page")
    w.use_nodes = True
    w.node_tree.nodes["Background"].inputs["Color"].default_value = (.003, .0027, .0024, 1)
    scene.world = w


def area(name, loc, aim, watts, size, kelvin, spread=None):
    d = bpy.data.lights.new(name, "AREA")
    d.energy, d.size = watts, size
    d.color = kelvin_rgb(kelvin)
    if spread:
        d.spread = radians(spread)
    o = bpy.data.objects.new(name, d)
    scene.collection.objects.link(o)
    o.visible_camera = False
    o.location = loc
    o.rotation_euler = (Vector(aim) - Vector(loc)).to_track_quat("-Z", "Y").to_euler()
    return o


def kelvin_rgb(k):
    return {2400: (1.0, .66, .38), 2700: (1.0, .72, .45), 3000: (1.0, .77, .55), 3200: (1.0, .80, .60), 4000: (1.0, .87, .74), 4500: (1.0, .93, .86),
            5000: (.96, .94, .90), 6500: (.95, .97, 1.0)}[k]


def lights(target, size, key=1.0, key_at=(-1.7, -1.8, 1.7), key_size=.9, pool=1.0, rim=1.0, pool_k=2700):
    """A near-neutral key from the upper left, a soft cool fill from the right, two rims from behind and above that pick
    out the top edge and the corners, and a warm pool on the back wall so the ground is a dark gradient, not flat. The
    gear's light is near white so black reads black, silver silver and cream cream (2700 K made them gold, the owner:
    "look kinda gold"); only the pool, which falls on the wall, stays warm."""
    t = Vector(target)
    s = max(size, .5)
    area("key", t + Vector(key_at) * s * 1.6, t, 300 * key * s * s, key_size * s, 5000)
    area("fill", t + Vector((2.0, -1.6, .2)) * s * 1.6, t, 22 * s * s, 2.0 * s, 6500)
    for sx in (-1, 1):
        area("rim", t + Vector((sx * .9, 1.0, 1.25)) * s, t + Vector((0, -.05, .1)), 110 * rim * s * s, .45 * s, 4500)
    area("pool", (t.x, 1.4, t.z + .4 * s), (t.x, 2.6, t.z + .05), 22 * pool * s * s, .8 * s, pool_k, spread=45)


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


EXPOSURE = [0.0]


def setup_render():
    r = scene.render
    r.engine = "CYCLES"
    r.resolution_x, r.resolution_y, r.resolution_percentage = int(W * SCALE), int(H * SCALE), 100
    scene.cycles.samples = SAMPLES
    scene.cycles.use_denoising, scene.cycles.denoiser = True, "OPENIMAGEDENOISE"
    scene.cycles.max_bounces = 8
    scene.cycles.caustics_reflective = False         # no light thrown off the chrome toggle onto the panel (a pale streak)
    scene.view_settings.view_transform, scene.view_settings.look = "Filmic", "Medium High Contrast"
    scene.view_settings.exposure = EXPOSURE[0]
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


def glare(on):
    """A little bloom round what glows (only the lit-lamp pictures use it)."""
    scene.use_nodes = True
    nt = scene.node_tree
    if "glare" not in nt.nodes:
        rl, comp = nt.nodes.get("Render Layers"), nt.nodes.get("Composite")
        g = nt.nodes.new("CompositorNodeGlare")
        g.name, g.glare_type, g.quality, g.threshold, g.size, g.mix = "glare", "FOG_GLOW", "HIGH", 1.2, 6, -.55
        nt.links.new(rl.outputs["Image"], g.inputs["Image"])
        nt.links.new(g.outputs["Image"], comp.inputs["Image"])
    scene.render.use_compositing = on


def soften(path, edge=16):
    """A crop's edge fades out over edge pixels, so laid on its plate it leaves no line where two renders' noise differ."""
    im = bpy.data.images.load(path)
    w, h = im.size
    a = np.array(im.pixels[:], np.float32).reshape(h, w, 4)
    rx = np.clip(np.minimum(np.arange(w), np.arange(w)[::-1]) / edge, 0, 1)
    ry = np.clip(np.minimum(np.arange(h), np.arange(h)[::-1]) / edge, 0, 1)
    a[..., 3] *= np.minimum(ry[:, None], rx[None, :])
    im.pixels[:] = a.ravel()
    im.save()
    bpy.data.images.remove(im)


def render(path, border=None, bloom=False, soft=False):
    if band_app_running():
        raise SystemExit("STOPPED before %s: the band's app is running." % os.path.basename(path))
    r = scene.render
    r.use_border = border is not None
    if border:
        x0, y0, x1, y1 = border
        r.border_min_x, r.border_max_x = x0 / W, x1 / W
        r.border_min_y, r.border_max_y = 1 - y1 / H, 1 - y0 / H
        r.use_crop_to_border = True
    glare(bloom)
    t = time.time()
    bpy.ops.render.render(write_still=False)
    bpy.data.images["Render Result"].save_render(path)
    if soft:
        soften(path)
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
    global H
    H = 1136
    clear()
    stage()
    b, S = A.Build(A.Scene(RS)), Shapes(RS)
    brushed(S)
    bulb = special_materials()
    c = cab(b, kind, "plain")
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
    plate_cam = camera((0, -7.0, zc), aim, fw, centre=(0, top - fw * H / W / 2 - .012))
    # (the camera level with the panel; the frame's foot cuts the cab)
    finish()
    EXPOSURE[0] = .35
    lights(aim, .9, key=1.25, pool=.5)
    setup_render()
    name = "amp_%s_%s" % (look, kind)
    d = os.path.join(OUT, name)
    os.makedirs(d, exist_ok=True)
    for k in knobs:
        for o in tagged(k.name):
            o.visible_camera = o.visible_glossy = False      # the knob caps are the filmstrip's; their shadows stay
    for o in bpy.data.objects:                         # the key light seen in the chrome lever, seen again in the panel,
        if o.name.split(".")[0] == "lever":             # made a pale streak beside the toggle: the panel does not see the lever
            o.visible_glossy = False
    bsdf = bulb.node_tree.nodes["Principled BSDF"]
    lamp = tagged("lamp_at")
    times = {}
    bsdf.inputs["Emission Strength"].default_value = 0.0
    times["plate"] = render(os.path.join(d, "plate.png"))
    lb = box_of(lamp, 80)
    bsdf.inputs["Emission Strength"].default_value = 60.0
    times["on"] = render(os.path.join(d, "on.png"), lb, bloom=True, soft=True)
    head_obj = [o for o in bpy.data.objects if o.name.startswith("head_on")][0]
    rec = dict(file=name + "/plate.png", size=[W, H], head=look, cab=kind,
               knobs=[dict(name=n, centre=px(k.matrix_world.translation), radius=round(abs(px(k.matrix_world @ Vector((KNOB_R[style], 0, 0)))[0] - px(k.matrix_world.translation)[0]), 1))
                      for n, k in zip(("Gain", "Bass", "Middle", "Treble", "Presence", "Volume"), knobs)],
               knobStyle=style, on=dict(file=name + "/on.png", at=lb[:2], size=[lb[2] - lb[0], lb[3] - lb[1]], centre=px(head_obj.matrix_world @ Vector((LAMP_X, hd["y"], hd["zc"])))),
               jack=px(head_obj.matrix_world @ Vector((JACK_X, hd["y"], hd["zc"]))), seconds=times)
    # the Sound card's picture (168 x 120 at 2x): the whole head on the whole cab, knobs on, the lamp off
    for k in knobs:
        for o in tagged(k.name):
            o.visible_camera = o.visible_glossy = True
    bsdf.inputs["Emission Strength"].default_value = 0.0
    tall, wide = lift + hd["h"] + .03, max(c["w"], HEAD_W)
    cw = max(wide * 1.12, tall * 1.12 * 168 / 120)
    camera((0, -7.0, tall * .55), (0, -.15, 0), cw, centre=(0, tall / 2 - .005))
    r = scene.render
    r.resolution_x, r.resolution_y = 672, 480
    times["card"] = render(os.path.join(d, "card.png"))
    rec["card"] = name + "/card.png"
    if kind == "2x12":                                  # the head's own small picture, from its place on the 2 x 12
        hw = HEAD_W * 1.10
        camera((0, -7.0, zc), aim, hw, centre=(0, lift + hd["h"] / 2 + .005))
        r.resolution_x, r.resolution_y = 448, 320
        times["thumb"] = render(os.path.join(OUT, "thumb_head_%s.png" % look))
    scene.camera = plate_cam
    setup_render()
    scene.camera = plate_cam
    setup_render()
    TABLE["plates"][name] = rec
    save_table()


CAB_POOL = {"1x12": .33, "2x12": .36, "4x10": .62, "4x12": 1.13}   # the wall's warm pool on each cab's plate, so the wall just
# above the cab (where the page takes its ground) is the amp plates' colour: the pool's bright middle sits higher or lower
# behind the cab's top as the cab is shorter or taller


def job_cab(kind):
    global H
    H = 1136
    clear()
    stage(.22)
    b, S = A.Build(A.Scene(RS)), Shapes(RS)
    c = cab(b, kind)
    finish()
    bpy.context.view_layer.update()
    mid = (0, c["front"], c["h"] * .5)
    fw = max(c["w"] / .58, c["h"] / .84 * W / H)
    camera((0, -7.0, c["h"] * .5), (0, c["front"], 0), fw, centre=(0, c["h"] * .5 - .03))
    EXPOSURE[0] = 1.0
    lights(mid, max(.9, c["h"] * 1.2), key=1.3, key_at=(-.9, -2.4, 1.1), key_size=.35, pool=float(os.environ.get("CAB_POOL", CAB_POOL[kind])), pool_k=2400)
    setup_render()
    name = "cab_" + kind
    d = os.path.join(OUT, name)
    os.makedirs(d, exist_ok=True)
    times = {"plate": render(os.path.join(d, "plate.png"))}
    if os.environ.get("PAGE_PLATE_ONLY"):               # (for tuning the light: the plate alone)
        return
    keep = (scene.camera, EXPOSURE[0])
    camera((0, -7.0, c["h"] * .5), (0, c["front"], 0), max(c["w"] * 1.14, c["h"] * 1.14 * 1.4), centre=(0, c["h"] * .5))
    scene.render.resolution_x, scene.render.resolution_y = 448, 320
    times["thumb"] = render(os.path.join(OUT, "thumb_cab_%s.png" % kind))
    scene.camera = keep[0]
    setup_render()
    sx, sy, sz = c["speakers"][-1 if len(c["speakers"]) < 4 else 3]           # the lower right speaker (the only one in a 1x12)
    r = c["r"]
    spots = {"Middle": 0.0, "Halfway": .45, "Edge": .82}
    rec = dict(file=name + "/plate.png", size=[W, H], cab=kind, speaker=dict(centre=px((sx, c["front"], sz)), radius=round(px((sx + r, c["front"], sz))[0] - px((sx, c["front"], sz))[0], 1)), mics={}, seconds=times)
    for word, f in spots.items():
        m = mic_stand(S, None, (sx - f * r, c["front"], sz))      # toward the cab's middle, as an engineer would move it
        bpy.context.view_layer.update()
        bx = box_of(tagged("mic"), 14)
        bx = [max(0, bx[0] - 90), max(0, bx[1] - 60), min(W, bx[2] + 110), H]   # with its shadow, down to the frame's foot
        times[word] = render(os.path.join(d, "mic_%s.png" % word.lower()), bx, soft=True)
        rec["mics"][word] = dict(file="%s/mic_%s.png" % (name, word.lower()), at=bx[:2], size=[bx[2] - bx[0], bx[3] - bx[1]], dot=px((sx - f * r, c["front"], sz)))
        for o in tagged("mic"):
            bpy.data.objects.remove(o, do_unlink=True)
        for o in [o for o in bpy.data.objects if o.name.startswith("mic")]:
            bpy.data.objects.remove(o, do_unlink=True)
    TABLE["plates"][name] = rec
    save_table()


PEDAL_H = 1476                      # the Pedals plate is the whole page behind the strip: 1120 x 738 points at 2x
# a slatted pedalboard of the common kind, sized for three pedals, the Boost in the middle: four flat rails with gaps
# between them, solid end plates, rubber feet, the back raised; W, D, rail width, gap, rail thickness, back raised by
BOARD = dict(w=.34, rails=4, rail=.032, gap=.020, t=.011, rise=.035, front=.024, plate=.010)
# the camera's frame width, the oak's brightness, the planks' phase, the key (where, how large, how strong), the rims
PEDALS = dict(frame=float(os.environ.get("PEDAL_FRAME", ".43")), light=float(os.environ.get("PEDAL_LIGHT", ".65")), floor_y=float(os.environ.get("PEDAL_FLOOR_Y", ".281")),
              key_x=float(os.environ.get("PEDAL_KEY_X", "-.4")), key_y=float(os.environ.get("PEDAL_KEY_Y", "-1.2")), key_z=float(os.environ.get("PEDAL_KEY_Z", "2.6")),
              key_size=float(os.environ.get("PEDAL_KEY_SIZE", "1.4")), key=float(os.environ.get("PEDAL_KEY", "1.6")), rim=float(os.environ.get("PEDAL_RIM", ".15")),
              plank=float(os.environ.get("PEDAL_PLANK", "1.3")),
              cables=os.environ.get("PEDAL_CABLES", "0") == "1")   # (cables: tried, read as wire hooks; left out)


def prism(name, poly, x0, x1, m, bev=0.0):
    """A solid from a polygon in the y-z plane, from x0 to x1 (an end plate)."""
    import bmesh
    bm = bmesh.new()
    a = [bm.verts.new((x0, y, z)) for y, z in poly]
    b = [bm.verts.new((x1, y, z)) for y, z in poly]
    bm.faces.new(a[::-1])
    bm.faces.new(b)
    n = len(poly)
    for k in range(n):
        bm.faces.new((a[k], a[(k + 1) % n], b[(k + 1) % n], b[k]))
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
    o = RS["place"](RS["mesh_obj"](name, bm, smooth=bev > 0), (0, 0, 0), (0, 0, 0), m)
    if bev:
        RS["bevel"](o, bev, 3)
    return o


def cable(name, pts, r, m, seg=12, sub=6):
    """A cable along a path (Catmull-Rom through the points), its section kept level (the path never runs straight up)."""
    import bmesh
    P = [Vector(q) for q in pts]
    P = [P[0]] + P + [P[-1]]
    path = []
    for k in range(1, len(P) - 2):
        p0, p1, p2, p3 = P[k - 1], P[k], P[k + 1], P[k + 2]
        for i in range(sub):
            t = i / sub
            path.append(.5 * (2 * p1 + (p2 - p0) * t + (2 * p0 - 5 * p1 + 4 * p2 - p3) * t * t + (3 * p1 - p0 - 3 * p2 + p3) * t ** 3))
    path.append(P[-2])
    bm = bmesh.new()
    rings = []
    for k, c in enumerate(path):
        tg = (path[min(k + 1, len(path) - 1)] - path[max(k - 1, 0)]).normalized()
        n = tg.cross(Vector((0, 0, 1)))
        n = n.normalized() if n.length > 1e-6 else Vector((1, 0, 0))
        bn = n.cross(tg).normalized()
        rings.append([bm.verts.new(c + (n * cos(2 * pi * j / seg) + bn * sin(2 * pi * j / seg)) * r) for j in range(seg)])
    for a, b in zip(rings, rings[1:]):
        for j in range(seg):
            bm.faces.new((a[j], a[(j + 1) % seg], b[(j + 1) % seg], b[j]))
    bm.faces.new(rings[0][::-1])
    bm.faces.new(rings[-1])
    return RS["place"](RS["mesh_obj"](name, bm), (0, 0, 0), (0, 0, 0), m)


def job_pedals():
    global H
    H = PEDAL_H
    clear()
    stage(PEDALS["light"])                              # (the oak as bright as the lit boards beside a cab on the Cab page)
    bpy.data.objects["stage_floor"].location.y += PEDALS["floor_y"]     # (one seam, under the board; none in the page's strip and chain, y 0-340)
    for n in bpy.data.materials["page_floor"].node_tree.nodes:     # wider planks here, so one spans the page's strip and chain (no seam in y 0-340)
        if n.type == "MAPPING" and abs(n.inputs["Location"].default_value[0] - .43) < 1e-6:
            n.inputs["Scale"].default_value[1] = 1 / PEDALS["plank"]
    S = Shapes(RS)
    S.chrome = pbr("page_chrome", (.80, .80, .80), rough=.05, metallic=1.0)
    # The Boost on a slatted pedalboard standing on the Cab page's oak floor (the owner: "the pedals on a pedal board on
    # the floor"; the first board, a carpeted tray, was "pretty bad looking"): dark anodised aluminium rails with a fine
    # blasted finish and rounded edges, the oak showing through the gaps, end plates, rubber feet, the back raised.
    alu = bumped(pbr("page_rail_alu", (.016, .016, .018), rough=.55, metallic=.75, spec=.4), 2500, .08, detail=4.0)
    rubber = pbr("page_foot", (.010, .010, .010), rough=.75)
    loop = pbr("page_loop", (.030, .030, .032), rough=1.0, spec=.25, sheen=.8)
    nt = loop.node_tree
    co, nz, cr = nt.nodes.new("ShaderNodeTexCoord"), nt.nodes.new("ShaderNodeTexNoise"), nt.nodes.new("ShaderNodeMapRange")
    nz.inputs["Scale"].default_value, nz.inputs["Detail"].default_value, nz.inputs["Roughness"].default_value = 700.0, 12.0, .75
    cr.inputs["To Min"].default_value, cr.inputs["To Max"].default_value = .45, 1.5
    mul = nt.nodes.new("ShaderNodeMixRGB")
    mul.blend_type, mul.inputs[0].default_value, mul.inputs[1].default_value = "MULTIPLY", 1.0, (.030, .030, .032, 1)
    bump = nt.nodes.new("ShaderNodeBump")
    bump.inputs["Strength"].default_value = .9
    for a, b in ((co.outputs["Object"], nz.inputs["Vector"]), (nz.outputs["Fac"], cr.inputs["Value"]), (cr.outputs[0], mul.inputs[2]),
                 (mul.outputs[0], nt.nodes["Principled BSDF"].inputs["Base Color"]), (nz.outputs["Fac"], bump.inputs["Height"]), (bump.outputs["Normal"], nt.nodes["Principled BSDF"].inputs["Normal"])):
        nt.links.new(a, b)
    lead = pbr("page_cable", (.016, .016, .018), rough=.42, spec=.4)
    plug = pbr("page_plug", (.020, .020, .022), rough=.35, metallic=.3, clearcoat=.3)
    B = BOARD
    D = B["rails"] * B["rail"] + (B["rails"] - 1) * B["gap"]
    th = math.asin(B["rise"] / D)
    feet = .004
    y0 = -D / 2 * cos(th)
    for sx in (-1, 1):                                    # rubber feet under the end plates, front and back
        for yy in (y0 + .012, y0 + D * cos(th) - .012):
            RS["cyl"](.0085, feet, (sx * (B["w"] / 2 - B["plate"] / 2), yy, feet / 2), m=rubber, seg=24, bev=.001)
    with group("board", (0, y0, B["front"]), (th, 0, 0)):  # (local: y up the slope from the front edge, z 0 on the rails' tops)
        L = B["w"] - 2 * B["plate"] + .002
        for k in range(B["rails"]):
            yc = k * (B["rail"] + B["gap"]) + B["rail"] / 2
            RS["box"]((L, B["rail"], B["t"]), (0, yc, -B["t"] / 2), m=alu, bev=.0035, name="board_rail")
            if min(yc + B["rail"] / 2, D / 2 + .061) - max(yc - B["rail"] / 2, D / 2 - .057) > .015:   # the rails the pedal stands on
                RS["box"]((.070, B["rail"] - .004, .0012), (0, yc, .0006), m=loop, name="board_tape")  # hook-and-loop under the pedal
        bottom = lambda y: (feet - B["front"] - y * sin(th)) / cos(th)
        poly = [(-.001, -.002), (D + .001, -.002), (D + .001, bottom(D + .001) + .002), (D - .03, bottom(D - .03)), (.02, bottom(.02)), (-.001, bottom(-.001) + .002)]
        for sx in (-1, 1):
            x = sx * (B["w"] / 2 - B["plate"] / 2)
            prism("board_end", poly, x - B["plate"] / 2, x + B["plate"] / 2, alu, bev=.0025)
        with group("pedal", (0, D / 2 + .002, .0012)) as ped:
            p = boost(S)
            knobs = [knob(S, "pageknob%d" % i, (x, y, p["h"]), (0, 0, 0), "boost") for i, (x, y) in enumerate(p["knobs"])]
        if PEDALS["cables"]:                            # pancake plugs in the two jacks, short cables down through the gap behind the pedal, under the board
            yb, zc = D / 2 + .002 + p["d"] / 2, .0012 + p["h"] * .5
            gy = min((k * (B["rail"] + B["gap"]) - B["gap"] / 2 for k in range(1, B["rails"])), key=lambda g: abs(g - yb - .012))   # the gap just behind the pedal
            for sx in (-1, 1):
                x = sx * (p["w"] / 2 - .016)
                RS["cyl"](.0105, .0075, (x, yb + .0062, zc), (radians(-90), 0, 0), plug, seg=32, bev=.002, name="board_plug")
                cable("board_cable", [(x + sx * .0095, yb + .0062, zc - .003), (x + sx * .020, yb + .009, .007), (x + sx * .030, gy + .004, -.004),
                                      (x + sx * .034, gy, -.020)], .0026, lead)
    bpy.context.view_layer.update()
    aim = (0, 0, .045)
    camera((0, -1.10, 4.3), aim, PEDALS["frame"])
    board = [o for o in bpy.data.objects if o.name.startswith(("board_", "pageknob", "pedal")) and o.type == "MESH"] + tagged("board")
    low = box_of(board, 0)[3]                            # the board's foot in the frame, then the frame moved so it stands 110 px off the plate's foot
    scene.camera.data.shift_y += ((H - 110) - low) / W
    bpy.context.view_layer.update()
    bx = box_of(board, 0)
    EXPOSURE[0] = -.3
    lights(aim, .6, key=PEDALS["key"], pool=0.0, rim=PEDALS["rim"], key_at=(PEDALS["key_x"], PEDALS["key_y"], PEDALS["key_z"]), key_size=PEDALS["key_size"])
    setup_render()
    d = os.path.join(OUT, "pedals")
    os.makedirs(d, exist_ok=True)
    for k in knobs:
        for o in tagged(k.name):
            o.visible_camera = o.visible_glossy = False
    led_m = bpy.data.materials["page_led"].node_tree.nodes["Principled BSDF"]
    times = {"plate": render(os.path.join(d, "plate.png"))}
    lb = box_of(tagged("led_at"), 80)
    led_m.inputs["Emission"].default_value, led_m.inputs["Emission Strength"].default_value = (.12, 1.0, .25, 1), 3.0
    times["led_on"] = render(os.path.join(d, "led_on.png"), lb, bloom=True, soft=True)
    led_m.inputs["Emission Strength"].default_value = 0.0
    fs = [o for o in bpy.data.objects if o.name.startswith("pedal_footswitch")][0]
    fb = box_of(tagged("pedal_footswitch") + tagged("footswitch_fixed"), 24)
    fs.location.z -= .0022
    times["footswitch_down"] = render(os.path.join(d, "footswitch_down.png"), fb, soft=True)
    fs.location.z += .0022
    for k in knobs:                                      # the pedal's own small picture: knobs on, LED off
        for o in tagged(k.name):
            o.visible_camera = o.visible_glossy = True
    keep = scene.camera
    camera((0, -.38, 1.6), aim, .16)
    scene.render.resolution_x, scene.render.resolution_y = 448, 320
    times["thumb"] = render(os.path.join(OUT, "thumb_pedal.png"))
    scene.camera = keep
    setup_render()
    ped = [o for o in bpy.data.objects if o.name.startswith("pedal") and o.type == "EMPTY" and o.parent and o.parent.name.startswith("board")][0]
    TABLE["plates"]["pedals"] = dict(file="pedals/plate.png", size=[W, H], view=[0, 0, W, H], boostLine=min(H - 30, bx[3] + 50), board=bx, knobStyle="boost",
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
    half = 56                                           # 112 x 112 frames; the Boost's knob (about 100 px) fits too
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


def job_pack(ship):
    """What the app ships, from the renders: plates and mic layers as JPEG (quality 85, through macOS's sips), the lit and
    pressed layers as PNG with alpha, each knob style as one strip of 101 frames (PNG, alpha), the small pictures, and
    page.json with every file and position. Mic layers are opaque JPEG: the app fades their outer 16 px (feather)."""
    import pngio
    ship = os.path.abspath(ship)
    os.makedirs(ship, exist_ok=True)
    tmp = os.path.join(ship, ".tmp.png")

    def load(p):
        im = bpy.data.images.load(os.path.join(OUT, p))
        im.colorspace_settings.name = "Non-Color"
        w, h = im.size
        a = np.array(im.pixels[:], np.float32).reshape(h, w, im.channels)[::-1]
        bpy.data.images.remove(im)
        return np.clip(a * 255 + .5, 0, 255).astype(np.uint8)

    def jpeg(a, name):
        """Blender's own JPEG writer (libjpeg, quality 85, chroma at half size): about 40 % smaller than sips at the same
        number. The view transform is set to Standard so the picture's bytes go out as they are."""
        pngio.write(tmp, a[..., :3])
        scene.view_settings.view_transform, scene.view_settings.look, scene.view_settings.exposure = "Standard", "None", 0.0
        st = scene.render.image_settings
        st.file_format, st.color_mode, st.quality = "JPEG", "RGB", 85
        im = bpy.data.images.load(tmp)
        im.save_render(os.path.join(ship, name), scene=scene)
        bpy.data.images.remove(im)
        return name

    def png(a, name):
        if a.shape[-1] == 4:                            # nothing under no alpha: it packs smaller
            a = a.copy()
            a[a[..., 3] == 0, :3] = 0
        pngio.write(os.path.join(ship, name), a, level=9)
        return name

    def pool(a, f):
        h, w = a.shape[0] // f * f, a.shape[1] // f * f
        return (a[:h, :w].astype(np.float32).reshape(h // f, f, w // f, f, -1).mean((1, 3)) + .5).astype(np.uint8)

    out = {"note": "Design/07-built-in-amp.md A16. Positions in plate pixels (2240 x 1136, x right, y down). Layers with 'at' are laid on "
                   "their plate at that point; 'feather' px at a layer's edges fade to the plate.", "plates": {}, "knobs": {}, "small": {}}
    for name, rec in TABLE["plates"].items():
        r = json.loads(json.dumps(rec))
        r.pop("seconds", None)
        r["file"] = jpeg(load(rec["file"]), name + ".jpg")
        if "on" in rec:                                 # one lit lamp per head: the head stands in the same place on every cab
            twin = TABLE["plates"].get("amp_%s_2x12" % rec["head"], rec)
            if twin["on"]["at"] == rec["on"]["at"] and twin["on"]["size"] == rec["on"]["size"]:
                r["on"]["file"] = "amp_%s_on.png" % rec["head"]
                if not os.path.exists(os.path.join(ship, r["on"]["file"])):
                    png(load(twin["on"]["file"]), r["on"]["file"])
            else:
                r["on"]["file"] = png(load(rec["on"]["file"]), name + "_on.png")
        if "led" in rec:
            r["led"]["file"] = png(load(rec["led"]["file"]), name + "_led_on.png")
        if "footswitch" in rec:
            r["footswitch"]["down"] = png(load(rec["footswitch"]["down"]), name + "_footswitch_down.png")
        for word, m in rec.get("mics", {}).items():
            r["mics"][word]["file"] = jpeg(load(m["file"]), "%s_mic_%s.jpg" % (name, word.lower()))
            r["mics"][word]["feather"] = 16
        if "card" in rec:
            r["card"] = jpeg(pool(load(rec["card"]), 4), name + "_card.jpg")
        out["plates"][name] = r
    for style, k in TABLE.get("knobs", {}).items():
        frames = [load("knobs_%s/%03d.png" % (style, f)) for f in range(101)]
        out["knobs"][style] = dict(file=png(np.concatenate(frames, 0), "knob_%s.png" % style), frames=101, size=k["size"], centre=k["centre"],
                                   layout="frames stacked top to bottom, frame 0 (the knob at 0) first", turn=k["turn"])
    for f in sorted(os.listdir(OUT)):
        if f.startswith("thumb_") and f.endswith(".png"):
            a, key = load(f), f[6:-4]
            out["small"][key] = dict(row=jpeg(pool(a, 4), key + "_112x80.jpg"), list=jpeg(pool(a[10:310, 4:444], 5), key + "_88x60.jpg"))
    os.remove(tmp)
    json.dump(out, open(os.path.join(ship, "page.json"), "w"), indent=1)
    total = sum(os.path.getsize(os.path.join(ship, f)) for f in os.listdir(ship))
    print("PACKED %d files, %.2f MB" % (len(os.listdir(ship)), total / 1e6), flush=True)


started = time.time()
for j in JOBS:
    name, *args = j.split(":")
    {"amp": job_amp, "cab": job_cab, "pedals": job_pedals, "knobs": job_knobs, "preview": job_preview, "pack": job_pack}[name](*args)
print("DONE in %.1f s" % (time.time() - started))

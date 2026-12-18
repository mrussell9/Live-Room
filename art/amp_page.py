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
RS = {"__file__": os.path.join(HERE, "render.py"), "__name__": "render_defs"}
exec(compile(src, RS["__file__"], "exec"), RS)
sys.argv = saved
import amp_shapes as A
from pedal_shapes import Shapes

group, pbr, scene = RS["group"], RS["pbr"], bpy.context.scene
MM = 0.001
W, H = 2240, 1136                                   # a plate: 1120 x 568 points at 2x (A16)
SAMPLES = int(os.environ.get("PAGE_SAMPLES", "256"))
SCALE = float(os.environ.get("PAGE_SCALE", "1"))   # under 1: a quick look at a smaller size; 2 (plates), 2.5 (knob strips): Retina
# PAGE_CUT=1 (the owner, 2026-12-17: the page is the Stage's charcoal, "a red tint around the buttons and on/off switch",
# "very low res"): the gear alone on a transparent ground (no wall, no floor seen; they still bounce and are seen in the
# chrome, neutral grey), every light white (no warm pool), the jewel neutral dark glass, amber when lit; the head's toggle
# also rendered down (a layer per position); a cab plate is its old 2240 view only. Shipped by art/amp_page_ship.py.
CUT = os.environ.get("PAGE_CUT", "") == "1"
JEWEL_OFF, JEWEL_ON = (.30, .30, .30), (1.0, .40, .03)      # (CUT) the jewel's glass unlit and lit; the bulb behind it
BULB_ON = (1.0, .62, .28)
LAMP_ON = float(os.environ.get("PAGE_LAMP", "3"))         # (CUT) the bulb's strength lit (was 30: the jewel a white blob, its facets gone)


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
        m = pbr("amp2_page_jewel_glass", JEWEL_OFF if CUT else (1.0, .16, .05), rough=.04)
        b = m.node_tree.nodes["Principled BSDF"]
        b.inputs["Transmission"].default_value, b.inputs["IOR"].default_value = 1.0, 1.55
        m2 = pbr("amp2_page_bulb", (.42, .41, .40) if CUT else (1.0, .55, .25), rough=.3)   # (CUT: a clear bulb, grey unlit)
        m2.node_tree.nodes["Principled BSDF"].inputs["Emission"].default_value = (*BULB_ON, 1) if CUT else (1.0, .42, .12, 1)
        pbr("amp2_page_bulb_socket", (.02, .02, .02), rough=.4, metallic=.6)
    if CUT:   # (the materials may have been made already from the plain table, by the frame's first build: set them here)
        b = bpy.data.materials["amp2_page_jewel_glass"].node_tree.nodes["Principled BSDF"]
        b.inputs["Base Color"].default_value, b.inputs["Roughness"].default_value = (*JEWEL_OFF, 1), .04
        b.inputs["Transmission"].default_value, b.inputs["IOR"].default_value = 1.0, 1.55
        b = bpy.data.materials["amp2_page_bulb"].node_tree.nodes["Principled BSDF"]
        b.inputs["Base Color"].default_value, b.inputs["Emission"].default_value = (.42, .41, .40, 1), (*BULB_ON, 1)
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
# PAGE_HEAD_W (the owner, 2026-12-14: the heads were too wide on their cabs; 0.58, was 0.66): every head that wide, its height and
# panel with it, the knobs, jack, lamp and switch spaced with it; the knobs and their scales keep their real size. The
# page's frame follows the head (HEAD_W / .84), so the head is the same size on screen and the cab shows wider round it
HEAD_S = float(os.environ.get("PAGE_HEAD_W", "0.58")) / HEAD_W
if HEAD_S != 1.0:
    HEAD_W, PANEL_H = HEAD_W * HEAD_S, PANEL_H * HEAD_S
    KNOB_X = [x * HEAD_S for x in KNOB_X]
    JACK_X, LAMP_X, SWITCH_X = JACK_X * HEAD_S, LAMP_X * HEAD_S, SWITCH_X * HEAD_S
    for _L in HEADS.values():
        _L["h"] *= HEAD_S
KNOB_R = {"amp": 12.5 * MM, "cream": 12.5 * MM, "boost": 9.0 * MM, "board": 9.0 * MM, "board_cream": 9.0 * MM, "board_metal": 9.0 * MM}
BOARD_CAP = ["board"]                                   # the cap board_scene puts on its knobs (knobs:board_cream ...)


# ----------------------------------------------------------------------------- the knob (each a group of its own: it turns)
def knob(S, name, loc, rot, style, value=5.0):
    """A skirted bakelite knob: a flat skirt with a line, a knurled body, a flat top with a white pointer line. Its axis is the
    group's +Z; its pointer the group's +Y at value 5 (12 o'clock), from 7 o'clock (0) to 5 o'clock (10)."""
    R = KNOB_R[style]
    s = R / (12.5 * MM)
    Rb = 9.4 * MM * s
    light_cap = style in ("cream", "board_cream", "board_metal")
    if style == "board_metal":                              # a turned aluminium cap
        body = pbr("page_knob_board_metal", (.62, .62, .63), rough=.38, metallic=1.0, aniso=.3)
    elif style == "board_cream":                            # cream, darker than the amps' (straight down, it takes the key full on)
        body = pbr("page_knob_board_cream", (.46, .39, .27), rough=.34, spec=.5, clearcoat=.35, cc_rough=.12)
    else:
        body = pbr("page_knob_" + ("cream" if style == "board_cream" else "boost" if style == "board" else style), (.80, .74, .60) if light_cap else (.011, .011, .012),
                   rough=.30 if light_cap else .27, spec=.5, clearcoat=.35, cc_rough=.12)
    white = pbr("page_knob_line" + ("_dark" if light_cap else ""), (.02, .02, .02) if light_cap else (.86, .85, .82), rough=.45)
    if style not in ("boost", "board", "board_cream", "board_metal"):                                    # the amps': a bright turned-aluminium skirt with a black line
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


# ----------------------------------------------------------------------------- the head's lamp and power toggle
# (the owner, 2026-12-18: the toggle "still not great looking", the light "could also use a higher resolution"). Our own
# parts, sized as the real ones are: a bat-handle toggle on a 12 mm threaded bushing with a hex nut on a dress washer, and a
# jewel lamp, a faceted amber dome in a chrome bezel with a fluted cone. The camera is front on, so what reads is what
# faces it: the washer's lip, the nut's chamfer, the thread's crests and the bat; the bezel's flutes and the facets.
A.MATS.update({
    "page_chrome_hi": A.M((.86, .86, .87), .045, 1.0), "page_chrome_lever": A.M((.86, .86, .87), .045, 1.0), "page_nickel": A.M((.74, .73, .71), .12, 1.0),
    "page_washer": A.M((.70, .70, .71), .16, 1.0), "page_reflector": A.M((.80, .80, .80), .10, 1.0),
})


def studio_env(names=("amp2_page_chrome_hi", "amp2_page_chrome_lever", "amp2_page_nickel", "amp2_page_washer")):
    """The bright parts' own surroundings to mirror (the scene round them is dark on purpose, and the panel mirrors what
    the camera has behind it, so lighting the room for the chrome would light the panel too): a soft light from above,
    a bright soft box up to the left and a thin strip to the right, dark below the horizon, looked up by the reflection's
    direction and added as light, darkened in the parts' own creases (AO). Only these materials see it."""
    for name in names:
        m = bpy.data.materials.get(name)
        if m is None or "lr_env" in m:
            continue
        m["lr_env"] = 1
        nt = m.node_tree
        new, link = nt.nodes.new, nt.links.new
        bsdf, out = nt.nodes["Principled BSDF"], nt.nodes["Material Output"]
        tc = new("ShaderNodeTexCoord")

        def lobe(direction, lo, hi, gain):
            d = Vector(direction).normalized()
            dp = new("ShaderNodeVectorMath")
            dp.operation = "DOT_PRODUCT"
            dp.inputs[1].default_value = d
            link(tc.outputs["Reflection"], dp.inputs[0])
            mr = new("ShaderNodeMapRange")
            mr.interpolation_type = "SMOOTHERSTEP"
            mr.inputs["From Min"].default_value, mr.inputs["From Max"].default_value = lo, hi
            mr.inputs["To Min"].default_value, mr.inputs["To Max"].default_value = 0.0, gain
            link(dp.outputs["Value"], mr.inputs["Value"])
            return mr.outputs[0]
        parts = [lobe((0, 0, 1), -.12, .55, .55), lobe((-.65, -.45, .62), .82, .96, 3.2), lobe((.85, -.35, .15), .93, .985, 1.1)]
        total = parts[0]
        for p_ in parts[1:]:
            add = new("ShaderNodeMath")
            add.operation = "ADD"
            link(total, add.inputs[0])
            link(p_, add.inputs[1])
            total = add.outputs[0]
        ao = new("ShaderNodeAmbientOcclusion")
        ao.inputs["Distance"].default_value, ao.samples = .004, 8
        col = new("ShaderNodeMixRGB")
        col.blend_type, col.inputs[0].default_value = "MULTIPLY", 1.0
        col.inputs[1].default_value = bsdf.inputs["Base Color"].default_value
        link(ao.outputs["AO"], col.inputs[2])
        em = new("ShaderNodeEmission")
        link(col.outputs[0], em.inputs["Color"])
        link(total, em.inputs["Strength"])
        sh = new("ShaderNodeAddShader")
        link(bsdf.outputs[0], sh.inputs[0])
        link(em.outputs[0], sh.inputs[1])
        link(sh.outputs[0], out.inputs["Surface"])
        if name == "amp2_page_chrome_lever":        # the bat's shadow at 40 %: whole, it drew a long hard line across the panel
            lp, tr, mx, k = new("ShaderNodeLightPath"), new("ShaderNodeBsdfTransparent"), new("ShaderNodeMixShader"), new("ShaderNodeMath")
            k.operation, k.inputs[1].default_value = "MULTIPLY", .6
            link(lp.outputs["Is Shadow Ray"], k.inputs[0])
            link(k.outputs[0], mx.inputs[0])
            link(sh.outputs[0], mx.inputs[1])
            link(tr.outputs[0], mx.inputs[2])
            link(mx.outputs[0], out.inputs["Surface"])


def ring_mesh(b, name, rows, mat, smooth=38, close=False):
    """rows of (r, z) arrays, each as long as every other (one value per angle round, starting at angle 0 = +x and going
    counter-clockwise seen from the front), from the foot up and in: turned faces like Build.turned, r a function of the angle."""
    n = len(rows[0][0])
    th = np.arange(n) * 2 * pi / n
    v = [(float(r[i] * cos(th[i])), float(r[i] * sin(th[i])), float(z[i])) for r, z in rows for i in range(n)]
    f = [(a * n + i, a * n + (i + 1) % n, (a + 1) * n + (i + 1) % n, (a + 1) * n + i) for a in range(len(rows) - 1) for i in range(n)]
    if close:
        f.append(tuple((len(rows) - 1) * n + i for i in range(n)))
    b.mesh(name, v, f, mat, smooth)


TOGGLE_TILT = radians(32)                           # the bat's lean off the panel's normal, up (on) or down (off): more than a
# real one's throw, so front on (the page's camera) the bat reaches well past the nut and up reads from down at a glance
TOGGLE_S, LAMP_S = 1.3, 1.12                        # the toggle and the lamp a little over life size, to read beside the knobs


def bat_toggle(b, x, y, z):
    """The power toggle, front on: a dress washer, a hex nut (15 mm across the flats, its corners chamfered), the threaded
    bushing standing out of it, a dark bore, and the bat (a slim shaft swelling to a round end, 27 mm from its pivot)
    leaning up. Every part is under the group "toggle"; the bat's meshes are named "lever" (job_lever mirrors them down)."""
    m, n = MM * TOGGLE_S, 144
    th = np.arange(n) * 2 * pi / n
    full = lambda r: np.full(n, r * m)
    with b.facing("toggle", x, y, z):
        b.turned("toggle_washer", [(11.6 * m, 0), (11.6 * m, .45 * m), (11.3 * m, .85 * m), (10.8 * m, 1.0 * m), (8.9 * m, 1.0 * m)], "page_washer", 128, smooth=40, close=False)
        a, z0, z1 = 7.5, 1.0, 5.0                   # the nut: its flats' half-width, foot, top (mm)
        hexr = a / np.cos(np.radians((np.degrees(th) % 60.0) - 30.0))
        rows = []
        for zz in (z0, z0 + .12, z0 + .3, z0 + .6, z1 - 1.0, z1 - .75, z1 - .55, z1 - .38, z1 - .24, z1 - .12, z1):
            r = np.minimum(hexr, np.minimum(a * .965 + (z1 - zz) * 1.732, a * .99 + (zz - z0) * 1.732))
            rows.append((r * m, full(zz)))
        rows.append((full(6.45), full(z1)))
        ring_mesh(b, "toggle_nut", rows, "page_nickel", smooth=35)
        R, depth, pitch, zt = 6.3, .42, .80, z1 + 4.2   # the bushing: 12.6 mm across its threads, 32 to the inch
        rows = []
        for zz in np.arange(z1, zt + 1e-6, .05):
            phase = zz / pitch - th / (2 * pi)
            r = R - depth * (.5 + .5 * np.cos(2 * pi * phase))
            r = np.minimum(r, R - .55 + (zt - zz) * 1.0)
            rows.append((r * m, np.full(n, zz * m)))
        rows += [(full(R - .8), full(zt)), (full(3.4), full(zt)), (full(3.1), full(zt - .3)), (full(3.0), full(zt - 1.2))]
        ring_mesh(b, "toggle_bushing", rows, "page_nickel", smooth=60)
        b.turned("toggle_bore", [(3.05 * m, (zt - 1.1) * m), (.01 * m, (zt - 1.1) * m)], "amp_gap", 48, close=False)
        # the bat, about its pivot inside the bushing: u along it, r its radius (mm)
        piv, L = zt - 2.2, 28.0
        prof = [(0.0, 2.0), (3.0, 2.0), (7.0, 1.85), (10.0, 1.95), (14.0, 2.3), (18.0, 2.75), (21.5, 3.05), (L - 3.2, 3.2)]
        prof += [(L - 3.2 + 3.2 * sin(radians(k)), 3.2 * cos(radians(k))) for k in (15, 30, 45, 60, 72, 82, 89)]
        k = 64
        ax, e2 = np.array((0, sin(TOGGLE_TILT), cos(TOGGLE_TILT))), np.array((0, cos(TOGGLE_TILT), -sin(TOGGLE_TILT)))
        e1 = np.array((1.0, 0, 0))
        v = []
        for u, r in prof:
            for i in range(k):
                c, s_ = cos(2 * pi * i / k), sin(2 * pi * i / k)
                p = np.array((0, 0, piv)) + ax * u + (e1 * c + e2 * s_) * r
                v.append(tuple(p * m))
        f = [(a_ * k + i, a_ * k + (i + 1) % k, (a_ + 1) * k + (i + 1) % k, (a_ + 1) * k + i) for a_ in range(len(prof) - 1) for i in range(k)]
        f.append(tuple((len(prof) - 1) * k + i for i in range(k)))
        b.mesh("lever", v, f, "page_chrome_lever", 60)


def jewel_lamp(b, x, y, z):
    """The power lamp: a chrome flange, a fluted cone up to a rolled lip, and in it a faceted jewel (an amber glass dome cut
    in staggered rings of twelve facets) over a bulb in a bright reflector cup. Every part is under "lamp_at"."""
    m, n = MM * LAMP_S, 240
    th = np.arange(n) * 2 * pi / n
    full = lambda r: np.full(n, r * m)
    with b.facing("lamp_at", x, y, z):
        b.turned("lamp_flange", [(11.8 * m, 0), (11.8 * m, .5 * m), (11.5 * m, .9 * m), (11.0 * m, 1.05 * m)], "page_chrome_hi", 160, close=False)
        rows = []
        for t in np.linspace(0, 1, 9):                       # a cone, a little domed
            rows.append((full(11.0 - 2.3 * t), full(1.05 + 2.5 * sin(t * pi / 2) ** .8)))
        rows += [(full(8.55), full(3.8)), (full(8.2), full(4.15)), (full(7.7), full(4.3)), (full(7.3), full(4.15))]
        ring_mesh(b, "lamp_bezel", rows, "page_chrome_hi", smooth=50)
        b.turned("lamp_socket", [(7.3 * m, 4.1 * m), (7.2 * m, 2.0 * m), (5.0 * m, .9 * m), (.01 * m, .7 * m)], "page_reflector", 96, close=False)
        b.turned("lamp_bulb", [(.01 * m, 1.1 * m), (3.0 * m, 1.5 * m), (3.4 * m, 3.6 * m), (2.2 * m, 5.5 * m), (.01 * m, 5.9 * m)], "page_bulb", 32)
        # the jewel: rings of 12 points, each turned half a facet from the one under it, and a point on top
        rings = [(7.35, 3.7, 0), (7.0, 5.7, .5), (5.9, 7.45, 0), (4.0, 8.75, .5), (1.9, 9.45, 0)]
        v, f, k = [], [], 12
        for r, zz, off in rings:
            v += [(r * m * cos(2 * pi * (i + off) / k), r * m * sin(2 * pi * (i + off) / k), zz * m) for i in range(k)]
        v.append((0, 0, 9.75 * m))
        for a_ in range(len(rings) - 1):
            lo, hi = a_ * k, (a_ + 1) * k
            if rings[a_][2] == 0:                    # (lo i, lo i+1, hi i) and (hi i, lo i+1, hi i+1)
                for i in range(k):
                    f += [(lo + i, lo + (i + 1) % k, hi + i), (hi + i, lo + (i + 1) % k, hi + (i + 1) % k)]
            else:                                    # (lo i between hi i and hi i+1)
                for i in range(k):
                    f += [(lo + i, hi + (i + 1) % k, hi + i), (lo + i, lo + (i + 1) % k, hi + (i + 1) % k)]
        top = len(rings) - 1
        f += [(top * k + i, top * k + (i + 1) % k, len(v) - 1) for i in range(k)]
        f.append(tuple(range(k))[::-1])
        P, out = np.array(v), []
        for q in f:                                   # every face turned to look out (the glass must be closed and right way out)
            a_ = P[list(q)]
            nrm = np.cross(a_[1] - a_[0], a_[2] - a_[0])
            out.append(q if np.dot(nrm, a_.mean(0) - np.array((0, 0, 6.0 * m))) > 0 else tuple(q[::-1]))
        b.mesh("lamp_jewel", v, out, "page_jewel_glass", 1)


def hex_nut(b, name, af, z0, z1, mat, inner, n=144, m=MM):
    """A hex nut facing out (af across the flats, from z0 to z1, mm), its corners chamfered at the top and a little at
    the foot, its top an annulus in to `inner`."""
    th = np.arange(n) * 2 * pi / n
    a = af / 2
    hexr = a / np.cos(np.radians((np.degrees(th) % 60.0) - 30.0))
    rows = []
    for zz in (z0, z0 + .12, z0 + .3, z0 + .6, z1 - 1.0, z1 - .75, z1 - .55, z1 - .38, z1 - .24, z1 - .12, z1):
        r = np.minimum(hexr, np.minimum(a * .965 + (z1 - zz) * 1.732, a * .99 + (zz - z0) * 1.732))
        rows.append((r * m, np.full(n, zz * m)))
    rows.append((np.full(n, inner * m), np.full(n, z1 * m)))
    ring_mesh(b, name, rows, mat, smooth=35)


def tube(b, name, path, r, mat, seg=40, radius=None):
    """A round tube along path (head-local metres), its frames carried along the path (no twist): the cable.
    radius(i): the radius at point i, or r."""
    P = np.asarray(path, float)
    T = np.gradient(P, axis=0)
    T /= np.linalg.norm(T, axis=1, keepdims=True)
    n0 = np.cross(T[0], (0, 0, 1.0)) if abs(T[0][2]) < .9 else np.cross(T[0], (1.0, 0, 0))
    n0 /= np.linalg.norm(n0)
    N, v = [n0], []
    for i in range(1, len(P)):
        nn = N[-1] - np.dot(N[-1], T[i]) * T[i]
        N.append(nn / np.linalg.norm(nn))
    for i, p in enumerate(P):
        bb = np.cross(T[i], N[i])
        rr = radius(i) if radius else r
        v += [tuple(p + rr * (cos(2 * pi * k / seg) * N[i] + sin(2 * pi * k / seg) * bb)) for k in range(seg)]
    f = [(a * seg + k, a * seg + (k + 1) % seg, (a + 1) * seg + (k + 1) % seg, (a + 1) * seg + k) for a in range(len(P) - 1) for k in range(seg)]
    b.mesh(name, v, f, mat, 50)


A.MATS.update({"page_cable": A.M((.016, .016, .017), .42), "page_boot": A.M((.022, .022, .023), .62)})


def input_jack(b, x, y, z, plugged=True):
    """The input jack and, in it, a guitar lead (the owner, 2026-12-18: "add a cable going into the amp like they have";
    decoration, it does nothing): a chamfered hex nut on a washer, a straight plug (a ribbed nickel collar, a plain
    shell), a black strain-relief boot with rings, and the cable, which runs on out a little, bends down under its own
    weight and hangs down in front of the cab, drifting a little left, out of the picture. Front on, the plug and boot are
    seen end on, rings round the jack; the cable is what reads. Its parts are under "lead" (the jack's under "jack_fixed",
    whose name and place the pedalboard's lead looks for)."""
    m = MM
    with b.facing("jack_fixed", x, y, z):
        b.turned("jack_washer", [(10.8 * m, 0), (10.8 * m, .4 * m), (10.5 * m, .75 * m), (10.0 * m, .85 * m), (7.6 * m, .85 * m)], "page_washer", 96, smooth=40, close=False)
        hex_nut(b, "amp_input", 14.0, .85, 3.9, "page_nickel", 6.4)
        b.turned("jack_tube", [(6.3 * m, 3.9 * m), (6.3 * m, 8.2 * m), (5.8 * m, 8.7 * m), (3.4 * m, 8.7 * m)], "page_nickel", 64, close=False)
        b.turned("jack_hole", [(3.4 * m, 8.5 * m), (.01 * m, 8.5 * m)], "amp_gap", 24, close=False)
    if not plugged:
        return
    with b.at("lead"):
        with b.facing("lead_plug", x, y, z):
            n = 96
            th = np.arange(n) * 2 * pi / n
            rows = []
            for zz in np.arange(8.8, 22.01, .2):             # the collar: a band of fine ribs round it, to grip by
                rib = .18 * (.5 + .5 * np.cos(2 * pi * (zz - 8.8) / 1.0)) if 11.0 < zz < 20.0 else 0.0
                rows.append((np.full(n, (6.9 - rib - (.5 if zz < 9.4 else 0.0)) * m), np.full(n, zz * m)))
            rows += [(np.full(n, 6.6 * m), np.full(n, 22.4 * m)), (np.full(n, 6.1 * m), np.full(n, 22.6 * m))]
            ring_mesh(b, "plug_collar", rows, "page_nickel", smooth=50)
            b.turned("plug_shell", [(6.1 * m, 22.6 * m), (6.1 * m, 36.0 * m), (5.9 * m, 36.6 * m), (5.4 * m, 36.9 * m)], "page_nickel", 96, close=False)
            prof = []
            for zz in np.arange(36.0, 70.01, .5):           # the boot: tapering, with rings
                t = (zz - 36.0) / 34.0
                rr = 5.6 - 2.1 * t ** .8 + (.35 * max(0.0, cos(2 * pi * (zz - 36.0) / 3.0)) ** 4 if 40 < zz < 66 else 0.0)
                prof.append((rr * m, zz * m))
            b.turned("plug_boot", prof, "page_boot", 64, smooth=50, close=False)
        # the cable, from the boot's end (70 mm out): on out, down, and hanging, a little left as it falls
        out = (0, -1.0, 0)
        p0 = np.array((x, y - .070, z))
        p3 = np.array((x - .012, y - .112, z - .17))
        c0, c1 = p0 + np.array(out) * .045, p3 + np.array((0, 0, .09))
        path = [tuple((1 - t) ** 3 * p0 + 3 * (1 - t) ** 2 * t * c0 + 3 * (1 - t) * t * t * c1 + t ** 3 * p3) for t in np.linspace(0, 1, 60)]
        for t in np.linspace(0, 1, 40)[1:]:
            path.append(tuple(p3 + np.array((-.030 * t ** 1.4, .010 * t, -.85 * t))))
        start = np.array(path[0]) - np.array(out) * .010            # (begun inside the boot)
        tube(b, "lead_cable", [tuple(start)] + path, 3.1 * m, "page_cable")


# ----------------------------------------------------------------------------- a head and a cab
def panel_print(b, y, zc, ink):
    """Round each knob: eleven ticks and the figures 2 to 8, open at the bottom; the names are the app's, under the knob."""
    for x in KNOB_X:
        b.scale(x, y - .00005, zc, .0160, ink, dots=11, size=.00072, line=.0005)
        for k in (2, 4, 6, 8):                      # (no 0 and 10: they stood beside the knob names the app draws; owner, 2026-12-18)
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
        input_jack(b, JACK_X, y, zc, plugged=CUT)
        jewel_lamp(b, LAMP_X, y, zc)
        bat_toggle(b, SWITCH_X, y, zc)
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
    S.slab("pedal_base", w, d, .0045, S.edge(.0004, .002, h - .011, 1, .0012), paint)    # (one painted casting: its sides show on the floor)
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
    if CUT:                                             # (neutral grey boards: they bounce onto the gear and show in its chrome)
        for nm, v in (("Color1", .060), ("Color2", .045), ("Mortar", .008)):
            br.inputs[nm].default_value = (v * floor_light, v * floor_light, v * floor_light, 1)
    RS["box"]((8, 12, .02), (0, -3.0, -.01), m=floor, name="stage_floor")
    wall = pbr("page_wall", (.003, .003, .003) if CUT else WALL, rough=.95)
    wall.node_tree.nodes["Principled BSDF"].inputs["Specular Tint"].default_value = WALL_TINT
    RS["box"]((8, .05, 4), (0, 2.6, 2.0), m=wall, name="stage_back")
    card = pbr("page_card", (0, 0, 0), emission=(.97, .96, .95), strength=.07)
    o = RS["box"]((4.0, .02, 2.2), (0, -8.5, 1.6), m=card, name="reflection_card")
    o.visible_camera = False
    w = bpy.data.worlds.new("page")
    w.use_nodes = True
    w.node_tree.nodes["Background"].inputs["Color"].default_value = (.0027, .0027, .0027, 1) if CUT else (.003, .0027, .0024, 1)
    scene.world = w
    if CUT:
        for n in ("stage_floor", "stage_back"):
            bpy.data.objects[n].visible_camera = False


def area(name, loc, aim, watts, size, kelvin, spread=None):
    d = bpy.data.lights.new(name, "AREA")
    d.energy, d.size = watts, size
    d.color = (1.0, 1.0, 1.0) if CUT else kelvin_rgb(kelvin)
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
    if CUT:
        pool = 0.0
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
    r.film_transparent = CUT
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
        e = .25                                         # a quarter pixel in: Blender's rounding then keeps every row and column
        r.border_min_x, r.border_max_x = (x0 + e) / W, (x1 + e) / W
        r.border_min_y, r.border_max_y = 1 - (y1 - e) / H, 1 - (y0 - e) / H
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
AMP_H = int(os.environ.get("AMP_H", "1800"))     # the Amp page's plates run on down the cab (the owner, 2026-12-14: "they should go
# all the way to the bottom of the image"): 2240 x 1800 fills a page fitted to its width down to 4:3 and a little past it
CAB_TOP = float(os.environ.get("CAB_TOP", "0"))  # the row of the cab's top front edge, the same in every amp plate (the head grows
# upward from it); 0: where the tallest head (bass) had it in the old 1136 frame, measured in job_amp


def cab_top_row(c):
    """The row of the cab's top front edge, where the head stands on it (plate pixels)."""
    return px((0, c["front"], c["h"]))[1]


def job_amp(look, kind):
    global W, H, CAB_TOP
    W, H = 2240, 1136
    if not CAB_TOP:                                     # the bass head's old frame, measured: the tallest head, so every head fits
        clear()
        b = A.Build(A.Scene(RS))
        c = cab(b, "2x12", "plain")
        with group("head_on", (0, -.01, c["h"] + .014)):
            hd = head(b, "bass")
        bpy.context.view_layer.update()
        lift, zc = c["h"] + .014, c["h"] + .014 + hd["zc"]
        fw = HEAD_W / .84
        camera((0, -7.0, zc), (0, -.01 - hd["d"] / 2, lift + hd["h"] * .40), fw, centre=(0, lift + hd["h"] + .030 - fw * H / W / 2 - .012))
        CAB_TOP = round(cab_top_row(c), 1)
        print("CAB_TOP %.1f (the bass head's old frame, on the 2x12)" % CAB_TOP, flush=True)
    H = AMP_H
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
    plate_cam = camera((0, -7.0, zc), aim, fw, centre=(0, top - fw * 1136 / W / 2 - .012))
    # (the camera level with the panel; the frame's foot cuts the cab.) Then the frame slid up or down so the cab's top edge
    # is on CAB_TOP in every plate: a shift is in frame widths
    for _ in range(2):
        plate_cam.data.shift_y += (CAB_TOP - cab_top_row(c)) / W
        bpy.context.view_layer.update()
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
    studio_env()
    if os.environ.get("PAGE_PROBE") == "1":
        head_obj = [o for o in bpy.data.objects if o.name.startswith("head_on")][0]
        return probe(d, head_obj, hd, bsdf, bpy.data.materials["amp2_page_jewel_glass"].node_tree.nodes["Principled BSDF"].inputs["Base Color"])
    times["plate"] = render(os.path.join(d, "plate.png"))
    lb = box_of(lamp, 80)
    glass = bpy.data.materials["amp2_page_jewel_glass"].node_tree.nodes["Principled BSDF"].inputs["Base Color"]
    if CUT:
        glass.default_value = (*JEWEL_ON, 1)
    bsdf.inputs["Emission Strength"].default_value = LAMP_ON if CUT else 60.0
    times["on"] = render(os.path.join(d, "on.png"), lb, bloom=True, soft=True)
    bsdf.inputs["Emission Strength"].default_value = 0.0
    if CUT:
        glass.default_value = (*JEWEL_OFF, 1)
    head_obj = [o for o in bpy.data.objects if o.name.startswith("head_on")][0]
    lever_layers = job_lever(d, name, head_obj, hd, times) if CUT else None
    rec = dict(file=name + "/plate.png", size=[W, H], head=look, cab=kind, cabTop=round(cab_top_row(c), 1),
               knobs=[dict(name=n, centre=px(k.matrix_world.translation), radius=round(abs(px(k.matrix_world @ Vector((KNOB_R[style], 0, 0)))[0] - px(k.matrix_world.translation)[0]), 1))
                      for n, k in zip(("Gain", "Bass", "Middle", "Treble", "Presence", "Volume"), knobs)],
               knobStyle=style, on=dict(file=name + "/on.png", at=lb[:2], size=[lb[2] - lb[0], lb[3] - lb[1]], centre=px(head_obj.matrix_world @ Vector((LAMP_X, hd["y"], hd["zc"])))),
               jack=px(head_obj.matrix_world @ Vector((JACK_X, hd["y"], hd["zc"]))),
               # (the toggle's nut, its middle: the page turns the amp on and off there, and draws the lever down when it is off)
               switch=px(head_obj.matrix_world @ Vector((SWITCH_X, hd["y"], hd["zc"]))), seconds=times)
    if lever_layers:
        rec["lever"] = lever_layers
    if CUT:                                             # (the cards and small pictures stay as shipped)
        TABLE["plates"][name] = rec
        save_table()
        return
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


def job_lever(d, name, head_obj, hd, times):
    """(CUT) The head's toggle as two layers, a crop round it with its lever up (on) and down (off), the panel and the
    lever's shadow in it, the edge fading into the plate (soft): the page lays the one for the switch's state."""
    lever = [o for o in bpy.data.objects if o.name.split(".")[0] == "lever" and o.type == "MESH"]
    nut = [o for o in bpy.data.objects if o.type == "MESH" and any(p.name.startswith("toggle") for p in parents(o))]
    mid = head_obj.matrix_world @ Vector((SWITCH_X, hd["y"], hd["zc"]))
    zc, row = mid.z, px(mid)[1]
    bu = box_of(lever + nut, 0)                         # (up, and the same mirrored about the nut's row: down)
    bx = [bu[0] - 34, int(min(bu[1], 2 * row - bu[3])) - 30, bu[2] + 40, int(max(bu[3], 2 * row - bu[1])) + 44]
    out = {}
    for pos in ("up", "down"):
        if pos == "down":                               # the lever mirrored about the nut's middle: down
            mirror(lever, zc)
        times["lever_" + pos] = render(os.path.join(d, "lever_%s.png" % pos), bx, soft=True)
        out[pos] = dict(file=name + "/lever_%s.png" % pos, at=bx[:2], size=[bx[2] - bx[0], bx[3] - bx[1]])
    mirror(lever, zc)                                   # (back up, as the plate has it)
    return out


def mirror(objs, zc):
    """The meshes mirrored about the world row zc (the toggle's lever up to down and back)."""
    for o in objs:
        mw, inv = o.matrix_world.copy(), o.matrix_world.inverted()
        for v in o.data.vertices:
            w = mw @ v.co
            w.z = 2 * zc - w.z
            v.co = inv @ w
        flip(o.data)
    bpy.context.view_layer.update()


def probe(d, head_obj, hd, bsdf, glass):
    """(PAGE_PROBE=1) A quick look at the lamp and the toggle alone, no plate: the lamp lit with the lever up (on.png) and
    dark with the lever down (off.png), in a crop round both."""
    lever = [o for o in bpy.data.objects if o.name.split(".")[0] == "lever" and o.type == "MESH"]
    zc = (head_obj.matrix_world @ Vector((SWITCH_X, hd["y"], hd["zc"]))).z
    bx = box_of(tagged("lamp_at") + tagged("toggle"), 40)
    mirror(lever, zc)
    bx2 = box_of(tagged("toggle"), 40)
    mirror(lever, zc)
    bx = [min(bx[0], bx2[0]), min(bx[1], bx2[1]), max(bx[2], bx2[2]), max(bx[3], bx2[3])]
    glass.default_value = (*JEWEL_ON, 1)
    bsdf.inputs["Emission Strength"].default_value = LAMP_ON
    render(os.path.join(d, "probe_on.png"), bx, bloom=True)
    glass.default_value = (*JEWEL_OFF, 1)
    bsdf.inputs["Emission Strength"].default_value = 0.0
    mirror(lever, zc)
    render(os.path.join(d, "probe_off.png"), bx)
    mirror(lever, zc)
    lb = box_of(tagged("jack_fixed") + tagged("lead"), 60)
    jx = px(head_obj.matrix_world @ Vector((JACK_X, hd["y"], hd["zc"])))
    render(os.path.join(d, "probe_lead.png"), [max(0, int(jx[0]) - 260), max(0, int(jx[1]) - 200), int(jx[0]) + 260, min(H, lb[3])])


def flip(me):
    """A mirrored mesh's faces turned the right way out again."""
    import bmesh
    bm = bmesh.new()
    bm.from_mesh(me)
    bmesh.ops.reverse_faces(bm, faces=bm.faces[:])
    bm.to_mesh(me)
    bm.free()
    me.update()


def parents(o):
    while o is not None:
        yield o
        o = o.parent


CAB_POOL = {"1x12": .33, "2x12": .36, "4x10": .62, "4x12": 1.13}   # the wall's warm pool on each cab's plate (the camera now
# sees the wall flat, CAB_WALL; the pool still lights the cab's back edges as it did)


CAB_WALL = tuple(float(v) for v in os.environ.get("CAB_WALL", ".038,.0232,.0138").split(","))   # the wall as the camera sees it
# on the Cab page, linear: flat, the page's ground (503B28) from the top of the plate down to the floor


def flat_wall(colour, contact=.008, dark=.55):
    """The back wall, to the camera, one even colour right down to the floor (the owner: "Rerender the wall"; the lit wall
    darkened toward the floor and the page kept that dark band with the floor), with only a thin soft contact line where it
    meets the boards (contact metres tall, dark at the floor). Everything else (the cab's bounce, reflections) still sees
    the lit wall, so the cab looks as it did."""
    m = bpy.data.materials["page_wall"]
    nt = m.node_tree
    new, link = nt.nodes.new, nt.links.new
    out = nt.nodes["Material Output"]
    lit = out.inputs["Surface"].links[0].from_socket
    em, mix, lp = new("ShaderNodeEmission"), new("ShaderNodeMixShader"), new("ShaderNodeLightPath")
    geo, sep, ramp, mul = new("ShaderNodeNewGeometry"), new("ShaderNodeSeparateXYZ"), new("ShaderNodeMapRange"), new("ShaderNodeMixRGB")
    ramp.interpolation_type = "SMOOTHSTEP"
    ramp.inputs["From Min"].default_value, ramp.inputs["From Max"].default_value = 0.0, contact
    ramp.inputs["To Min"].default_value, ramp.inputs["To Max"].default_value = dark, 1.0
    mul.blend_type, mul.inputs[0].default_value = "MULTIPLY", 1.0
    mul.inputs[1].default_value = (*colour, 1)
    link(geo.outputs["Position"], sep.inputs[0])
    link(sep.outputs["Z"], ramp.inputs["Value"])
    link(ramp.outputs[0], mul.inputs[2])
    link(mul.outputs[0], em.inputs["Color"])
    em.inputs["Strength"].default_value = 1.0
    link(lp.outputs["Is Camera Ray"], mix.inputs[0])
    link(lit, mix.inputs[1])
    link(em.outputs[0], mix.inputs[2])
    link(mix.outputs[0], out.inputs["Surface"])


CAB_W = int(os.environ.get("CAB_W", "4480"))     # the cab plates twice the page's width, the old frame in the middle, so the
# wall and the floor run right across the page (the owner: "make the floor go all the way across")


def job_cab(kind):
    global W, H
    W, H = (2240 if CUT else CAB_W), 1136              # (CUT: the old view alone; the page's ground is beyond it)
    off = (W - 2240) // 2                               # the old 2240 frame's left edge in the wide plate
    clear()
    stage(.22)
    if not CUT:
        flat_wall(CAB_WALL)
    b, S = A.Build(A.Scene(RS)), Shapes(RS)
    c = cab(b, kind)
    finish()
    bpy.context.view_layer.update()
    mid = (0, c["front"], c["h"] * .5)
    fw = max(c["w"] / .58, c["h"] / .84 * 2240 / H)     # (the old frame's width: the wide plate adds to its sides)
    camera((0, -7.0, c["h"] * .5), (0, c["front"], 0), fw * W / 2240, centre=(0, c["h"] * .5 - .03))
    EXPOSURE[0] = 1.0
    lights(mid, max(.9, c["h"] * 1.2), key=1.3, key_at=(-.9, -2.4, 1.1), key_size=.35, pool=float(os.environ.get("CAB_POOL", CAB_POOL[kind])), pool_k=2400)
    wash = 0.0 if CUT else float(os.environ.get("CAB_WASH", "160"))       # a broad soft light over the far boards, so the floor is lit right to the wall,
    if wash:                                             # a long strip, so it is as bright out at the wide plate's ends as beside the cab
        o = area("wash", (0, 1.7, 1.6), (0, 2.45, 0), wash * 5, 3.0, 4500)
        o.data.shape, o.data.size, o.data.size_y = "RECTANGLE", 16.0, 3.0
    side = 0.0 if CUT else float(os.environ.get("CAB_SIDE", "260"))      # and over the wide plate's outer floor, away from the cab, two more, so the boards
    for sx in (-1, 1) if side else ():                   # out there are as bright as beside it (the key falls off toward the ends)
        o = area("side", (sx * 4.5, 1.3, 1.4), (sx * 4.5, 1.3, 0), side, 6.0, 4500)
        o.data.shape, o.data.size, o.data.size_y = "RECTANGLE", 6.0, 3.5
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
    if not CUT:                                         # (CUT: the small pictures stay as shipped)
        times["thumb"] = render(os.path.join(OUT, "thumb_cab_%s.png" % kind))
    scene.camera = keep[0]
    setup_render()
    sx, sy, sz = c["speakers"][-1 if len(c["speakers"]) < 4 else 3]           # the lower right speaker (the only one in a 1x12)
    r = c["r"]
    spots = {"Middle": 0.0, "Halfway": .45, "Edge": .82}
    rec = dict(file=name + "/plate.png", size=[W, H], view=[off, 0, 2240, H], cab=kind, speaker=dict(centre=px((sx, c["front"], sz)), radius=round(px((sx + r, c["front"], sz))[0] - px((sx, c["front"], sz))[0], 1)), mics={}, seconds=times)
    for word, f in spots.items():
        m = mic_stand(S, None, (sx - f * r, c["front"], sz))      # toward the cab's middle, as an engineer would move it
        bpy.context.view_layer.update()
        bx = box_of(tagged("mic"), 14)
        bx = [max(off, bx[0] - 90), max(0, bx[1] - 60), min(off + 2240, bx[2] + 110), H]   # with its shadow, down to the frame's foot (in the old frame)
        times[word] = render(os.path.join(d, "mic_%s.png" % word.lower()), bx, soft=True)
        rec["mics"][word] = dict(file="%s/mic_%s.png" % (name, word.lower()), at=bx[:2], size=[bx[2] - bx[0], bx[3] - bx[1]], dot=px((sx - f * r, c["front"], sz)))
        for o in tagged("mic"):
            bpy.data.objects.remove(o, do_unlink=True)
        for o in [o for o in bpy.data.objects if o.name.startswith("mic")]:
            bpy.data.objects.remove(o, do_unlink=True)
    TABLE["plates"][name] = rec
    save_table()


PEDAL_H = 1476                      # the Pedals plate is the whole page behind the strip: 1120 x 738 points at 2x
# The Boost stands right on the oak (the owner: "put them right on the floor"), seen straight down ("the pedal should be
# straight down not at an angle"), upright and square to the frame. The floor behind the page's strip and chain is made
# soft afterwards (soft_top: "a strip out of focus for the top pieces, not a full dark brown bar"): the same oak, blurred,
# strongly at the very top and less and less down to PEDALS["sharp"], no darkening.
# The frame's width, the oak's brightness, the planks' phase and width, where the pedal's top edge stands in the plate, the
# blur at the top (Gaussian sigma, px) and the row where it has gone, the key and the rims
PEDALS = dict(frame=float(os.environ.get("PEDAL_FRAME", ".43")), light=float(os.environ.get("PEDAL_LIGHT", ".65")), floor_y=float(os.environ.get("PEDAL_FLOOR_Y", ".107")),
              plank=float(os.environ.get("PEDAL_PLANK", "2.2")), top=float(os.environ.get("PEDAL_TOP", "580")),
              blur=float(os.environ.get("PEDAL_BLUR", "22")), sharp=float(os.environ.get("PEDAL_SHARP", "480")),
              key_x=float(os.environ.get("PEDAL_KEY_X", "-.4")), key_y=float(os.environ.get("PEDAL_KEY_Y", "-1.2")), key_z=float(os.environ.get("PEDAL_KEY_Z", "2.6")),
              key_size=float(os.environ.get("PEDAL_KEY_SIZE", "1.4")), key=float(os.environ.get("PEDAL_KEY", "1.6")), rim=float(os.environ.get("PEDAL_RIM", ".15")))


def soft_top(path, sigma, sharp):
    """The plate's top rows blurred, sigma px at row 0 easing (smoothly) to none at row sharp: each row taken from a stack
    of Gaussian blurs of the whole picture at the sigma it wants."""
    import pngio
    im = bpy.data.images.load(path)
    im.colorspace_settings.name = "Non-Color"
    w, h = im.size
    a = np.array(im.pixels[:], np.float32).reshape(h, w, im.channels)[::-1][..., :3] * 255
    bpy.data.images.remove(im)

    def gauss(img, sg):
        if sg < .3:
            return img
        r = int(3 * sg + .5)
        k = np.exp(-.5 * (np.arange(-r, r + 1) / sg) ** 2)
        k /= k.sum()
        out = img
        for axis in (0, 1):
            pad = [(0, 0)] * 3
            pad[axis] = (r, r)
            p = np.pad(out, pad, mode="reflect")
            acc = np.zeros_like(out)
            for i, kv in enumerate(k):
                acc += kv * (p[i:i + out.shape[0]] if axis == 0 else p[:, i:i + out.shape[1]])
            out = acc
        return out

    n = int(sharp) + int(3 * sigma) + 2                   # the rows that matter (a blur reaches 3 sigma below its row)
    part = a[:min(h, n)]
    levels = [0.0, sigma / 8, sigma / 4, sigma / 2, sigma * 3 / 4, sigma]
    stack = [gauss(part, sg) for sg in levels]
    for y in range(min(h, int(sharp))):
        t = 1 - y / sharp
        want = sigma * t * t * (3 - 2 * t)                 # smoothstep: strong at the top, easing to none
        j = max(i for i, l in enumerate(levels) if l <= want)
        if j == len(levels) - 1:
            a[y] = stack[j][y]
        else:
            f = (want - levels[j]) / (levels[j + 1] - levels[j])
            a[y] = stack[j][y] * (1 - f) + stack[j + 1][y] * f
    pngio.write(path, np.clip(a + .5, 0, 255).astype(np.uint8))


def job_pedals():
    global W, H
    W, H = 2240, PEDAL_H
    clear()
    stage(PEDALS["light"])                              # (the oak as bright as the lit boards beside a cab on the Cab page)
    bpy.data.objects["stage_floor"].location.y += PEDALS["floor_y"]     # (the planks' phase: no seam behind the strip and chain, none behind the pedal)
    for n in bpy.data.materials["page_floor"].node_tree.nodes:     # wider planks here than on the Cab page
        if n.type == "MAPPING" and abs(n.inputs["Location"].default_value[0] - .43) < 1e-6:
            n.inputs["Scale"].default_value[1] = 1 / PEDALS["plank"]
    S = Shapes(RS)
    S.chrome = pbr("page_chrome", (.80, .80, .80), rough=.05, metallic=1.0)
    with group("pedal", (0, 0, 0)) as ped:
        p = boost(S)
        knobs = [knob(S, "pageknob%d" % i, (x, y, p["h"]), (0, 0, 0), "boost") for i, (x, y) in enumerate(p["knobs"])]
    bpy.context.view_layer.update()
    aim = Vector((0, 0, p["h"]))
    cam = camera((0, 0, 4.3), (0, 0, 0), PEDALS["frame"])  # straight down, the pedal's knobs toward the top of the frame
    cam.rotation_euler = (0, 0, 0)
    bpy.context.view_layer.update()
    gear = tagged("pedal")
    top = box_of(gear, 0)[1]                             # the pedal's top edge (its jacks) moved to PEDALS["top"] in the plate
    cam.data.shift_y += (PEDALS["top"] - top) / W
    bpy.context.view_layer.update()
    bx = box_of(gear, 0)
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
    if os.path.exists(os.path.join(d, "plate.png")) and times["plate"]:
        soft_top(os.path.join(d, "plate.png"), PEDALS["blur"] * SCALE, PEDALS["sharp"] * SCALE)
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
    TABLE["plates"]["pedals"] = dict(file="pedals/plate.png", size=[W, H], view=[0, 0, W, H], boostLine=min(H - 30, bx[3] + 60), pedal=bx, knobStyle="boost",
                                     knobs=[dict(name=n, centre=px(k.matrix_world.translation), radius=round(abs(px(k.matrix_world @ Vector((KNOB_R["boost"], 0, 0)))[0] - px(k.matrix_world.translation)[0]), 1)) for n, k in zip(("Drive", "Tight"), knobs)],
                                     led=dict(file="pedals/led_on.png", at=lb[:2], size=[lb[2] - lb[0], lb[3] - lb[1]], centre=px(ped.matrix_world @ Vector((p["led"][0], p["led"][1], p["h"])))),
                                     footswitch=dict(down="pedals/footswitch_down.png", at=fb[:2], size=[fb[2] - fb[0], fb[3] - fb[1]], centre=px(ped.matrix_world @ Vector((p["foot"][0], p["foot"][1], p["h"])))),
                                     seconds=times)
    save_table()


# ----------------------------------------------------------------------------- the board's pedals as layers (docs/nam-plan.md 5d, 10)
# Players' own pedals (and the Boost) are drawn by the page from layers rendered once: one enclosure, the Boost's size, in a
# layout of 1 to 4 knobs; the page paints it (colour x the paint's light + its sheen, the name and the knobs' words printed
# into the colour first), lays the metal, the knobs, the light's glow and the pressed footswitch over it, and darkens the
# floor under it by its shadow. One camera straight down with no perspective (orthographic), so one set of layers is right
# in every place along the row. The paint's light and sheen are linear light encoded as sRGB (encode(), BOARD_EXPOSURE), so
# the page's sum in linear light (decode, colour x light + sheen, encode) is what Blender renders for that paint (checked:
# board_truth); the floor, the shadow, the metal, the glow and the knobs keep the Pedals plate's Filmic look.
LAYOUTS = {   # knob centres, the light, the footswitch, the name's middle, metres from the body's middle (y toward the far end)
    1: dict(knobs=[(0, .037)], led=(0, .013), foot=(0, -.035), name=(0, -.010), words=["Level"]),
    2: dict(knobs=[(-.0165, .037), (.0165, .037)], led=(0, .013), foot=(0, -.035), name=(0, -.010), words=["Drive", "Tight"]),
    3: dict(knobs=[(-.0188, .041), (.0188, .041), (0, .019)], led=(0, .044), foot=(0, -.035), name=(0, -.013), words=["Level", "Drive", "Tone"]),
    4: dict(knobs=[(-.0188, .0445), (.0188, .0445), (-.0188, .0145), (.0188, .0145)], led=(0, .0295), foot=(0, -.035), name=(0, -.013), words=["Level", "Drive", "Tone", "Blend"]),
}
BODY = dict(w=.066, d=.118, h=.046)
BOARD_CY = float(os.environ.get("BOARD_CY", ".0321"))     # the camera's middle above the row: the row's middle at plate y ~905
BOARD_EXPOSURE = float(os.environ.get("BOARD_EXPOSURE", "-0.2"))   # the body layers' exposure in the Standard view
BOARD_HEADROOM = 4.0                                       # the paint layers hold linear light / 4: the page multiplies by 4 again
BOARD_PITCH = 440                                          # px between pedals' middles in the row


# The paints a player picks from (albedo as sRGB; Slate is the Boost's). The ink of the print: dark on a paint whose linear
# luminance is over INK_SWITCH, light under it. sheen: how glossy the finish is, x the sheen layer (the red's satin finish
# keeps the white sheen from turning it coral).
PAINTS = [("slate", "Slate", "#3E4A57", 1.0), ("signal-red", "Signal red", "#9E1018", .45), ("orange", "Orange", "#B04815", 1.0),
          ("mustard", "Mustard", "#A8851C", 1.0), ("cream", "Cream", "#B8AD93", 1.0), ("olive", "Olive", "#4C5A29", 1.0),
          ("racing-green", "Racing green", "#1B4434", 1.0), ("teal", "Teal", "#1A6060", 1.0), ("sky-blue", "Sky blue", "#42719A", 1.0),
          ("purple", "Purple", "#4C2F68", 1.0), ("pink", "Pink", "#A5536E", 1.0), ("black", "Black", "#1E1E20", 1.0)]
INK_LIGHT, INK_DARK, INK_SWITCH = "#EDE9E0", "#1E1E1E", .20
LIGHT_COLOURS = [("green", [.35, 1.0, .45]), ("red", [1.0, .25, .15]), ("amber", [1.0, .65, .15]), ("blue", [.35, .6, 1.0])]


def paint_table():
    def lum(h):
        c = [int(h[i:i + 2], 16) / 255 for i in (1, 3, 5)]
        c = [x / 12.92 if x <= .04045 else ((x + .055) / 1.055) ** 2.4 for x in c]
        return .2126 * c[0] + .7152 * c[1] + .0722 * c[2]
    return [dict(id=i, name=n, hex=h, ink=INK_DARK if lum(h) > INK_SWITCH else INK_LIGHT, sheen=k) for i, n, h, k in PAINTS]


def board_box(pb):
    """A body's layers' box round its foot pb: room for its shadow, which falls up the frame and to the right."""
    return [pb[0] - 130, pb[1] - 260, pb[2] + 170, pb[3] + 110]


def player_body(S, n):
    """The enclosure of layout n: the Boost's casting in a white reference paint (base 1.0: a paint of albedo c is then
    exactly c x this), the jacks, the screws, the light, the footswitch. No print: the page prints."""
    w, d, h = BODY["w"], BODY["d"], BODY["h"]
    L = LAYOUTS[n]
    paint = powder("player_paint", (1.0, 1.0, 1.0), bare=(1.0, 1.0, 1.0))
    for nd in paint.node_tree.nodes:                      # no metal in the reference paint: its gloss is then not tinted
        if nd.type == "MAP_RANGE" and abs(nd.inputs["To Min"].default_value - .15) < 1e-6:
            nd.inputs["To Min"].default_value = 0.0
    S.slab("pedal_base", w, d, .0045, S.edge(.0004, .002, h - .011, 1, .0012), paint)
    S.slab("pedal_body", w, d, .0045, S.edge(.0024, h - .0106, h, 5), paint, seg=8, bottom=False)
    for sx in (-1, 1):
        for sy in (-1, 1):
            RS["cyl"](.005, .002, (sx * (w / 2 - .010), sy * (d / 2 - .010), .001), m=S.black, seg=12)
    S.footswitch(L["foot"][0], L["foot"][1], h)
    with group("led_at", (L["led"][0], L["led"][1], h)):
        S.lathe("bezel", [(2.6 * MM, 0.0), (2.6 * MM, 0.0007), (2.2 * MM, 0.0011), (1.9 * MM, 0.0007)], S.chrome, seg=24, top=False)
        S.lathe("led", [(1.95 * MM, 0.0003), (1.9 * MM, 0.0011), (1.4 * MM, 0.0019), (.6 * MM, 0.0022)], pbr("player_led", (.22, .22, .22), rough=.35, spec=.6), seg=20)
    for sx in (-1, 1):
        RS["cyl"](0.0074, 0.0022, (sx * (w / 2 - .016), d / 2 + .0011, h * .5), (radians(-90), 0, 0), S.chrome, seg=6)
        RS["cyl"](0.0056, 0.005, (sx * (w / 2 - .016), d / 2 + .0030, h * .5), (radians(-90), 0, 0), S.chrome, seg=16)
    return dict(w=w, d=d, h=h, paint=paint, **L)


def player_print(S, n, name=None, words=False, ticks=True):
    """What the page prints on a body of layout n, as one mesh: the knobs' scales (ticks), and for the proof the name and
    the knobs' words (the page sets these in its own type)."""
    L = LAYOUTS[n]
    h = BODY["h"]
    S.begin_print(dict(id="player%d" % n, size=(BODY["w"], BODY["d"])))
    ang = lambda t: radians(240 - 300 * t)
    for i, (x, y) in enumerate(L["knobs"]):
        S.of = "scale"
        if ticks:
            for j in range(11):
                a = ang(j / 10)
                S.stroke([(x + .0112 * cos(a), y + .0112 * sin(a)), (x + .0122 * cos(a), y + .0122 * sin(a))], .00028)
        S.of = "pedal"
        if words and n != 2:
            S.text(L["words"][i].upper(), x, y - .0145, 2.3, spaced=1.12)
    if name:
        S.text(name, L["name"][0], L["name"][1], 6.0 if len(name) <= 8 else 5.0, spaced=1.08, widest=56)
    S.end_print("#FFFFFF", h)
    o = [x for x in bpy.data.objects if x.name.startswith("pedal_print")][-1]
    return o


def board_scene(n, where=(0, 0)):
    """The Pedals floor (as the plate's), one body of layout n at where, the camera straight down and orthographic."""
    global W, H
    W, H = 2240, PEDAL_H
    clear()
    stage(PEDALS["light"])
    bpy.data.objects["stage_floor"].location.y += PEDALS["floor_y"]
    for nd in bpy.data.materials["page_floor"].node_tree.nodes:
        if nd.type == "MAPPING" and abs(nd.inputs["Location"].default_value[0] - .43) < 1e-6:
            nd.inputs["Scale"].default_value[1] = 1 / PEDALS["plank"]
    S = Shapes(RS)
    S.chrome = pbr("page_chrome", (.80, .80, .80), rough=.05, metallic=1.0)
    with group("pedal", (where[0], where[1], 0)) as ped:
        p = player_body(S, n)
        knobs = [knob(S, "pageknob%d" % i, (x, y, p["h"]), (0, 0, 0), BOARD_CAP[0]) for i, (x, y) in enumerate(p["knobs"])]
    cam = camera((0, BOARD_CY, 4.3), (0, BOARD_CY, 0), PEDALS["frame"])
    cam.rotation_euler = (0, 0, 0)
    cam.data.type, cam.data.ortho_scale = "ORTHO", PEDALS["frame"]
    bpy.context.view_layer.update()
    EXPOSURE[0] = -.3
    lights(Vector((0, 0, BODY["h"])), .6, key=PEDALS["key"], pool=0.0, rim=PEDALS["rim"], key_at=(PEDALS["key_x"], PEDALS["key_y"], PEDALS["key_z"]), key_size=PEDALS["key_size"])
    setup_render()
    return S, p, ped, knobs


def standard_view(on):
    v = scene.view_settings
    if on:
        v.view_transform, v.look, v.exposure = "Standard", "None", BOARD_EXPOSURE
    else:
        v.view_transform, v.look, v.exposure = "Filmic", "Medium High Contrast", EXPOSURE[0]


def encode(x):
    """Linear to the Standard view's 8-bit sRGB at the body layers' exposure."""
    x = np.clip(x * 2 ** BOARD_EXPOSURE, 0, 1)
    return np.where(x <= .0031308, x * 12.92, 1.055 * np.power(x, 1 / 2.4) - .055)


def load_any(path, linear=False):
    im = bpy.data.images.load(path)
    im.colorspace_settings.name = "Linear" if linear else "Non-Color"
    w, h = im.size
    a = np.array(im.pixels[:], np.float32).reshape(h, w, im.channels)[::-1]
    bpy.data.images.remove(im)
    return a


def paint_passes(d, border):
    """The paint's light (the white reference's diffuse: direct + indirect, times its colour) and its sheen (glossy, both,
    times their colour), with the paint's cover, as linear EXR through the compositor; returned as straight 8-bit layers."""
    vl = bpy.context.view_layer
    vl.use_pass_diffuse_direct = vl.use_pass_diffuse_indirect = vl.use_pass_diffuse_color = True
    vl.use_pass_glossy_direct = vl.use_pass_glossy_indirect = vl.use_pass_glossy_color = True
    scene.use_nodes = True
    nt = scene.node_tree
    for nd in list(nt.nodes):
        if nd.name.startswith("pp_"):
            nt.nodes.remove(nd)
    rl = nt.nodes.get("Render Layers")
    def comb(a, b, c, name):
        add = nt.nodes.new("CompositorNodeMixRGB"); add.name = "pp_add_" + name; add.blend_type = "ADD"; add.inputs[0].default_value = 1
        mul = nt.nodes.new("CompositorNodeMixRGB"); mul.name = "pp_mul_" + name; mul.blend_type = "MULTIPLY"; mul.inputs[0].default_value = 1
        nt.links.new(rl.outputs[a], add.inputs[1]); nt.links.new(rl.outputs[b], add.inputs[2])
        nt.links.new(add.outputs[0], mul.inputs[1]); nt.links.new(rl.outputs[c], mul.inputs[2])
        return mul.outputs[0]
    fo = nt.nodes.new("CompositorNodeOutputFile")
    fo.name, fo.base_path = "pp_out", os.path.join(d, "passes")
    fo.format.file_format, fo.format.color_depth, fo.format.color_mode = "OPEN_EXR", "32", "RGB"
    fo.file_slots.clear()
    for nm in ("light", "sheen", "cover"):
        fo.file_slots.new(nm)
    nt.links.new(comb("DiffDir", "DiffInd", "DiffCol", "l"), fo.inputs["light"])
    nt.links.new(comb("GlossDir", "GlossInd", "GlossCol", "s"), fo.inputs["sheen"])
    nt.links.new(rl.outputs["Alpha"], fo.inputs["cover"])
    render(os.path.join(d, "_combined.png"), border, bloom=True)     # (bloom: the compositor on, so the file output runs)
    for nd in list(nt.nodes):
        if nd.name.startswith("pp_"):
            nt.nodes.remove(nd)
    fr = scene.frame_current
    get = lambda nm: load_any(os.path.join(d, "passes", "%s%04d.exr" % (nm, fr)), linear=True)[..., :3]
    light, sheen, cover = get("light"), get("sheen"), get("cover")[..., 0]
    a = np.clip(cover, 0, 1)
    k = np.where(a > 1e-4, 1 / np.maximum(a, 1e-4), 0)[..., None]
    out = {}
    for nm, v in (("light", light), ("sheen", sheen)):
        g = encode((v * k).mean(-1) / BOARD_HEADROOM)     # (greys: the reference is white; a quarter as bright, so white paint does not clip)
        rgba = np.dstack([g, g, g, a])
        out[nm] = np.clip(rgba * 255 + .5, 0, 255).astype(np.uint8)
    return out


def job_board_floor():
    """The Pedals floor with no pedal on it, straight down, orthographic, the top band soft (as pedals.jpg)."""
    S, p, ped, knobs = board_scene(3)
    for o in tagged("pedal"):
        o.hide_render = True
    d = os.path.join(OUT, "board")
    os.makedirs(d, exist_ok=True)
    t = render(os.path.join(d, "floor.png"))
    if t:
        soft_top(os.path.join(d, "floor.png"), PEDALS["blur"] * SCALE, PEDALS["sharp"] * SCALE)
    TABLE.setdefault("board", {})["floor"] = dict(file="board/floor.png", size=[W, H], view=[0, 0, W, H], row=round(px((0, 0, 0))[1], 1),
                                                   places={str(k): [round(1120 + (i - (k - 1) / 2) * BOARD_PITCH, 1) for i in range(k)] for k in (1, 2, 3, 4)})
    save_table()


def job_board_body(n):
    """The layers of layout n, at the row's middle place, each the same box: shadow (a grey to multiply the floor by), the
    metal (RGBA), the paint's light and sheen (greys with the paint's cover), the scales' print (cover), the light's glow
    (white, to add), the metal with the footswitch pressed (its own box)."""
    import pngio
    n = int(n)
    S, p, ped, knobs = board_scene(n)
    d = os.path.join(OUT, "board", "body%d" % n)
    os.makedirs(d, exist_ok=True)
    body = tagged("pedal")
    pb = box_of(body, 0)
    box = board_box(pb)                                  # with the shadow (it falls up the frame, the key being low in front)
    knob_objs = [o for k in knobs for o in tagged(k.name)]
    paint = [o for o in body if o.active_material and o.active_material.name == "player_paint"]
    rest = [o for o in body if o not in paint and o not in knob_objs]
    floor = [bpy.data.objects["stage_floor"]]
    times = {}
    # the shadow: the floor with the body there, over the floor without it (Filmic, as the floor)
    for o in body:
        o.visible_camera = False
    times["shadow"] = render(os.path.join(d, "_with.png"), box)
    for o in body:
        o.hide_render = True
    render(os.path.join(d, "_without.png"), box)
    for o in body:
        o.hide_render, o.visible_camera = False, True
    if times["shadow"]:
        a, b = load_any(os.path.join(d, "_with.png"))[..., :3], load_any(os.path.join(d, "_without.png"))[..., :3]
        r = np.clip(a.mean(-1) / np.maximum(b.mean(-1), 1e-3), 0, 1)
        hh, ww = r.shape                                 # to 1 at the box's edges over 60 px, so no edge shows on the floor
        e = np.minimum(np.minimum(np.arange(hh), np.arange(hh)[::-1])[:, None], np.minimum(np.arange(ww), np.arange(ww)[::-1])[None, :])
        f = np.clip(e / 60.0, 0, 1)
        f = f * f * (3 - 2 * f)
        r = 1 - (1 - r) * f
        pngio.write(os.path.join(d, "shadow.png"), np.clip(r * 255 + .5, 0, 255).astype(np.uint8))
    # the body's layers: the floor and the knobs not seen (they still light and shade), Standard view, transparent
    for o in floor + knob_objs:
        o.visible_camera = False
    scene.render.film_transparent = True                 # (the metal, glow and pressed layers in the floor's Filmic view, as the
    for o in paint:                                      # old Boost: they are only laid over; the paint's are encoded by encode())
        o.is_holdout = True
    times["metal"] = render(os.path.join(d, "metal.png"), box)
    fs = [o for o in bpy.data.objects if o.name.startswith("pedal_footswitch")][0]
    fb = box_of(tagged("pedal_footswitch") + tagged("footswitch_fixed"), 24)
    fs.location.z -= .0022
    times["pressed"] = render(os.path.join(d, "metal_pressed.png"), fb)
    fs.location.z += .0022
    led = bpy.data.materials["player_led"].node_tree.nodes["Principled BSDF"]
    lb = box_of(tagged("led_at"), 70)
    render(os.path.join(d, "_led_off.png"), lb, bloom=True)
    led.inputs["Emission"].default_value, led.inputs["Emission Strength"].default_value = (1, 1, 1, 1), 3.0
    times["glow"] = render(os.path.join(d, "_led_on.png"), lb, bloom=True)
    led.inputs["Emission Strength"].default_value = 0.0
    if times["glow"]:
        on, off = load_any(os.path.join(d, "_led_on.png")), load_any(os.path.join(d, "_led_off.png"))
        g = np.clip(on[..., :3] * on[..., 3:] - off[..., :3] * off[..., 3:], 0, 1).max(-1)   # white: one grey, added
        pngio.write(os.path.join(d, "glow.png"), np.clip(g * 255 + .5, 0, 255).astype(np.uint8))
    for o in paint:
        o.is_holdout = False
    for o in rest:
        o.is_holdout = True
    lay = paint_passes(d, box)
    for nm, v in lay.items():
        pngio.write(os.path.join(d, nm + ".png"), v)
    for o in rest:
        o.is_holdout = False
    # the scales' print, as a cover (the page fills it with the ink)
    pr = player_print(S, n)
    pr.parent = ped
    for o in bpy.data.objects:
        if o.type in ("MESH", "CURVE") and o is not pr:
            o.hide_render = True
    scene.render.use_compositing = False
    if render(os.path.join(d, "_print.png"), box):
        a = load_any(os.path.join(d, "_print.png"))[..., 3]
        pngio.write(os.path.join(d, "print.png"), np.clip(a * 255 + .5, 0, 255).astype(np.uint8))
    for o in bpy.data.objects:
        o.hide_render = False
    bpy.data.objects.remove(pr, do_unlink=True)
    scene.render.film_transparent = False
    standard_view(False)
    for o in floor + knob_objs:
        o.visible_camera = True
    c = lambda xy: px(ped.matrix_world @ Vector((xy[0], xy[1], p["h"])))
    TABLE.setdefault("board", {})["body%d" % n] = dict(
        at=box[:2], size=[box[2] - box[0], box[3] - box[1]], foot=pb,
        layers=dict(shadow="board/body%d/shadow.png" % n, metal="board/body%d/metal.png" % n, light="board/body%d/light.png" % n,
                    sheen="board/body%d/sheen.png" % n, print="board/body%d/print.png" % n, glow="board/body%d/glow.png" % n),
        knobs=[dict(name=wd, centre=c(xy), radius=round(abs(px(ped.matrix_world @ Vector((xy[0] + KNOB_R["boost"], xy[1], p["h"])))[0] - c(xy)[0]), 1))
               for wd, xy in zip(p["words"], p["knobs"])],
        led=dict(at=lb[:2], size=[lb[2] - lb[0], lb[3] - lb[1]], centre=c(p["led"])),
        footswitch=dict(down="board/body%d/metal_pressed.png" % n, at=fb[:2], size=[fb[2] - fb[0], fb[3] - fb[1]], centre=c(p["foot"])),
        name=dict(centre=c(p["name"]), width=round(56 * MM * W / PEDALS["frame"], 1)),
        exposure=BOARD_EXPOSURE, headroom=BOARD_HEADROOM, seconds=times)
    save_table()


def job_board_truth(n, hexc):
    """For the proof's check: the body of layout n actually painted hexc (no print), Standard view, as the body layers."""
    n = int(n)
    S, p, ped, knobs = board_scene(n)
    d = os.path.join(OUT, "board", "body%d" % n)
    pb = box_of(tagged("pedal"), 0)
    box = board_box(pb)
    pnt = bpy.data.materials["player_paint"]
    for nd in pnt.node_tree.nodes:
        if nd.type == "MIX_RGB":
            nd.inputs[1].default_value = nd.inputs[2].default_value = (*lin("#" + hexc), 1)
    for o in [bpy.data.objects["stage_floor"]] + [o for k in knobs for o in tagged(k.name)]:
        o.visible_camera = False
    scene.render.film_transparent = True
    standard_view(True)
    render(os.path.join(d, "truth_%s.png" % hexc), box)


def job_board_print(n, name, tag):
    """For the proof only: a pedal's name and knobs' words as a cover, in the layout's box (the page sets these itself)."""
    import pngio
    n = int(n)
    S, p, ped, knobs = board_scene(n)
    d = os.path.join(OUT, "board", "body%d" % n)
    os.makedirs(d, exist_ok=True)
    pb = box_of(tagged("pedal"), 0)
    box = board_box(pb)
    pr = player_print(S, n, name=name.replace("_", " "), words=True, ticks=False)
    pr.parent = ped
    for o in bpy.data.objects:
        if o.type in ("MESH", "CURVE") and o is not pr:
            o.hide_render = True
    scene.render.film_transparent = True
    standard_view(True)
    if render(os.path.join(d, "_name.png"), box):
        a = load_any(os.path.join(d, "_name.png"))[..., 3]
        pngio.write(os.path.join(d, "name_%s.png" % tag), np.clip(a * 255 + .5, 0, 255).astype(np.uint8))





def job_knobs(style):
    """101 frames of one knob, 0 to 10, from the page's camera in the page's light, on a transparent ground; the plate's
    panel and everything else as holdouts, so the cap's own reflections and the light on it are as in the plate."""
    if style.startswith("board"):                         # the board's knob strips (black, cream, metal caps), straight down
        BOARD_CAP[0] = style
        board_scene(3)
    elif style == "boost":
        job_pedals_scene()
    else:
        job_amp_scene("bright" if style == "cream" else "plain")
    k = [o for o in bpy.data.objects if o.name.startswith("pageknob0" if style == "boost" or style.startswith("board") else "pageknob2") and o.type == "EMPTY" and not o.name.endswith("_at") and "_at" not in o.name][0]
    mine = set(tagged(k.name))
    for o in mine:
        o.visible_camera = o.visible_glossy = True
    for o in bpy.data.objects:
        if o.type in ("MESH", "CURVE") and o not in mine:
            o.is_holdout = True
    scene.render.film_transparent = True
    bx = box_of(list(mine), 8)
    c = px(k.matrix_world.translation)
    half = 56                                           # 112 x 112 frames, round the knob's foot
    bx = [int(c[0]) - half, int(c[1]) - half, int(c[0]) + half, int(c[1]) + half]
    if style == "boost" or style.startswith("board"):    # a square round the knob as seen
        seen = box_of(list(mine), 6)                     # its foot: a square round the knob as seen
        half = (max(seen[2] - seen[0], seen[3] - seen[1]) + 1) // 2
        mx, my = (seen[0] + seen[2]) // 2, (seen[1] + seen[3]) // 2
        bx = [mx - half, my - half, mx + half, my + half]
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

    def jpeg(a, name, quality=85):
        """Blender's own JPEG writer (libjpeg, quality 85, chroma at half size): about 40 % smaller than sips at the same
        number. The view transform is set to Standard so the picture's bytes go out as they are."""
        pngio.write(tmp, a[..., :3])
        scene.view_settings.view_transform, scene.view_settings.look, scene.view_settings.exposure = "Standard", "None", 0.0
        st = scene.render.image_settings
        st.file_format, st.color_mode, st.quality = "JPEG", "RGB", quality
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

    out = {"note": "Design/07-built-in-amp.md A16. Positions in plate pixels (each plate's 'size'; x right, y down); an amp plate's 'cabTop' is "
                   "the row of the cab's top edge, the same in all of them. Layers with 'at' are laid on "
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
    if "board" in TABLE:
        out["board"] = pack_board(load, jpeg, png)
    for f in sorted(os.listdir(OUT)):
        if f.startswith("thumb_") and f.endswith(".png"):
            a, key = load(f), f[6:-4]
            out["small"][key] = dict(row=jpeg(pool(a, 4), key + "_112x80.jpg"), list=jpeg(pool(a[10:310, 4:444], 5), key + "_88x60.jpg"))
    if os.path.exists(os.path.join(OUT, "room_shared.png")):   # (art/amp_page_bg.py: the amp plates' one room) its top rows,
        a = load("room_shared.png")                             # drawn above a room plate instead of stretching the plate's own
        out["roomTop"] = dict(file=jpeg(a[:60, :2240], "room_top.jpg", 90), size=[2240, 60])   # (the bass head's handle is in those)
    os.remove(tmp)
    json.dump(out, open(os.path.join(ship, "page.json"), "w"), indent=1)
    total = sum(os.path.getsize(os.path.join(ship, f)) for f in os.listdir(ship))
    print("PACKED %d files, %.2f MB" % (len(os.listdir(ship)), total / 1e6), flush=True)


def pack_board(load, jpeg, png):
    """The board's files: the floor (JPEG); one shadow for every layout (the same casting); for each layout one RGBA picture
    of the paint (R the paint's light, G its sheen, B the scales' print, A the paint's cover) and its metal (RGBA), each cut
    to what is not empty; one pressed footswitch and one glow if every layout's are the same (they are: same parts)."""
    import pngio
    B = TABLE["board"]
    out = {"note": "Pixels in the floor's own (2240 x 1476, x right, y down). A layer's 'at' is where its top left goes for a "
                   "pedal in the row's middle place (x 1120); for another place add (place - 1120) to every x. Draw every "
                   "pedal's shadow before any body. See art/amp_page.py pack_board and the compositing rules.",
           "paints": paint_table(), "ink_switch": INK_SWITCH, "lights": {k: v for k, v in LIGHT_COLOURS},
           "boost": dict(layout=2, paint="slate", name="Boost", words=False, light="green")}
    F = B["floor"]
    out["floor"] = dict(file=jpeg(load(F["file"]), "board_floor.jpg"), size=F["size"], row=F["row"], places=F["places"], pitch=BOARD_PITCH)

    def cut(a, keep, at):
        ys, xs = np.nonzero(keep)
        y0, y1, x0, x1 = ys.min(), ys.max() + 1, xs.min(), xs.max() + 1
        return a[y0:y1, x0:x1], [int(at[0] + x0), int(at[1] + y0)], [int(x1 - x0), int(y1 - y0)]

    lays = sorted(k for k in B if k.startswith("body"))
    def same(nm, ch):
        arr = [load(B[k]["layers"][nm] if nm in B[k]["layers"] else B[k]["footswitch"]["down"])[..., ch] for k in lays]
        return all(x.shape == arr[0].shape and np.abs(x.astype(int) - arr[0].astype(int)).max() <= 3 for x in arr), arr
    sh = load(B["body3"]["layers"]["shadow"])[..., 0]
    a, at, size = cut(sh, sh < 255, B["body3"]["at"])
    out["shadow"] = dict(file=png(a, "board_shadow.png"), at=at, size=size, use="multiply the floor by it (255 = no change)")
    ok_fs, fs = same("down", slice(0, 4))
    ok_gl, gl = same("glow", 0)
    print("BOARD shared pressed footswitch:", ok_fs, " shared glow:", ok_gl, flush=True)
    if ok_fs:
        out["footswitch_down"] = png(fs[0], "board_footswitch_down.png")
    if ok_gl:
        a, at, size = cut(gl[0], gl[0] > 0, B["body3"]["led"]["at"])
        out["glow"] = dict(file=png(a, "board_glow.png"), offset=[at[0] - B["body3"]["led"]["at"][0], at[1] - B["body3"]["led"]["at"][1]], size=size)
    out["layouts"] = {}
    for k in lays:
        n = k[4:]
        L = B[k]
        light, sheen, prnt, metal = (load(L["layers"][nm]) for nm in ("light", "sheen", "print", "metal"))
        cover = light[..., 3]
        pr = prnt[..., 0] if prnt.ndim == 3 else prnt
        lost = int(((pr > 0) & (cover == 0)).sum())
        rgba = np.dstack([light[..., 0], sheen[..., 0], np.where(cover > 0, pr, 0), cover])
        a, at, size = cut(rgba, cover > 0, L["at"])
        body = dict(file=png(a, "board_body%s.png" % n), at=at, size=size, channels="R paint light, G paint sheen, B print cover, A paint cover")
        m, mat, msize = cut(metal, metal[..., 3] > 0, L["at"])
        rec = dict(paint=body, metal=dict(file=png(m, "board_body%s_metal.png" % n), at=mat, size=msize), foot=L["foot"],
                   knobs=L["knobs"], led=dict(centre=L["led"]["centre"], glow_at=L["led"]["at"]),
                   footswitch=dict(centre=L["footswitch"]["centre"], at=L["footswitch"]["at"], size=L["footswitch"]["size"]),
                   name=L["name"], words=LAYOUTS[int(n)]["words"], exposure=L["exposure"], headroom=L["headroom"])
        if not ok_fs:
            rec["footswitch"]["down"] = png(fs[lays.index(k)], "board_body%s_footswitch_down.png" % n)
        if not ok_gl:
            a, gat, gsize = cut(gl[lays.index(k)], gl[lays.index(k)] > 0, L["led"]["at"])
            rec["led"]["glow"] = dict(file=png(a, "board_body%s_glow.png" % n), at=gat, size=gsize)
        out["layouts"][n] = rec
        print("BOARD layout %s: paint %s at %s, metal %s at %s, print pixels outside the paint: %d" % (n, size, at, msize, mat, lost), flush=True)
    return out


started = time.time()
for j in JOBS:
    name, *args = j.split(":")
    {"amp": job_amp, "cab": job_cab, "pedals": job_pedals, "knobs": job_knobs, "preview": job_preview, "pack": job_pack,
     "board_floor": job_board_floor, "board_body": job_board_body, "board_print": job_board_print,
     "board_truth": job_board_truth}[name](*args)
print("DONE in %.1f s" % (time.time() - started))

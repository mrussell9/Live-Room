"""Plugin pedalboards and the room's leads (Stage look test, 2026-12-09): each amp plugin's own pedals, on the floor in
front of its player, and every lead in the room laid as one checked chain.

    import pedals; pedals.install(RS)      # after amps.install(RS, tex)
    RS["pedalboard"](plugin)               # the board for "toneking", "nolly" or "darkglass:<b7k|vdu>" at the origin
    pos, yaw = pedals.board_pose(stand_spot, opts)                       # where a place's board lies
    pedals.place_board(RS, plugin, pos, yaw, amp=amp_obj, guitar=jack, stand=stand_spot)   # board and its chain
    pedals.lead(RS, name, jack_a, jack_b, via)                            # any other lead, jack to jack
    pedals.check_places(...), pedals.check_cables(...), pedals.check_rugs_built(...)   # fail loudly before rendering

The pedals are those docs/plugin-pedals.md lists for each plugin, in signal order left to right: the pedals before
the amp (for Darkglass, ending with its preamp pedal, black face for b7k, silver for vdu), then a gap and the pedals the
plugin puts after the amp (on by default; LIVEROOM_POST_FX=0 drops them). A black aluminium deck carries them. Their
jacks are on their backs (input left, output right). The chain: the instrument's output jack -> the first pedal's input,
short right-angle patch leads pedal to pedal in order -> the last pedal's output -> the amp's input jack (a combo's or a
head's front panel, a bass cab's side plate). Each lead is one tube through the points it is given, lying on the floor
(or a rug, riser or deck) between its ends and rising only to its plugs; jacks are marked by empties ("jack:<kind>",
+Z out of the socket) so the checks can find both ends of every lead.

Each plugin has its family look: Nolly brushed one-colour tops over a dark base with black skirted knobs and a chrome
footswitch, the lamp above it; Tone King a pale brushed-aluminium plate set into a coloured body with cream
chicken-head knobs, each in a thin scale ring of the pedal's colour, the lamp to the footswitch's right (and a wah in
a brushed silver frame first); Darkglass matte pastel bodies with black round knobs and a large dark footswitch, the
lamp to its left (docs/plugin-pedals.md 3, 4, 8). Every lamp is drawn dark, alike: the stills cannot tell which pedals
are on (the live room lights them from the switches). Plugin pictures were reference for type, colour, counts and
layout only; no name, logo or line art is drawn, faces are plain.
Imports bpy: a build tool in art/, never part of the app.
"""
import bpy, math, os
from math import radians
from mathutils import Vector, Matrix


def lin(hexstr):
    """An sRGB hex colour as linear RGB."""
    c = [int(hexstr[i:i + 2], 16) / 255 for i in (1, 3, 5)]
    return tuple(v / 12.92 if v <= 0.04045 else ((v + 0.055) / 1.055) ** 2.4 for v in c)


STD, DOUBLE = (0.066, 0.122), (0.145, 0.12)
# knob layouts: "2" two at the top; "2+1" two at the top, one centred below; "2x2"; "6" one each side of a read-out
# and four in a row below; "3+2" three at the top, two at the outer edges below; "4+4" two rows of four
BOARDS = {
    "nolly": dict(style="nolly", lamp=lin("#8A5CC8"), pre=[
        dict(top=lin("#D0CFCB"), size=STD, knobs="2", switches=1, toggles=[(0, -0.002)]),            # compressor
        dict(top=lin("#5F9C8E"), size=STD, knobs="2+1", switches=1, toggles=[(0, 0.036)]),          # overdrive
        dict(top=lin("#9170A0"), size=STD, knobs="2x2", switches=1, toggles=[(0, 0.018)], readout=True),   # delay
        dict(top=lin("#D07750"), size=STD, knobs="2x2", switches=1),                                  # overdrive 2
    ], post=[
        dict(top=lin("#7C9397"), size=(0.15, 0.12), knobs="6", switches=2, toggles=[(-0.012, 0.052), (0.012, 0.052)], readout=True),  # delay
        dict(top=lin("#A76D78"), size=STD, knobs="2x2", switches=1),                                  # reverb
    ]),
    "toneking": dict(style="toneking", lamp=(0.72, 0.84, 1.0), wah=True, pre=[
        dict(rim=lin("#868377"), body=lin("#45433B"), size=STD, knobs="2+1", switches=1, toggles=[(0, 0.036)]),   # compressor
        dict(rim=lin("#478B8A"), body=lin("#1D4B4A"), size=STD, knobs="2x2", switches=1),            # overdrive
        dict(rim=lin("#8A503C"), body=lin("#472219"), size=STD, knobs="2x2", switches=1),            # overdrive 2
    ], post=[
        dict(rim=lin("#7C8C91"), body=lin("#404A4F"), size=STD, knobs="2+1", switches=1),            # chorus
        dict(rim=lin("#99652D"), body=lin("#523018"), size=(0.145, 0.12), knobs="6", switches=2, toggles=[(-0.012, 0.052), (0.012, 0.052)],
             readout=lin("#626A5E")),                                                                 # delay
        dict(rim=lin("#727170"), body=lin("#393837"), size=(0.085, 0.122), knobs="3+2", switches=1),   # reverb
    ]),
    "darkglass": dict(style="darkglass", lamp=(0.7, 0.8, 1.0), pre=[
        dict(top=lin("#A8BC98"), base=lin("#2D3823"), size=STD, knobs="2+1", switches=1),            # compressor
        dict(top=lin("#B8A6BA"), base=lin("#524254"), size=STD, knobs="2x2", switches=1),            # auto-wah
        dict(top=lin("#C2AB8E"), base=lin("#5F4B32"), size=STD, knobs="2+1", switches=1),            # octaver
        dict(top=lin("#A6797A"), base=lin("#2D1716"), size=STD, knobs="2x2", switches=1),            # fuzz
        dict(preamp=True, size=(0.15, 0.12), knobs="4+4", switches=2),                                # the preamp pedal
    ], post=[
        dict(top=lin("#AAB8C2"), base=lin("#37434C"), size=STD, knobs="2+1", switches=1, toggles=[(0, 0.036)]),   # chorus
        dict(top=lin("#AB8488"), base=lin("#4B2F32"), size=DOUBLE, knobs="6", switches=2, toggles=[(-0.012, 0.052), (0.012, 0.052)],
             readout=lin("#788793")),                                                                 # delay
    ]),
}
POST_FX = os.environ.get("LIVEROOM_POST_FX", "1") != "0"


def knob_spots(layout, w, d):
    """Knob centres (x, y) on a pedal's top, +y toward its far (knob) end."""
    t, m = d / 2 - 0.022, d / 2 - 0.048
    if layout == "2":
        return [(-w * 0.22, t), (w * 0.22, t)]
    if layout == "2+1":
        return [(-w * 0.22, t), (w * 0.22, t), (0, m)]
    if layout == "2x2":
        return [(-w * 0.22, t), (w * 0.22, t), (-w * 0.22, m), (w * 0.22, m)]
    if layout == "6":
        return [(-w * 0.36, t), (w * 0.36, t)] + [((i - 1.5) * w * 0.22, m) for i in range(4)]
    if layout == "3+2":
        return [(-w * 0.3, t), (0, t), (w * 0.3, t), (-w * 0.3, m), (w * 0.3, m)]
    if layout == "4+4":
        return [((i - 1.5) * w * 0.22, t) for i in range(4)] + [((i - 1.5) * w * 0.22, m - 0.008) for i in range(4)]
    raise ValueError(layout)


def install(RS):
    box, cyl, tube, sphere, torus, group, pbr, cable = (RS[k] for k in ("box", "cyl", "tube", "sphere", "torus", "group", "pbr", "cable"))
    chrome, rubber, brushed = RS["amp_chrome"](), RS["mat_rubber"](), RS["amp_brushed"]
    line = pbr("knob_line", (0.85, 0.85, 0.82), rough=0.4)
    jack_marker = lambda kind, loc, rot: marker(RS, kind, loc, rot)

    def mat_key(prefix, c):
        return "%s_%.3f_%.3f_%.3f" % (prefix, *c)

    def skirted(x, y, z, turn, m):                 # Nolly: black skirted knob, a pointer dot
        with group("pedal_knob", (x, y, z), (0, 0, turn)):
            cyl(0.0095, 0.003, (0, 0, 0.0015), m=m, seg=32, bev=0.0008)
            cyl(0.0068, 0.011, (0, 0, 0.0085), m=m, r2=0.006, seg=24, bev=0.001)
            sphere(0.0011, (0, 0.0045, 0.0141), line)

    def round_black(x, y, z, turn, m, r=0.0078):  # Darkglass: black round knob, a white line
        with group("pedal_knob", (x, y, z), (0, 0, turn)):
            cyl(r, 0.012, (0, 0, 0.006), m=m, r2=r * 0.92, seg=28, bev=0.0012)
            box((0.0012, r * 0.8, 0.0006), (0, r * 0.45, 0.0121), m=line)

    def chicken(x, y, z, turn, m):                 # Tone King: chicken-head pointer knob
        with group("pedal_knob", (x, y, z), (0, 0, turn)):
            cyl(0.0085, 0.003, (0, 0, 0.0015), m=m, seg=28, bev=0.0008)
            cyl(0.0055, 0.008, (0, 0, 0.007), m=m, r2=0.005, seg=20, bev=0.001)
            box((0.0045, 0.019, 0.006), (0, 0.003, 0.012), m=m, bev=0.0018)
            box((0.0008, 0.008, 0.0005), (0, 0.008, 0.0152), m=pbr("knob_line_dark", (0.05, 0.05, 0.05), rough=0.5))

    def footswitch(x, y, z, dark=False):
        with group("pedal_footswitch", (x, y, z)):      # its own node (the live room presses it), pivot on its axis
            cyl(0.0105, 0.003, (0, 0, 0.0015), m=chrome, seg=6, bev=0.0005)
            if dark:                                   # Darkglass: a large dark round cap
                cyl(0.0115, 0.009, (0, 0, 0.0075), m=pbr("fs_dark", (0.02, 0.02, 0.022), rough=0.35), seg=32, bev=0.002)
            else:
                cyl(0.0072, 0.008, (0, 0, 0.007), m=chrome, seg=24, bev=0.0014)
                cyl(0.0052, 0.004, (0, 0, 0.012), m=chrome, seg=24, bev=0.0012)

    def lamp(x, y, z, c):
        """A pilot lamp, drawn dark: whether the pedal is on is not known to the app yet."""
        with group("pedal_lamp", (x, y, z)):
            torus(0.0038, 0.0009, (0, 0, 0.0005), m=chrome, seg=20, rseg=6)
            sphere(0.0027, (0, 0, 0.0008), pbr(mat_key("lamp_off", c), tuple(v * 0.12 for v in c), rough=0.06, spec=0.8), (1, 1, 0.6))

    def toggle(x, y, z):
        with group("pedal_toggle", (x, y, z)):          # its own node, the lever's pivot at its base
            cyl(0.0042, 0.002, (0, 0, 0.001), m=chrome, seg=6)
            tube((0, 0, 0.002), (0, 0.003, 0.011), 0.0013, chrome, seg=8)
            sphere(0.0018, (0, 0.003, 0.011), chrome)

    def readout(x, y, z, w, c):
        box((w, 0.014, 0.0012), (x, y, z + 0.0006), m=pbr(mat_key("readout", c), c, rough=0.15, spec=0.6), bev=0.0004)

    def back_jack(x, y, z, kind):
        """A jack on a back face at y (facing +Y): a hex nut and a sleeve. Returns the jack's marker (its +Z outward)."""
        cyl(0.0078, 0.0025, (x, y + 0.00125, z), (radians(-90), 0, 0), chrome, seg=6)
        cyl(0.0058, 0.005, (x, y + 0.0035, z), (radians(-90), 0, 0), chrome, seg=16)
        return jack_marker("pedal_" + kind, (x, y + 0.006, z), (radians(-90), 0, 0))

    def pedal(style, sp, i, lamp_c, preamp_kind=None):
        """One pedal at the origin, its footswitch end toward -Y. Returns (w, d, h)."""
        w, d = sp["size"]
        h = 0.052 if sp.get("preamp") else 0.048
        if style == "nolly":                       # dark base, brushed one-colour top
            base = pbr("nolly_base", (0.02, 0.02, 0.022), rough=0.45, metallic=0.5)
            box((w, d, h * 0.35), (0, 0, h * 0.175 + 0.002), m=base, bev=0.003)
            box((w, d, h * 0.65), (0, 0, h * 0.35 + h * 0.325 + 0.002), m=brushed(mat_key("nolly_top", sp["top"]), sp["top"], 0.32), bev=0.004)
            km = pbr("pedal_knob_black", (0.015, 0.015, 0.016), rough=0.32)
            knob = lambda x, y, z, t: skirted(x, y, z, t, km)
        elif style == "toneking":                  # coloured body and rim, a pale brushed plate set into the top
            box((w, d, h), (0, 0, h / 2 + 0.002), m=pbr(mat_key("tk_body", sp["body"]), sp["body"], rough=0.4, metallic=0.4, clearcoat=0.3), bev=0.004)
            box((w - 0.002, d - 0.002, 0.003), (0, 0, h + 0.0015), m=pbr(mat_key("tk_rim", sp["rim"]), sp["rim"], rough=0.35, metallic=0.5), bev=0.0015)
            box((w - 0.009, d - 0.009, 0.0012), (0, 0, h + 0.003), m=brushed("tk_pedal_plate", lin("#C1C1C1"), 0.26))
            h += 0.0035
            km = pbr("tk_knob", (0.72, 0.68, 0.52), rough=0.3, clearcoat=0.3)   # every knob cream (plugin-pedals 3, 8)
            ring = pbr(mat_key("tk_ring", sp["rim"]), sp["rim"], rough=0.4, metallic=0.3)

            def knob(x, y, z, t):                  # the knob turns; its thin scale ring in the pedal's colour stays
                torus(0.0122, 0.0006, (x, y, z + 0.0002), m=ring, seg=40, rseg=6)
                chicken(x, y, z, t, km)
        else:                                      # Darkglass: matte pastel over a darker base; the preamp brushed silver
            km = pbr("dg_knob_black", (0.012, 0.012, 0.013), rough=0.3, spec=0.6)
            if sp.get("preamp"):
                box((w, d, h), (0, 0, h / 2 + 0.002), m=brushed("dg_pre_body", lin("#777475"), 0.25), bev=0.005)
                face = (pbr("dg_pre_face_black", lin("#484648"), rough=0.4, metallic=0.4) if preamp_kind == "b7k"
                        else brushed("dg_pre_face_silver", lin("#B9B6B8"), 0.26))
                box((w - 0.008, d - 0.008, 0.0015), (0, 0, h + 0.00275), m=face, bev=0.0006)
                h += 0.0025
            else:
                box((w, d, h * 0.25), (0, 0, h * 0.125 + 0.002), m=pbr(mat_key("dg_base", sp["base"]), sp["base"], rough=0.6), bev=0.003)
                box((w, d, h * 0.75), (0, 0, h * 0.25 + h * 0.375 + 0.002), m=pbr(mat_key("dg_top", sp["top"]), sp["top"], rough=0.62, spec=0.35), bev=0.006)
            knob = lambda x, y, z, t: round_black(x, y, z, t, km)
        top = h + 0.002
        for k, (x, y) in enumerate(knob_spots(sp["knobs"], w, d)):
            knob(x, y, top, radians(-130 + (k * 97 + i * 53) % 260))
        for tx, ty in sp.get("toggles", []):
            toggle(tx, ty if ty < d / 2 - 0.01 else d / 2 - 0.012, top)
        if sp.get("preamp"):
            for sx in (-1, 1):
                for tx in (0.022, 0.042):
                    toggle(sx * tx, d / 2 - 0.036, top)
        if sp.get("readout"):
            rc = sp["readout"] if isinstance(sp["readout"], tuple) else (0.02, 0.025, 0.03)
            readout(0, d / 2 - 0.02, top, min(0.05, w * 0.4), rc)
        ns = sp["switches"]
        for k in range(ns):
            fx = 0.0 if ns == 1 else (-1 if k == 0 else 1) * w * 0.3
            footswitch(fx, -d / 2 + 0.024, top, dark=(style == "darkglass"))
            if style == "darkglass":
                lamp(fx - 0.018 if ns == 1 else fx, -d / 2 + 0.024 if ns == 1 else -d / 2 + 0.046, top, lamp_c)
            elif style == "nolly":
                lamp(fx, -d / 2 + 0.05 if ns == 1 else -d / 2 + 0.048, top, lamp_c)
            else:                                  # Tone King: to the footswitch's right; on the delay, its inner side
                lamp(fx + 0.016 if ns == 1 else fx - (-1 if k == 0 else 1) * 0.016, -d / 2 + 0.024, top, lamp_c)
        jacks = [back_jack(sx * (w / 2 - 0.014), d / 2, h * 0.5, nm) for sx, nm in ((-1, "in"), (1, "out"))]   # top-mounted: on the back face
        return w, d, h, jacks

    def wah(i):
        """Tone King's wah: a black treadle on a pivot in a brushed silver frame, a dark rubber tread, a little wider at the toe."""
        w, d = 0.1, 0.25
        body = pbr("wah_body", (0.012, 0.012, 0.013), rough=0.4, metallic=0.4)
        box((w, d, 0.045), (0, 0, 0.0245), m=brushed("wah_frame", lin("#C1C1C1"), 0.26), bev=0.006)   # a brushed silver frame
        with group("treadle", (0, 0, 0.055), (radians(-6), 0, 0)):
            box((w - 0.004, d - 0.02, 0.012), (0, 0, 0.0), m=body, bev=0.004)
            box((w - 0.016, d - 0.05, 0.003), (0, 0.005, 0.007), m=pbr("wah_tread", lin("#4B4B4B"), rough=0.85), bev=0.001)
        for sx in (-1, 1):
            cyl(0.006, 0.006, (sx * (w / 2 + 0.002), 0, 0.05), (0, radians(90), 0), chrome, seg=16)
        return [back_jack(sx * 0.03, d / 2, 0.026, nm) for sx, nm in ((-1, "in"), (1, "out"))]
        return w, d, 0.06

    def board(plugin):
        """The board for a plugin at the origin, footswitches toward -Y, jacks on the pedals' backs (+Y). Returns the
        jack markers in signal order: [(in, out) for each pedal], the wah first, the after-amp pedals last."""
        kind = plugin.split(":")[1] if ":" in plugin else None
        spec = BOARDS[plugin.split(":")[0]]
        style, lamp_c = spec["style"], spec["lamp"]
        groups = [("pre", spec["pre"])] + ([("post", spec["post"])] if POST_FX else [])
        bw, bd, total = board_size(plugin)
        deck = RS["amp_black_metal"]()
        chain = []
        with group("pedalboard_" + plugin.replace(":", "_"), (0, 0, 0)):
            box((bw, bd, 0.012), (0, 0, 0.034), (radians(-7), 0, 0), deck, bev=0.003, name="deck")
            for sx in (-1, 1):
                box((0.012, bd, 0.05), (sx * bw / 2, 0, 0.025), m=deck, bev=0.002, name="deck_side")
            for cy in (-bd / 2 + 0.03, bd / 2 - 0.03):
                for sx in (-1, 1):
                    cyl(0.01, 0.008, (sx * (bw / 2 - 0.03), cy, 0.004), m=rubber, seg=16)
            x = -total / 2
            k = 0
            for gname, peds in groups:
                with group("pedals_" + gname, (0, 0, 0)):          # its own group: the after-amp pedals can go
                    if gname == "pre" and spec.get("wah"):
                        with group("wah", (x + 0.05, 0.0, 0.042), (radians(-7), 0, 0)):
                            chain.append(tuple(wah(k)))
                        x += 0.1 + GAP
                    for sp in peds:
                        w = sp["size"][0]
                        yoff = -0.01 - (0.12 - sp["size"][1]) / 2
                        with group("pedal", (x + w / 2, yoff, 0.042), (radians(-7), 0, 0)):
                            chain.append(tuple(pedal(style, sp, k, lamp_c, kind)[3]))
                        x += w + GAP
                        k += 1
                x += GROUP_GAP - GAP
        return chain

    RS["pedalboard"] = board


GAP, GROUP_GAP = 0.014, 0.05


def board_size(plugin):
    """(deck width, deck depth, width of the pedals) for a plugin's board."""
    spec = BOARDS[plugin.split(":")[0]]
    widths = [(0.1 + GAP if spec.get("wah") else 0) + sum(sp["size"][0] for sp in spec["pre"]) + GAP * (len(spec["pre"]) - 1)]
    if POST_FX:
        widths.append(sum(sp["size"][0] for sp in spec["post"]) + GAP * (len(spec["post"]) - 1))
    total = sum(widths) + GROUP_GAP * (len(widths) - 1)
    return total + 0.06, (0.3 if spec.get("wah") else 0.2), total


def marker(RS, kind, loc, rot=(0, 0, 0)):
    """A jack's marker: an empty at the socket's mouth, its +Z pointing out of the socket. Leads start and end at
    these, and check_cables() finds them by name ("jack:<kind>")."""
    o = bpy.data.objects.new("jack:" + kind, None)
    o.empty_display_size = 0.01
    RS["place"](o, loc, rot)
    return o


def jack_of(o):
    """A jack's world position and outward direction: a marker ("jack:...") or an amp's "amp_input" cylinder."""
    M = o.matrix_world
    return M.translation.copy(), (M.to_3x3() @ Vector((0, 0, 1))).normalized()


# ----------------------------------------------------------------------------- the ground and lead paths
GROUND = ("floor", "riser", "rug.", "deck", "lead", "patch")


def ground(x, y, r=0.0035, leads=True):
    """The height a lead of radius r lies at, at (x, y): on the floor, a riser, a rug, a board's deck, or over another
    lead already laid (leads=False: not over leads). Everything else is looked through."""
    dg = bpy.context.evaluated_depsgraph_get()
    sc = bpy.context.scene
    z = 1.2
    for _ in range(40):
        hit, loc, _, _, ob, _ = sc.ray_cast(dg, Vector((x, y, z)), Vector((0, 0, -1)), distance=z + 0.2)
        if not hit or loc.z < 0.0:                                  # the floor's top is z = 0 everywhere
            return r + 0.0004
        n = ob.name
        if n.startswith(GROUND) and (leads or not n.startswith(("lead", "patch"))) and not n.startswith("deck_side"):
            return loc.z + r + 0.0004
        z = loc.z - 0.0005
    return r


def _catmull(P, step):
    """Centripetal Catmull-Rom through points P, sampled about every `step` metres. Returns (point, segment index)."""
    P = [Vector(p) for p in P]
    ext = [P[0] * 2 - P[1]] + P + [P[-1] * 2 - P[-2]]
    out = []
    for i in range(len(P) - 1):
        p0, p1, p2, p3 = ext[i:i + 4]
        t0 = 0.0
        t1 = t0 + max((p1 - p0).length, 1e-6) ** 0.5
        t2 = t1 + max((p2 - p1).length, 1e-6) ** 0.5
        t3 = t2 + max((p3 - p2).length, 1e-6) ** 0.5
        n = max(2, int(math.ceil((p2 - p1).length / step)))
        for k in range(n):
            t = t1 + (t2 - t1) * k / n
            a1 = p0 * ((t1 - t) / (t1 - t0)) + p1 * ((t - t0) / (t1 - t0))
            a2 = p1 * ((t2 - t) / (t2 - t1)) + p2 * ((t - t1) / (t2 - t1))
            a3 = p2 * ((t3 - t) / (t3 - t2)) + p3 * ((t - t2) / (t3 - t2))
            b1 = a1 * ((t2 - t) / (t2 - t0)) + a2 * ((t - t0) / (t2 - t0))
            b2 = a2 * ((t3 - t) / (t3 - t1)) + a3 * ((t - t1) / (t3 - t1))
            out.append(((b1 * ((t2 - t) / (t2 - t1)) + b2 * ((t - t1) / (t2 - t1))), i))
    out.append((P[-1], len(P) - 2))
    return out


PLUGS = {"straight": (0.034, 0.0068), "right": (0.013, 0.0052), "xlr": (0.05, 0.0095), "none": (0.0, 0.0)}


def lead(RS, name, a, b, via, r=0.0035, kind_a="straight", kind_b="straight", step=0.01):
    """One lead as one continuous tube: from jack a's plug, through `via` (points; a 2-tuple or a Vector with z None
    lies on the ground), to jack b's plug. a and b are jack markers or amp_input objects (b may be None only for
    a free end the caller accepts). Plugs are drawn at both ends. The lead remembers its ends for check_cables()."""
    bpy.context.view_layer.update()
    rubber, chrome, black = RS["mat_rubber"](), RS["amp_chrome"](), RS["amp_black_metal"]()
    ends = []
    for o, kind in ((a, kind_a), (b, kind_b)):
        J, n = jack_of(o)
        L, pr = PLUGS[kind]
        if L:
            saved = list(RS["PARENTS"])
            RS["PARENTS"].clear()
            RS["tube"](J, J + n * min(0.006, L * 0.4), pr * 0.82, chrome, seg=16, name="plug")
            RS["tube"](J + n * min(0.006, L * 0.4), J + n * L, pr, black if kind != "right" else chrome, seg=16, name="plug")
            RS["PARENTS"].extend(saved)
        ends.append((J + n * L, n))
    (A, na), (B, nb) = ends
    pts, floor = [A, A + na * 0.018], [False, False]
    for p in via:
        if len(p) == 2 or p[2] is None:
            pts.append(Vector((p[0], p[1], 0.0)))
            floor.append(True)
        else:
            pts.append(Vector(p))
            floor.append(False)
    pts += [B + nb * 0.018, B]
    floor += [False, False]
    samples = []
    for p, i in _catmull(pts, step):
        g = ground(p.x, p.y, r)
        if floor[i] and floor[min(i + 1, len(floor) - 1)]:
            p = Vector((p.x, p.y, g))
        elif p.z < g:
            p = Vector((p.x, p.y, g))
        samples.append(p)
    samples[0], samples[-1] = A.copy(), B.copy()
    cu = bpy.data.curves.new(name, "CURVE")
    cu.dimensions, cu.bevel_depth, cu.bevel_resolution, cu.use_fill_caps = "3D", r, 3, True
    sp = cu.splines.new("POLY")
    sp.use_smooth = True
    sp.points.add(len(samples) - 1)
    for q, p in zip(sp.points, samples):
        q.co = (p.x, p.y, p.z, 1.0)
    o = bpy.data.objects.new(name, cu)
    bpy.context.scene.collection.objects.link(o)
    o.data.materials.append(rubber)
    o["lead"] = 1
    o["a"], o["b"] = a.name, b.name
    o["plug_a"], o["plug_b"] = PLUGS[kind_a][0], PLUGS[kind_b][0]
    o["r"] = r
    return o


# ----------------------------------------------------------------------------- boards in a room
def board_pose(stand, opts=None):
    """Where a place's board lies: in front of its stand by opts["forward"] (default 0.55 m), opts["side"] to the
    stand's right (default 0.12), turned to face the player at the stand, a few degrees off square (fixed per place).
    Returns (pos (x, y), yaw in degrees)."""
    opts = opts or {}
    if "pos" in opts:                                  # a board placed on its own (a front-middle place: at the player's feet)
        return tuple(opts["pos"]), opts.get("yaw", 0)
    a = radians(stand.get("yaw", 0))
    f, rt = (math.sin(a), -math.cos(a)), (math.cos(a), math.sin(a))
    fw, sd = opts.get("forward", 0.55), opts.get("side", 0.12)
    sx, sy = stand["pos"][0], stand["pos"][1]
    jitter = ((sum(map(ord, stand.get("id", ""))) * 37) % 120) / 10.0 - 6.0
    return (sx + f[0] * fw + rt[0] * sd, sy + f[1] * fw + rt[1] * sd), stand.get("yaw", 0) + 180 + opts.get("turn", jitter)


def place_board(RS, plugin, pos, yaw_deg, amp=None, guitar=None, stand=None, seed=0, amp_via=None):
    """Build a plugin's board at floor point pos, turned yaw_deg, and lay its chain: guitar -> the first pedal's input,
    short patch leads pedal to pedal in signal order, the last pedal's output -> the amp's input jack. `guitar` is the
    instrument's jack marker, `amp` the amp's top object (its "amp_input" is found inside), `stand` the stand's spot
    (pos, yaw) that the leads go round; `amp_via`, floor points (world) the amp's lead takes after leaving the board,
    where the amp does not stand behind the stand (the front middle places, an amp against a side wall). Returns the
    leads made."""
    group = RS["group"]
    yaw = radians(yaw_deg)
    with group("board_" + plugin.replace(":", "_"), (pos[0], pos[1], 0.0), (0, 0, yaw)):
        chain = RS["pedalboard"](plugin)
    bpy.context.view_layer.update()
    M = Matrix.Translation((pos[0], pos[1], 0.0)) @ Matrix.Rotation(yaw, 4, "Z")
    Mi = M.inverted()
    W = lambda x, y: (M @ Vector((x, y, 0.0))).to_2d()          # board frame -> world floor point
    bw, bd, _ = board_size(plugin)
    leads = []
    for i, ((_, out), (nxt, _)) in enumerate(zip(chain, chain[1:])):
        A, B = jack_of(out)[0], jack_of(nxt)[0]
        span = (B - A).length
        lift = 0.012 + 0.25 * span
        mid = (A + B) / 2 + (M.to_3x3() @ Vector((0, 0.022 + 0.1 * span, 0))) + Vector((0, 0, lift * 0.3))
        leads.append(lead(RS, "patch", out, nxt, [tuple(mid)], r=0.0026, kind_a="right", kind_b="right", step=0.004))
    first, last = chain[0][0], chain[-1][1]
    back = bd / 2 + 0.07                                         # just off the deck, behind the pedals
    if amp is not None:
        target = [o for o in amp.children_recursive if o.name.startswith("amp_input")][0]
        J, n = jack_of(target)
        clear = 0.02                                              # how far the amp stands proud of its jack, along n
        for o in amp.children_recursive:
            if o.type == "MESH":
                for c in o.bound_box:
                    w = o.matrix_world @ Vector(c)
                    if w.z < J.z + 0.05:
                        clear = max(clear, (w - J).dot(n) + 0.02)
        h = Vector((n.x, n.y, 0)).normalized() if Vector((n.x, n.y, 0)).length > 1e-3 else Vector((0, -1, 0))
        F = J + h * (clear + 0.12)                                # where the lead meets the floor below the jack
        hang = [tuple(J + h * (clear * 0.6 + 0.04) - Vector((0, 0, J.z * 0.45)))]
        Fb = Mi @ Vector((F.x, F.y, 0))
        out_x = jack_of(last)[0]
        ob = Mi @ out_x
        via = [W(ob.x + 0.02, back)]
        if amp_via:
            via += [tuple(p) for p in amp_via]
        elif Fb.y < back - 0.05:                                    # the amp is behind the board: round its right end
            via += [W(bw / 2 + 0.09, back - 0.05), W(bw / 2 + 0.11, -bd / 2)]
            if stand is not None:                                 # and past the stand on its outer side
                S = Mi @ Vector((*stand["pos"][:2], 0))
                ux = max(bw / 2 + 0.11, S.x + 0.4)
                via += [W(ux, S.y + 0.15), W(ux + 0.02, S.y - 0.25)]
            last_pt = Mi @ Vector((*via[-1], 0))
            mid = (last_pt + Fb) / 2
            d = (Fb - last_pt)
            side = Vector((-d.y, d.x, 0)).normalized() * (0.06 if seed % 2 else -0.06) if d.length > 0.3 else Vector()
            via.append(W(*(mid + side).to_2d()))
        via += [F.to_2d()] + hang
        leads.append(lead(RS, "lead_amp", last, target, via))
    if guitar is not None:
        G, gn = jack_of(guitar)
        tip = G + gn * 0.034
        drop = Vector((gn.x, gn.y, 0)) * 0.06
        fb = M.to_3x3() @ Vector((0, 1, 0))                       # the board's +Y: away from the stand
        room = -bd / 2 - (Mi @ (tip + drop)).y                     # floor between the hanging lead and the board
        land = tip + drop + Vector((fb.x, fb.y, 0)) * min(0.2, max(0.05, room - 0.1))
        via = [tuple(tip + drop * 0.6 - Vector((0, 0, tip.z * 0.4))), land.to_2d()]
        ib = Mi @ jack_of(first)[0]
        lb = Mi @ Vector((land.x, land.y, 0))
        if lb.y < back - 0.05:                                    # round the board's left end to its back
            via += [W(min(-bw / 2 - 0.1, lb.x - 0.05), min(lb.y, -bd / 2 - 0.06)), W(-bw / 2 - 0.1, 0.0), W(-bw / 2 - 0.07, back - 0.02)]
        via += [W(ib.x - 0.03, back)]
        leads.append(lead(RS, "lead_in", guitar, first, via))
    return chain, leads


# ----------------------------------------------------------------------------- checks
def _hull(pts):
    pts = sorted(set((round(p[0], 4), round(p[1], 4)) for p in pts))
    if len(pts) < 3:
        return pts
    def cross(o, a, b):
        return (a[0] - o[0]) * (b[1] - o[1]) - (a[1] - o[1]) * (b[0] - o[0])
    lo, hi = [], []
    for p in pts:
        while len(lo) >= 2 and cross(lo[-2], lo[-1], p) <= 0:
            lo.pop()
        lo.append(p)
    for p in reversed(pts):
        while len(hi) >= 2 and cross(hi[-2], hi[-1], p) <= 0:
            hi.pop()
        hi.append(p)
    return lo[:-1] + hi[:-1]


def rect(cx, cy, w, d, yaw_deg, grow=0.0):
    """The corners of a w x d rectangle centred at (cx, cy), turned yaw_deg."""
    a = radians(yaw_deg)
    c, s = math.cos(a), math.sin(a)
    w, d = w / 2 + grow, d / 2 + grow
    return [(cx + c * x - s * y, cy + s * x + c * y) for x, y in ((-w, -d), (w, -d), (w, d), (-w, d))]


def overlap(P, Q):
    """Whether two convex polygons overlap (separating axes)."""
    for poly in (P, Q):
        for i in range(len(poly)):
            x0, y0 = poly[i]
            x1, y1 = poly[(i + 1) % len(poly)]
            nx, ny = y0 - y1, x1 - x0
            a = [nx * x + ny * y for x, y in P]
            b = [nx * x + ny * y for x, y in Q]
            if max(a) <= min(b) or max(b) <= min(a):
                return False
    return True


def inside(P, Q):
    """Whether every corner of polygon P lies inside convex polygon Q (counter-clockwise)."""
    n = len(Q)
    for x, y in P:
        for i in range(n):
            x0, y0 = Q[i]
            x1, y1 = Q[(i + 1) % n]
            if (x1 - x0) * (y - y0) - (y1 - y0) * (x - x0) < -1e-9:
                return False
    return True


def ccw(P):
    a = sum(P[i][0] * P[(i + 1) % len(P)][1] - P[(i + 1) % len(P)][0] * P[i][1] for i in range(len(P)))
    return P if a > 0 else P[::-1]


def floor_hull(objs, below=0.12):
    """The plan outline (convex hull) of the parts of some objects that stand on the floor (below `below` metres)."""
    pts = []
    for o in objs:
        if o.type != "MESH":
            continue
        M = o.matrix_world
        for v in o.data.vertices:
            w = M @ v.co
            if w.z < below:
                pts.append((w.x, w.y))
    return ccw(_hull(pts)) if len(pts) >= 3 else []


def check_places(R, SPOT, variants, rugs=(), margin=0.08):
    """Every place at its fullest: every spot's footprint (whatever gear stands there) and every place's board, for
    every plugin variant, against the riser (a visible gap of `margin`), the walls, the rugs (wholly on one rug or
    wholly off them all) and each other. Within a place, keys are the other choice to a stand, an amp and a board
    (a keyboard player stands there instead), so those pairs are not checked; a place's mic must clear everything.
    Returns a list of failures."""
    fails = []
    rz = R["riser"]
    riser = rect(rz["centre"][0], rz["centre"][1], rz["size"][0], rz["size"][1], 0, margin)
    uf = R["room"]["usableFloor"]
    room = ccw([(uf["x"][0], uf["y"][0]), (uf["x"][1], uf["y"][0]), (uf["x"][1], uf["y"][1]), (uf["x"][0], uf["y"][1])])
    rugs = [(g["id"], ccw(rect(g["centre"][0], g["centre"][1], g["size"][0], g["size"][1], g.get("turn", 0)))) for g in rugs]
    items = []                                                    # (place, kind, name, outline)
    for k, s in SPOT.items():
        if not k.startswith("d1."):                               # the kit stands on the riser and its rug
            items.append((s["station"], s["kind"], "spot " + k, ccw(rect(s["pos"][0], s["pos"][1], s["fp"][0], s["fp"][1], s.get("yaw", 0)))))
    for st in R["stations"]:
        stand = next((s for s in st["spots"] if s["kind"] == "stand"), None)
        if stand is None:
            continue
        (x, y), yaw = board_pose(dict(stand, id=stand["id"]), R.get("boards", {}).get(st["id"]))
        for v in variants:
            bw, bd, _ = board_size(v)
            items.append((st["id"], "board", "board %s at %s" % (v, st["id"]), ccw(rect(x, y, bw + 0.24, bd + 0.16, yaw))))   # with its plugs and leads round the ends
    other = {"keys": {"stand", "amp", "board"}, "stand": {"keys"}, "amp": {"keys"}, "board": {"keys", "board"}}
    for i, (sa, ka, na, P) in enumerate(items):
        if overlap(P, riser):
            fails.append(na + " is within %.2f m of the riser" % margin)
        if not inside(P, room):
            fails.append(na + " reaches a wall")
        hits = [rid for rid, Q in rugs if overlap(P, Q)]
        if len(hits) > 1 or (hits and not inside(P, dict(rugs)[hits[0]])):
            fails.append("%s is cut by a rug's edge (%s)" % (na, ", ".join(hits)))
        for sb, kb, nb, Q in items[i + 1:]:
            if sa == sb and kb in other.get(ka, ()):
                continue
            if overlap(P, Q):
                fails.append("%s overlaps %s" % (na, nb))
    return sorted(set(fails))


def check_rugs_built(groups, rugs):
    """Built gear (a {name: [objects]} map) wholly on one rug or wholly off all of them. Returns failures."""
    fails = []
    rugs = [(g["id"], ccw(rect(g["centre"][0], g["centre"][1], g["size"][0], g["size"][1], g.get("turn", 0)))) for g in rugs]
    for name, objs in groups.items():
        lowest = min(((o.matrix_world @ Vector(c)).z for o in objs if o.type == "MESH" for c in o.bound_box), default=1.0)
        if lowest > 0.05:
            continue                                              # on a wall, not standing on the floor
        P = floor_hull(objs, below=10.0)
        if len(P) < 3:
            continue
        hits = [rid for rid, Q in rugs if overlap(P, Q)]
        if len(hits) > 1 or (hits and not inside(P, dict(rugs)[hits[0]])):
            fails.append("%s is cut by a rug's edge (%s)" % (name, ", ".join(hits)))
    return fails


def check_cables(obstacles=(), bounds=None, allow_free=()):
    """Every lead: both ends at a jack's plug, one unbroken tube that never dips into the floor, never crosses
    itself, makes no loop, and (where it lies on the floor away from its ends) passes through no gear outline in
    `obstacles` ([(name, polygon)]) and stays inside `bounds` (a polygon). Returns a list of failures."""
    fails = []
    leads = [o for o in bpy.data.objects if o.type == "CURVE" and o.get("lead")]
    hidden = []
    for o in leads:                                               # the ground without the leads themselves
        if not o.hide_viewport:
            o.hide_viewport = True
            hidden.append(o)
    bpy.context.view_layer.update()
    for o in leads:
        nm = "%s (%s -> %s)" % (o.name, o["a"], o["b"])
        P = [o.matrix_world @ Vector(p.co[:3]) for p in o.data.splines[0].points]
        r = o["r"]
        for end, key, plug in ((P[0], "a", o["plug_a"]), (P[-1], "b", o["plug_b"])):
            j = bpy.data.objects.get(o[key])
            if j is None:
                if o[key] not in allow_free:
                    fails.append(nm + ": end %s has no jack" % key)
                continue
            J, n = jack_of(j)
            if (end - (J + n * plug)).length > 0.003:
                fails.append(nm + ": end %s is %.1f mm off its jack" % (key, (end - (J + n * plug)).length * 1000))
        gaps = [(P[i + 1] - P[i]).length for i in range(len(P) - 1)]
        if max(gaps) > 0.03:
            fails.append(nm + ": a break of %.0f mm" % (max(gaps) * 1000))
        low = min(p.z - ground(p.x, p.y, 0.0, leads=False) for p in P)
        if low < r * 0.5:
            fails.append(nm + ": dips %.1f mm into the floor" % ((r - low) * 1000))
        # self-crossing: parts of the lead well apart along it (more than a tight bend's worth) closer than its width
        along = [0.0]
        for g in gaps:
            along.append(along[-1] + g)
        apart = max(0.03, 12 * r)
        for i in range(0, len(P) - 1):
            for k in range(i + 1, len(P) - 1):
                if along[k] - along[i + 1] < apart:
                    continue
                if _segdist(P[i], P[i + 1], P[k], P[k + 1]) < r * 1.8:
                    fails.append(nm + ": crosses itself near (%.2f, %.2f)" % (P[i].x, P[i].y))
                    break
            else:
                continue
            break
        length = sum(gaps)
        straight = (P[-1] - P[0]).length
        turn = 0.0                                                # how far the lead turns while it lies on the ground
        lying = [p.z - ground(p.x, p.y, 0.0, leads=True) < r * 3 for p in P]
        prev = None
        for i in range(1, len(P)):
            if not (lying[i] and lying[i - 1]):
                prev = None
                continue
            d = (P[i] - P[i - 1]).to_2d()
            if d.length < 0.004:
                continue
            if prev is not None:
                turn += abs(prev.angle_signed(d, 0.0))
            prev = d
        if not o.name.startswith("patch") and (length > 1.6 * straight + 1.6 or turn > math.radians(420)):
            fails.append(nm + ": loops (%.2f m long for %.2f m, turns %.0f deg)" % (length, straight, math.degrees(turn)))
        if o.name.startswith("patch"):
            continue
        acc, dist = 0.0, [0.0]
        for g in gaps:
            acc += g
            dist.append(acc)
        for p, s in zip(P, dist):
            if s < 0.2 or s > length - 0.2:
                continue
            if p.z - ground(p.x, p.y, 0.0, leads=False) > r * 3:
                continue
            q = [(p.x, p.y)]
            for name, poly in obstacles:
                if name == "the riser" and p.z > 0.1:
                    continue
                if poly and inside(q, poly):
                    fails.append(nm + ": lies through %s at (%.2f, %.2f)" % (name, p.x, p.y))
                    break
            if bounds and not inside(q, bounds):
                fails.append(nm + ": runs into a wall at (%.2f, %.2f)" % (p.x, p.y))
    for o in hidden:
        o.hide_viewport = False
    bpy.context.view_layer.update()
    out = []
    for f in fails:                                                # one line per lead and kind of fault
        key = f.split(" at (")[0]
        if key not in [g.split(" at (")[0] for g in out]:
            out.append(f)
    return out


def _segdist(p1, q1, p2, q2):
    """The shortest distance between segments p1-q1 and p2-q2."""
    d1, d2, r = q1 - p1, q2 - p2, p1 - p2
    a, e, f = d1.dot(d1), d2.dot(d2), d2.dot(r)
    if a < 1e-12 and e < 1e-12:
        return r.length
    if a < 1e-12:
        s, t = 0.0, min(max(f / e, 0.0), 1.0)
    else:
        c = d1.dot(r)
        if e < 1e-12:
            t, s = 0.0, min(max(-c / a, 0.0), 1.0)
        else:
            b = d1.dot(d2)
            den = a * e - b * b
            s = min(max((b * f - c * e) / den, 0.0), 1.0) if den > 1e-12 else 0.0
            t = (b * s + f) / e
            if t < 0:
                t, s = 0.0, min(max(-c / a, 0.0), 1.0)
            elif t > 1:
                t, s = 1.0, min(max((b - c) / a, 0.0), 1.0)
    return ((p1 + d1 * s) - (p2 + d2 * t)).length


# ----------------------------------------------------------------------------- instruments' output jacks
# In the frame of the instrument model as guitar_on_stand holds it (Z up the neck, -Y out of the top): the socket's
# mouth and the way a plug leaves it. The Strat's and the bass's are in the top, by the controls; the Les Paul's in
# the rim of the lower bout (the model's own "InputJack").
GUITAR_JACKS = {
    "strat": ((0.066, 0.016, 0.094), (0.25, -0.8, -0.55)),     # at the bottom of its cup in the top
    "pjbass": ((0.085, 0.006, 0.054), (0.2, -0.9, -0.4)),
    "lespaul": ((0.128, 0.0475, 0.058), (0.65, 0.0, -0.76)),
    "es335": ((0.13, -0.03, 0.06), (0.3, -0.9, -0.3)),
    "acoustic": ((0.0, 0.03, -0.005), (0.0, 0.0, -1.0)),
}


def guitar_jack(RS, stand_obj, model):
    """A jack marker at the output of the instrument on a stand group (made by guitar_on_stand)."""
    holder = next(o for o in stand_obj.children_recursive if o.name.startswith("guitar") and o.type == "EMPTY")
    loc, n = GUITAR_JACKS[model]
    RS["PARENTS"].append(holder)
    try:
        return marker(RS, "guitar_" + model, loc, Vector(n).normalized().to_track_quat("Z", "Y").to_euler())
    finally:
        RS["PARENTS"].pop()


# ----------------------------------------------------------------------------- what each place hides in a view
def _raster(tris, W, H):
    """Coverage and nearest depth of projected triangles (an (n, 3, 3) array of x, y in pixels and depth) on a W x H
    grid. Triangles under two pixels across are marked at their corners and centre; larger ones are filled."""
    import numpy as np
    depth = np.full((H, W), np.inf, np.float32)
    if not len(tris):
        return depth
    span = tris[:, :, :2].max(1) - tris[:, :, :2].min(1)
    small = (span < 2.0).all(1)
    pts = np.concatenate([tris[small].reshape(-1, 3), tris[small].mean(1)])
    xi, yi = pts[:, 0].astype(int), pts[:, 1].astype(int)
    ok = (xi >= 0) & (xi < W) & (yi >= 0) & (yi < H)
    np.minimum.at(depth, (yi[ok], xi[ok]), pts[ok, 2])
    for t in tris[~small]:
        x0, y0 = np.floor(t[:, :2].min(0)).astype(int)
        x1, y1 = np.ceil(t[:, :2].max(0)).astype(int)
        x0, y0, x1, y1 = max(x0, 0), max(y0, 0), min(x1, W - 1), min(y1, H - 1)
        if x1 < x0 or y1 < y0:
            continue
        gx, gy = np.meshgrid(np.arange(x0, x1 + 1) + 0.5, np.arange(y0, y1 + 1) + 0.5)
        (ax, ay, az), (bx, by, bz), (cx, cy, cz) = t
        den = (by - cy) * (ax - cx) + (cx - bx) * (ay - cy)
        if abs(den) < 1e-9:
            continue
        l1 = ((by - cy) * (gx - cx) + (cx - bx) * (gy - cy)) / den
        l2 = ((cy - ay) * (gx - cx) + (ax - cx) * (gy - cy)) / den
        l3 = 1 - l1 - l2
        inside_ = (l1 >= -0.01) & (l2 >= -0.01) & (l3 >= -0.01)
        z = l1 * az + l2 * bz + l3 * cz
        sub = depth[y0:y1 + 1, x0:x1 + 1]
        np.minimum(sub, np.where(inside_, z, np.inf), out=sub)
    return depth


def check_view(scene, cam, places, res=(360, 216), limit=0.03):
    """In the view of `cam`: for each pair of places ({place: [objects]}), how much of one place's gear the other's
    hides. Fails when a place's gear hides more than `limit` of another place's silhouette. Leads (curves) are not
    counted: thin cables may cross. Returns (failures, {(front, behind): fraction})."""
    import numpy as np
    from bpy_extras.object_utils import world_to_camera_view
    bpy.context.view_layer.update()
    dg = bpy.context.evaluated_depsgraph_get()
    W, H = res
    Mc = cam.matrix_world.inverted()
    cd = cam.data
    sw = cd.sensor_width
    sh = sw * H / W
    maps = {}
    for place, objs in places.items():
        tris = []
        for o in objs:
            if o.type != "MESH" or o.hide_render:
                continue
            ev = o.evaluated_get(dg)
            me = ev.to_mesh()
            me.calc_loop_triangles()
            n = len(me.vertices)
            co = np.empty(n * 3, np.float32)
            me.vertices.foreach_get("co", co)
            co = co.reshape(n, 3)
            M = np.array(Mc @ o.matrix_world, np.float32)
            with np.errstate(all="ignore"):                     # a few helper objects are scaled to nothing
                v = co @ M[:3, :3].T + M[:3, 3]
            z = -v[:, 2]
            zs = np.maximum(z, 1e-3)
            px = (v[:, 0] * cd.lens / zs / sw + 0.5) * W
            py = (0.5 - v[:, 1] * cd.lens / zs / sh) * H
            tri = np.empty(len(me.loop_triangles) * 3, np.int32)
            me.loop_triangles.foreach_get("vertices", tri)
            tri = tri.reshape(-1, 3)
            P = np.stack([px, py, z], 1)[tri]
            P = P[(P[:, :, 2] > 0.05).all(1)]
            tris.append(P)
            ev.to_mesh_clear()
        maps[place] = _raster(np.concatenate(tris) if tris else np.zeros((0, 3, 3), np.float32), W, H)
    fails, hidden = [], {}
    for b, db in maps.items():
        area = np.isfinite(db).sum()
        if not area:
            continue
        for a, da in maps.items():
            if a == b:
                continue
            frac = float(((da < db - 0.02) & np.isfinite(db)).sum()) / area
            hidden[(a, b)] = frac
            if frac > limit:
                fails.append("%s hides %.0f%% of %s" % (a, frac * 100, b))
    return fails, hidden

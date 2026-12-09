"""Plugin pedalboards (Stage look test, 2026-12-09): each amp plugin's own pedals, on the floor in front of its player.

    import pedals; pedals.install(RS)      # after amps.install(RS, tex)
    RS["pedalboard"](plugin)               # the board for "toneking", "nolly" or "darkglass:<b7k|vdu>" at the origin
    pedals.place_board(RS, plugin, pos, yaw, guitar_pos, amp_target, post_target=...)   # in a room, with its leads

The pedals are those docs/plugin-pedals.md lists for each plugin, in signal order left to right: the pedals before
the amp (for Darkglass, ending with its preamp pedal, black face for b7k, silver for vdu), then a gap and the pedals the
plugin puts after the amp. The after-amp group can be switched off (POST_FX = False, or LIVEROOM_POST_FX=0) if the
owner drops it. A black aluminium deck carries them; patch leads join each group in order; an input lead comes from the
instrument, the before-amp group's output runs to the amp's input, the after-amp group's to the amp's back.

Each plugin has its family look: Nolly brushed one-colour tops over a dark base with black skirted knobs and a chrome
footswitch; Tone King a pale brushed-aluminium plate set into a coloured body with chicken-head knobs (and a wah
treadle first); Darkglass matte pastel bodies with black round knobs and a large dark footswitch. Every lamp is drawn
dark, alike: the app cannot yet tell which pedals are on. Plugin pictures were reference for type, colour, counts and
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
    "toneking": dict(style="toneking", lamp=(0.9, 0.9, 0.88), wah=True, pre=[
        dict(rim=lin("#868377"), body=lin("#45433B"), size=STD, knobs="2+1", switches=1, toggles=[(0, 0.036)], knob="taupe"),   # compressor
        dict(rim=lin("#478B8A"), body=lin("#1D4B4A"), size=STD, knobs="2x2", switches=1),            # overdrive
        dict(rim=lin("#8A503C"), body=lin("#472219"), size=STD, knobs="2x2", switches=1),            # overdrive 2
    ], post=[
        dict(rim=lin("#7C8C91"), body=lin("#404A4F"), size=STD, knobs="2+1", switches=1),            # chorus
        dict(rim=lin("#99652D"), body=lin("#523018"), size=(0.145, 0.12), knobs="6", switches=2, toggles=[(-0.012, 0.052), (0.012, 0.052)],
             readout=lin("#626A5E")),                                                                 # delay
        dict(rim=lin("#727170"), body=lin("#393837"), size=(0.085, 0.122), knobs="3+2", switches=1, knob="grey"),   # reverb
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
        cyl(0.0105, 0.003, (x, y, z + 0.0015), m=chrome, seg=6, bev=0.0005)
        if dark:                                   # Darkglass: a large dark round cap
            cyl(0.0115, 0.009, (x, y, z + 0.0075), m=pbr("fs_dark", (0.02, 0.02, 0.022), rough=0.35), seg=32, bev=0.002)
        else:
            cyl(0.0072, 0.008, (x, y, z + 0.007), m=chrome, seg=24, bev=0.0014)
            cyl(0.0052, 0.004, (x, y, z + 0.012), m=chrome, seg=24, bev=0.0012)

    def lamp(x, y, z, c):
        """A pilot lamp, drawn dark: whether the pedal is on is not known to the app yet."""
        torus(0.0038, 0.0009, (x, y, z + 0.0005), m=chrome, seg=20, rseg=6)
        sphere(0.0027, (x, y, z + 0.0008), pbr(mat_key("lamp_off", c), tuple(v * 0.12 for v in c), rough=0.06, spec=0.8), (1, 1, 0.6))

    def toggle(x, y, z):
        cyl(0.0042, 0.002, (x, y, z + 0.001), m=chrome, seg=6)
        tube((x, y, z + 0.002), (x, y + 0.003, z + 0.011), 0.0013, chrome, seg=8)
        sphere(0.0018, (x, y + 0.003, z + 0.011), chrome)

    def readout(x, y, z, w, c):
        box((w, 0.014, 0.0012), (x, y, z + 0.0006), m=pbr(mat_key("readout", c), c, rough=0.15, spec=0.6), bev=0.0004)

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
            box((w - 0.009, d - 0.009, 0.0012), (0, 0, h + 0.003), m=brushed("tk_plate", lin("#C1C1C1"), 0.26))
            h += 0.0035
            km = {"taupe": pbr("tk_knob_taupe", lin("#8E8570"), rough=0.3, clearcoat=0.3),
                  "grey": pbr("tk_knob_grey", lin("#8C8C8A"), rough=0.3, clearcoat=0.3)}.get(sp.get("knob"), pbr("tk_knob", (0.72, 0.68, 0.52), rough=0.3, clearcoat=0.3))
            knob = lambda x, y, z, t: chicken(x, y, z, t, km)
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
            else:
                lamp(fx + 0.016 if ns == 1 else fx, -d / 2 + 0.024 if ns == 1 else -d / 2 + 0.046, top, lamp_c)
        for sx in (-1, 1):                         # jacks on the sides
            cyl(0.0055, 0.008, (sx * (w / 2 + 0.003), d * 0.25, h * 0.55), (0, radians(90), 0), chrome, seg=16)
        return w, d, h

    def wah(i):
        """Tone King's wah: a black treadle on a pivot, a dark rubber tread, a little wider at the toe."""
        w, d = 0.1, 0.25
        body = pbr("wah_body", (0.012, 0.012, 0.013), rough=0.4, metallic=0.4)
        box((w, d, 0.045), (0, 0, 0.0245), m=body, bev=0.006)
        with group("treadle", (0, 0, 0.055), (radians(-6), 0, 0)):
            box((w - 0.004, d - 0.02, 0.012), (0, 0, 0.0), m=body, bev=0.004)
            box((w - 0.016, d - 0.05, 0.003), (0, 0.005, 0.007), m=pbr("wah_tread", lin("#4B4B4B"), rough=0.85), bev=0.001)
        for sx in (-1, 1):
            cyl(0.006, 0.006, (sx * (w / 2 + 0.002), 0, 0.05), (0, radians(90), 0), chrome, seg=16)
            cyl(0.0055, 0.008, (sx * (w / 2 + 0.003), 0.06, 0.025), (0, radians(90), 0), chrome, seg=16)
        return w, d, 0.06

    def board(plugin):
        """The board for a plugin at the origin, footswitches toward -Y. Returns the points its leads join, in its
        frame: "in", "pre_out" and, with the after-amp group, "post_out"."""
        kind = plugin.split(":")[1] if ":" in plugin else None
        spec = BOARDS[plugin.split(":")[0]]
        style, lamp_c = spec["style"], spec["lamp"]
        groups = [("pre", spec["pre"])] + ([("post", spec["post"])] if POST_FX else [])
        gap, group_gap = 0.014, 0.05
        widths = [(0.1 if spec.get("wah") else 0) + (gap if spec.get("wah") else 0)
                  + sum(sp["size"][0] for sp in spec["pre"]) + gap * (len(spec["pre"]) - 1)]
        if POST_FX:
            widths.append(sum(sp["size"][0] for sp in spec["post"]) + gap * (len(spec["post"]) - 1))
        total = sum(widths) + group_gap * (len(widths) - 1)
        deck = RS["amp_black_metal"]()
        bw, bd = total + 0.06, 0.3 if spec.get("wah") else 0.2
        pts = {}
        with group("pedalboard_" + plugin.replace(":", "_"), (0, 0, 0)):
            box((bw, bd, 0.012), (0, 0, 0.034), (radians(-7), 0, 0), deck, bev=0.003, name="deck")
            for sx in (-1, 1):
                box((0.012, bd, 0.05), (sx * bw / 2, 0, 0.025), m=deck, bev=0.002)
            for cy in (-bd / 2 + 0.03, bd / 2 - 0.03):
                for sx in (-1, 1):
                    cyl(0.01, 0.008, (sx * (bw / 2 - 0.03), cy, 0.004), m=rubber, seg=16)
            x = -total / 2
            k = 0
            for gname, peds in groups:
                ends = []
                with group("pedals_" + gname, (0, 0, 0)):          # its own group: the after-amp pedals can go
                    if gname == "pre" and spec.get("wah"):
                        with group("wah", (x + 0.05, 0.0, 0.042), (radians(-7), 0, 0)):
                            wah(k)
                        ends.append((x, x + 0.1, 0.025))
                        x += 0.1 + gap
                    for sp in peds:
                        w = sp["size"][0]
                        yoff = -0.01 - (0.12 - sp["size"][1]) / 2
                        with group("pedal", (x + w / 2, yoff, 0.042), (radians(-7), 0, 0)):
                            _, _, h = pedal(style, sp, k, lamp_c, kind)
                        ends.append((x, x + w, 0.042 + h * 0.55))
                        x += w + gap
                        k += 1
                    for (a0, a1, az), (b0, b1, bz) in zip(ends, ends[1:]):   # patch leads, right jack to the next one's left
                        z = max(az, bz)
                        cable([(a1 + 0.004, 0.02, az), (a1 + 0.01, 0.045, z + 0.03), (b0 - 0.01, 0.045, z + 0.03), (b0 - 0.004, 0.02, bz)],
                              0.0026, rubber, name="patch")
                if gname == "pre":
                    pts["in"] = Vector((ends[0][0] - 0.004, 0.02, ends[0][2]))
                    pts["pre_out"] = Vector((ends[-1][1] + 0.004, 0.02, ends[-1][2]))
                    x += group_gap - gap
                else:
                    pts["post_out"] = Vector((ends[-1][1] + 0.004, 0.02, ends[-1][2]))
        return pts

    RS["pedalboard"] = board


def ground(x, y, r=0.0035):
    """The height a lead of radius r lies at, at (x, y): on the floor, or on a rug where there is one."""
    bpy.context.view_layer.update()
    dg = bpy.context.evaluated_depsgraph_get()
    hit, loc, *_ = bpy.context.scene.ray_cast(dg, Vector((x, y, 0.03)), Vector((0, 0, -1)), distance=0.1)
    return (loc.z if hit else 0.0) + r + 0.0005


def floor_run(a, b, lift=0.004, slack=0.12, seed=0):
    """Points for a lead lying on the floor from a to b, with some slack to one side."""
    a, b = Vector((a[0], a[1], 0.0)), Vector((b[0], b[1], 0.0))
    d = b - a
    side = Vector((-d.y, d.x, 0)).normalized() if d.length > 1e-6 else Vector((1, 0, 0))
    k = 1 if seed % 2 == 0 else -1
    pts = [Vector((a.x, a.y, ground(a.x, a.y)))]
    for t in (0.12, 0.25, 0.38, 0.5, 0.62, 0.75, 0.88):     # dense enough to follow a rug's edge
        s = math.sin(math.pi * t) ** 1.5 * (1.0 if t < 0.6 else 0.8)
        p = a + d * t + side * (slack * s * k)
        pts.append(Vector((p.x, p.y, ground(p.x, p.y))))
    pts.append(Vector((b.x, b.y, ground(b.x, b.y))))
    return pts


def place_board(RS, plugin, pos, yaw_deg, guitar_pos, amp_target, seed=0, post_target=None):
    """Build a plugin's board at floor point pos, turned yaw_deg, and lay its leads: from guitar_pos (a floor point by
    the instrument) to the board's input; from the before-amp group to amp_target (the amp's input jack, or behind a
    bass cab); from the after-amp group to post_target (behind the amp)."""
    group, cable, rubber = RS["group"], RS["cable"], RS["mat_rubber"]()
    yaw = radians(yaw_deg)
    with group("board_" + plugin.replace(":", "_"), (pos[0], pos[1], 0.0), (0, 0, yaw)):
        p = RS["pedalboard"](plugin)
    M = Matrix.Translation((pos[0], pos[1], 0.0)) @ Matrix.Rotation(yaw, 4, "Z")
    R3 = M.to_3x3()

    def drop(local, along):
        """From a jack: out sideways, down off the deck to the floor."""
        w = M @ local
        e = w + R3 @ Vector((along * 0.06, 0.0, -local.z))
        return [w, w + R3 @ Vector((along * 0.03, 0, 0.005)), Vector((e.x, e.y, ground(e.x, e.y)))]

    wi = drop(p["in"], -1)[::-1]
    cable([tuple(q) for q in _dedupe(floor_run(guitar_pos, wi[0], seed=seed)[:-1] + wi)], 0.0035, rubber, name="lead_in")

    def to_amp(local, target, s):
        t = Vector(target)
        bk = M @ (local + Vector((0.06, 0.16, -local.z)))          # back behind the board
        start = drop(local, 1) + [Vector((bk.x, bk.y, ground(bk.x, bk.y)))]
        pts = start + floor_run(start[-1], t, seed=s)[1:]
        if t.z > 0.05:
            pts += [Vector((t.x, t.y - 0.0, t.z * 0.5)), t]
        cable([tuple(q) for q in _dedupe(pts)], 0.0035, rubber, name="lead_out")

    to_amp(p["pre_out"], amp_target, seed + 1)
    if "post_out" in p and post_target is not None:
        to_amp(p["post_out"], post_target, seed + 2)


def _dedupe(pts):
    out = []
    for p in pts:
        p = Vector(p)
        if not out or (p - out[-1]).length > 0.01:
            out.append(p)
    return out

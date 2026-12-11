"""The pedals themselves: enclosures, knobs, switches, lamps and printed words, in three family looks (2026-12-10, rebuilt
after the owner's "the pedals do not look like the pedals in the plugin").

    S = pedal_shapes.Shapes(RS)          # after amps.install
    S.pedal(style, spec, index)          # one pedal at the origin, footswitch end toward -Y; returns (w, d, h, (in, out))
    S.wah(index)

Measured by eye against pictures of the plugins' own windows (proportions, places, colours); nothing was traced, imported
or used as a picture. Only plain functional words are printed (knob and switch names, scale numbers, generic pedal names):
no maker's name, logo, model name or line art. The words are geometry, so they are sharp at any distance: one object a
pedal, "pedal_print", set in Roboto Medium (Apache License 2.0, art/fonts/Roboto-License.txt; only shapes made with the
font are shipped, not the font).

A layout is in millimetres: x from the pedal's middle, y down from its top (far) edge. Imports bpy: a build tool in art/.
"""
import bpy, math, os
import numpy as np
from math import radians, sin, cos, pi
from mathutils import Vector

HERE = os.path.dirname(os.path.abspath(__file__))
MM = 0.001


def lin(h):
    c = [int(h[i:i + 2], 16) / 255 for i in (1, 3, 5)]
    return tuple(v / 12.92 if v <= 0.04045 else ((v + 0.055) / 1.055) ** 2.4 for v in c)


def P(layout, label):
    return [dict(x=x, y=y, name=n) for (x, y), n in zip(layout, label)]


def two(y1, dx):        return [(-dx, y1), (dx, y1)]
def three(y1, y2, dx):  return [(-dx, y1), (dx, y1), (0, y2)]
def four(y1, y2, dx):   return [(-dx, y1), (dx, y1), (-dx, y2), (dx, y2)]


# every pedal of the three plugins, in signal order. knobs: left to right, top to bottom; "/lo" and "/hi" are the low cut and
# high cut signs. toggles: (x, y, above, below, left, right)
N1, N2 = 18.0, 40.0                # Nolly's rows; T.. Tone King's, D.. Darkglass's
T1, T2 = 18.5, 48.0
D1, D2 = 20.0, 47.0
BOARDS = {
    "nolly": dict(style="nolly", gap=0.026, pre=[
        dict(id="comp", name="COMPRESSOR", top="#C4C3BE", ink="#1C1C1C", size=(66, 111), knobs=P(two(N1, 18.8), ("COMP", "LEVEL")), toggles=[(0, 37.5, "ATTACK", "", "SMOOTH", "SNAPPY")]),
        dict(id="od1", name="OVERDRIVE-1", top="#4A8B77", ink="#FFFFFF", size=(66, 111), knobs=P(three(N1, N2, 18.8), ("DRIVE", "LEVEL", "TONE")), toggles=[(0, 19.5, "/shelf", "/flat", "", "")]),
        dict(id="delay1", name="DELAY-1", top="#7A5593", ink="#FFFFFF", size=(66, 111), knobs=P(four(N1, N2, 18.8), ("MIX", "FBK", "TIME", "TONE")), toggles=[(0, 30.0, "NOTE", "MS", "", "")], screen=(0, 6.9, 20, 9)),
        dict(id="od2", name="OVERDRIVE-2", top="#CB6036", ink="#FFFFFF", size=(66, 111), knobs=P(four(N1, N2, 18.8), ("GAIN", "LEVEL", "BASS", "TREBLE"))),
    ], post=[
        dict(id="delay2", name="DELAY-2", top="#6C8C94", ink="#FFFFFF", size=(120, 92), rows=1,
             knobs=P([(-43.5, 21.5), (43.5, 21.5), (-43.5, 48), (-14.5, 48), (14.5, 48), (43.5, 48)], ("MIX", "FEEDBACK", "/lo", "TIME", "MOD", "/hi")),
             toggles=[(-22.8, 12.0, "SYNC", "", "", ""), (22.8, 12.0, "PING-PONG", "", "", "")], screen=(0, 25.2, 56, 13.5), double=("ENGAGE", "TAP TEMPO"), foot=78.5, title=72),
        dict(id="reverb", name="REVERB", top="#974E5F", ink="#FFFFFF", size=(66, 111), knobs=P(four(N1, N2, 18.8), ("MIX", "DECAY", "/lo", "/hi"))),
    ]),
    "toneking": dict(style="toneking", gap=0.014, wah=True, pre=[
        dict(id="comp", name="COMPRESSOR", rim="#8F8C7C", skirt="#56544A", ink="#565344", size=(66, 116), knobs=P(three(T1, T2, 17.5), ("COMP", "VOLUME", "BLEND")), toggles=[(0, 18.5, "FAST", "SLOW", "", "")]),
        dict(id="od1", name="OVERDRIVE 1", rim="#2F9C99", skirt="#1C6563", ink="#185F5D", size=(66, 116), knobs=P(four(T1, T2, 17.5), ("DRIVE", "LEVEL", "TREBLE", "BASS"))),
        dict(id="od2", name="OVERDRIVE 2", rim="#B4532F", skirt="#74301B", ink="#8C3A20", size=(66, 116), knobs=P(four(T1, T2, 17.5), ("DRIVE", "LEVEL", "TREBLE", "BASS"))),
    ], post=[
        dict(id="chorus", name="CHORUS", rim="#7C9BA6", skirt="#4B626B", ink="#3E5A66", size=(66, 116), knobs=P(three(T1, T2, 17.5), ("MIX", "RATE", "DEPTH"))),
        dict(id="delay", name="DELAY", rim="#C27A26", skirt="#7C4818", ink="#80470F", size=(141, 109),
             knobs=P([(-53, 24.5), (53, 24.5), (-53, 54.5), (-17.5, 54.5), (17.5, 54.5), (53, 54.5)], ("MIX", "FEEDBACK", "/lo", "TIME L", "TIME R", "/hi")),
             toggles=[(-26.5, 10.8, "", "", "SYNC", ""), (26.5, 10.8, "", "", "", "MODE")], screen=(0, 26.5, 76, 14), screen_colour="#626A5E", double=("ENGAGE", "TAP TEMPO"), foot=93.5, title=93.5),
        dict(id="reverb", name="REVERB", rim="#6B6B6B", skirt="#3C3C3C", ink="#3E3E3E", size=(87, 116),
             knobs=P([(-28, 19.5), (0, 19.5), (28, 19.5), (-28, 49), (28, 49)], ("MIX", "PRE DELAY", "DECAY", "/lo", "/hi"))),
    ]),
    "darkglass": dict(style="darkglass", gap=0.014, pre=[
        dict(id="comp", name="COMPRESSOR", top="#AFCB9C", base="#4E6340", ink="#2D3823", size=(66, 106.5), knobs=P(three(D1, D2, 18.2), ("COMP", "LEVEL", "BLEND"))),
        dict(id="autowah", name="AUTO-WAH", top="#BFA6CC", base="#66527A", ink="#3F3048", size=(66, 106.5), knobs=P(four(D1, D2, 18.2), ("SENSITIVITY", "RANGE", "ATTACK", "DECAY"))),
        dict(id="octaver", name="OCTAVER", top="#C6A77A", base="#7A5F38", ink="#4A3820", size=(66, 106.5), knobs=P(three(D1, D2, 18.2), ("OCTAVE 1", "OCTAVE 2", "DRY LEVEL"))),
        dict(id="fuzz", name="FUZZ", top="#97504F", base="#4C2322", ink="#F3E2DF", size=(66, 106.5), knobs=P(four(D1, D2, 18.2), ("GAIN", "LEVEL", "TONE", "MIX"))),
        dict(id="preamp", name="PREAMP", preamp=True, ink="#E8E8E8", size=(141, 105.5),
             knobs=P([(-46.6, 17.5), (-15.5, 17.5), (15.5, 17.5), (46.6, 17.5), (-46.6, 48), (-15.5, 48), (15.5, 48), (46.6, 48)], ("MASTER", "BLEND", "LEVEL", "DRIVE", "BASS", "LO MIDS", "HI MIDS", "TREBLE")),
             toggles=[(-31.2, 36, "ATTACK", "", "", ""), (-31.2, 59, "", "LO MIDS", "", "500|1K|250"), (31.2, 36, "GRUNT", "", "", ""), (31.2, 59, "", "HI MIDS", "", "1.5K|3K|750")],
             double=("DISTORTION", ""), foot=91.5, title=91.5),
    ], post=[
        dict(id="chorus", name="CHORUS", top="#B4CAD8", base="#566D7C", ink="#37434C", size=(66, 106.5), knobs=P(three(D1, D2, 18.2), ("RATE", "DEPTH", "MIX")), toggles=[(0, 14.0, "", "STEREO", "", "")]),
        dict(id="delay", name="DELAY", top="#A9606B", base="#5B2C34", ink="#FFFFFF", size=(139, 106.5),
             knobs=P([(-46.7, 21), (46.7, 21), (-46.7, 54.5), (-15.6, 54.5), (15.6, 54.5), (46.7, 54.5)], ("MIX", "FEEDBACK", "TONE", "TIME", "TAPE SAT", "TAPE MOD")),
             toggles=[(-22, 13, "SYNC", "", "", ""), (22, 13, "PING PONG", "", "", "")], screen=(0, 30.5, 60, 14), screen_colour="#788793", double=("ENGAGE", "TAP TEMPO"), foot=91.5, title=91.5),
    ]),
}
for _b in BOARDS.values():                  # sizes in metres for the code that lays the boards
    for _p in _b["pre"] + _b["post"]:
        _p["mm"] = _p["size"]
        _p["size"] = (_p["size"][0] * MM, _p["size"][1] * MM)


def at(sp, x, y):
    """A layout point (mm) in the pedal's own frame (m)."""
    return x * MM, sp["size"][1] / 2 - y * MM


def knob_spots(sp):
    return [at(sp, k["x"], k["y"]) for k in sp["knobs"]]


class Shapes:
    def __init__(self, RS):
        self.RS, self.group, self.pbr = RS, RS["group"], RS["pbr"]
        p = os.path.join(HERE, "fonts", "Roboto-Medium.ttf")
        self.font = next((f for f in bpy.data.fonts if f.filepath == p), None) or bpy.data.fonts.load(p)
        pbr = self.pbr
        self.chrome = pbr("pedal_chrome", (0.62, 0.62, 0.62), rough=0.16, metallic=1.0)
        self.satin_steel = pbr("pedal_steel", (0.55, 0.54, 0.52), rough=0.34, metallic=1.0)
        self.black = pbr("pedal_black", (0.016, 0.016, 0.017), rough=0.42)
        self.printed = {}
        self.hole = pbr("pedal_hole", (0.004, 0.004, 0.004), rough=0.7)

    # -------------------------------------------------------------- meshes
    def obj(self, name, verts, faces, m, loc=(0, 0, 0), rot=(0, 0, 0), smooth=38):
        me = bpy.data.meshes.new(name)
        me.from_pydata([tuple(v) for v in verts], [], faces)
        me.use_auto_smooth, me.auto_smooth_angle = True, radians(smooth)
        for f in me.polygons:
            f.use_smooth = True
        return self.RS["place"](bpy.data.objects.new(name, me), loc, rot, m)

    def rings(self, name, rings, m, loc=(0, 0, 0), rot=(0, 0, 0), smooth=38, bottom=True, top=True):
        """Rings of as many points each, counter-clockwise from above, lowest first."""
        n = len(rings[0])
        v = [p for r in rings for p in r]
        f = [(a * n + i, a * n + (i + 1) % n, (a + 1) * n + (i + 1) % n, (a + 1) * n + i) for a in range(len(rings) - 1) for i in range(n)]
        if bottom:
            f.append(tuple(range(n))[::-1])
        if top:
            f.append(tuple((len(rings) - 1) * n + i for i in range(n)))
        return self.obj(name, v, f, m, loc, rot, smooth)

    def slab(self, name, w, d, r, profile, m, loc=(0, 0, 0), rot=(0, 0, 0), seg=7, heel=1.0, **kw):
        """A rounded rectangle swept up a profile of (inset, z). heel: how much narrower the -Y end is."""
        out = []
        for inset, z in profile:
            hx, hy, q = w / 2 - inset, d / 2 - inset, max(r - inset, 0.0003)
            ring = []
            for cx, cy, a0 in ((1, 1, 0), (-1, 1, 90), (-1, -1, 180), (1, -1, 270)):
                for k in range(seg + 1):
                    a = radians(a0 + 90 * k / seg)
                    x, y = cx * (hx - q) + q * cos(a), cy * (hy - q) + q * sin(a)
                    ring.append((x * (1 + (heel - 1) * (0.5 - y / d)), y, z))
            out.append(ring)
        return self.rings(name, out, m, loc, rot, **kw)

    def lathe(self, name, profile, m, loc=(0, 0, 0), rot=(0, 0, 0), seg=32, flute=None, **kw):
        """A profile of (radius, z) turned about Z. flute(angle, radius, z) -> radius, for ribs."""
        g = flute or (lambda a, r, z: r)
        return self.rings(name, [[(g(2 * pi * i / seg, r, z) * cos(2 * pi * i / seg), g(2 * pi * i / seg, r, z) * sin(2 * pi * i / seg), z) for i in range(seg)] for r, z in profile],
                          m, loc, rot, **kw)

    @staticmethod
    def edge(r, z0, z1, n=4, foot=0.0):
        """A box's profile with its top edge rounded by r (and its foot by a little)."""
        p = [(foot, z0), (0.0, z0 + foot)] if foot else [(0.0, z0)]
        return p + [(r - r * cos(radians(90 * k / n)), z1 - r + r * sin(radians(90 * k / n))) for k in range(n + 1)]

    # -------------------------------------------------------------- materials
    def brushed(self, name, colour, rough, along="X", metallic=0.45, grain=0.07):
        """Satin metal with very fine straight brushing; pale under any light because only part of it is mirror."""
        if name in bpy.data.materials:
            return bpy.data.materials[name]
        m = self.pbr(name, colour, rough=rough, metallic=metallic, spec=0.4)
        m["lr_fine"] = [*colour, 1.0 if along == "X" else 0.0]          # (the live room's export: a colour on one shared picture of the brushing)
        nt = m.node_tree
        b = nt.nodes["Principled BSDF"]
        co = nt.nodes.new("ShaderNodeTexCoord")
        mp = nt.nodes.new("ShaderNodeMapping")
        mp.inputs["Scale"].default_value = (60, 5200, 1) if along == "X" else (5200, 60, 1)
        nz = nt.nodes.new("ShaderNodeTexNoise")
        nz.inputs["Detail"].default_value, nz.inputs["Scale"].default_value = 3.0, 1.0
        mix = nt.nodes.new("ShaderNodeMapRange")
        mix.inputs["From Min"].default_value, mix.inputs["From Max"].default_value = 0.3, 0.7
        mix.inputs["To Min"].default_value, mix.inputs["To Max"].default_value = 1.0 - grain, 1.0 + grain
        mul = nt.nodes.new("ShaderNodeMixRGB")
        mul.blend_type = "MULTIPLY"
        mul.inputs[0].default_value = 1.0
        mul.inputs[1].default_value = (*colour, 1)
        rr = nt.nodes.new("ShaderNodeMapRange")
        rr.inputs["To Min"].default_value, rr.inputs["To Max"].default_value = rough - 0.05, rough + 0.08
        nt.links.new(co.outputs["Object"], mp.inputs[0])
        nt.links.new(mp.outputs[0], nz.inputs["Vector"])
        nt.links.new(nz.outputs["Fac"], mix.inputs["Value"])
        nt.links.new(nz.outputs["Fac"], rr.inputs["Value"])
        nt.links.new(mix.outputs[0], mul.inputs[2])
        nt.links.new(mul.outputs[0], b.inputs["Base Color"])
        nt.links.new(rr.outputs[0], b.inputs["Roughness"])
        return m

    # -------------------------------------------------------------- printed words and signs
    def begin_print(self, sp):
        """Starts a pedal's print. self.printed[pedal] lists every word and sign with its box, in the layout's millimetres
        (the box's middle from the pedal's middle and from its far edge) and what it belongs to."""
        self.words, self.of, self.depth = ([], []), "", sp["size"][1]
        self.boxes = self.printed[sp["id"]] = []

    def box(self, word, pts, cap):
        xs, ys = [p[0] / MM for p in pts], [(self.depth / 2 - p[1]) / MM for p in pts]
        self.boxes.append(dict(word=word, of=self.of, x=round((min(xs) + max(xs)) / 2, 2), y=round((min(ys) + max(ys)) / 2, 2),
                               w=round(max(xs) - min(xs), 2), h=round(max(ys) - min(ys), 2), cap=round(cap, 2)))

    def add(self, verts, faces):
        v, f = self.words
        b = len(v)
        v += verts
        f += [tuple(b + i for i in q) for q in faces]

    def text(self, s, x, y, cap, align="CENTER", widest=None, turn=0.0, spaced=1.06):
        """A word, its capitals' middle at (x, y) metres; cap is the capitals' height in mm."""
        if not s:
            return
        cu = bpy.data.curves.new("w", "FONT")
        cu.body, cu.font, cu.size = s, self.font, cap * MM / 0.711
        cu.align_x, cu.resolution_u, cu.fill_mode = align, 2 if cap < 3 else 4, "FRONT"
        cu.space_character = spaced
        o = bpy.data.objects.new("w", cu)
        me = o.to_mesh()
        co = [(v.co.x, v.co.y - cap * MM / 2) for v in me.vertices]
        k = 1.0
        if widest and co:
            wd = max(c[0] for c in co) - min(c[0] for c in co)
            k = min(1.0, widest * MM / wd)
            co = [(a * k, b * k) for a, b in co]
        if self.of != "scale":
            self.box(s, [(x + a, y + b) for a, b in co], cap * k)
        ca, sa = cos(turn), sin(turn)
        self.add([(x + a * ca - b * sa, y + a * sa + b * ca, 0.0) for a, b in co], [tuple(f.vertices) for f in me.polygons])
        o.to_mesh_clear()
        bpy.data.objects.remove(o)
        bpy.data.curves.remove(cu)

    def stroke(self, pts, w):
        """A line of width w through points (m), as flat quads."""
        for (x0, y0), (x1, y1) in zip(pts, pts[1:]):
            L = math.hypot(x1 - x0, y1 - y0)
            ux, uy = (x1 - x0) / L, (y1 - y0) / L
            e = w * 0.7
            a, b, nx, ny = (x0 - ux * e * .5, y0 - uy * e * .5), (x1 + ux * e * .5, y1 + uy * e * .5), -uy * w / 2, ux * w / 2
            self.add([(a[0] - nx, a[1] - ny, 0), (b[0] - nx, b[1] - ny, 0), (b[0] + nx, b[1] + ny, 0), (a[0] + nx, a[1] + ny, 0)], [(0, 1, 2, 3)])

    def disc(self, x, y, r, n=8):
        self.add([(x + r * cos(2 * pi * i / n), y + r * sin(2 * pi * i / n), 0) for i in range(n)], [tuple(range(n))])

    def label(self, s, x, y, cap, **kw):
        u = cap * MM * .8
        if s.startswith("/"):
            self.box({"/lo": "(low cut)", "/hi": "(high cut)", "/shelf": "(shelf)", "/flat": "(flat)"}[s], [(x - 2.3 * u, y - .65 * u), (x + 2.3 * u, y + .65 * u)], cap * .8)
        if s == "/lo":
            self.stroke([(x - 2.3 * u, y - u * .5), (x - 1.1 * u, y + u * .5), (x + 2.3 * u, y + u * .5)], u * .3)
        elif s == "/hi":
            self.stroke([(x - 2.3 * u, y + u * .5), (x + 1.1 * u, y + u * .5), (x + 2.3 * u, y - u * .5)], u * .3)
        elif s == "/shelf":
            self.stroke([(x - 1.7 * u, y - u * .45), (x - .6 * u, y - u * .45), (x + .6 * u, y + u * .45), (x + 1.7 * u, y + u * .45)], u * .28)
        elif s == "/flat":
            self.stroke([(x - 1.7 * u, y), (x + 1.7 * u, y)], u * .28)
        else:
            self.text(s, x, y, cap, **kw)

    def end_print(self, colour, z):
        v, f = self.words
        if f:
            m = self.pbr("pedal_ink_" + colour.strip("#").lower(), lin(colour), rough=0.5, spec=0.3)
            self.obj("pedal_print", v, f, m, (0, 0, z + 0.00012))

    # -------------------------------------------------------------- knobs (each its own group, pivot on its axis)
    def chicken_head(self, x, y, z, turn):
        """Tone King: a domed round skirt with the pointer moulded across it, a narrow tip, a broad squared tail. Ivory."""
        m = self.pbr("knob_ivory", lin("#E3DDC6"), rough=0.34, spec=0.45, clearcoat=0.25)
        dark = self.pbr("knob_mark_dark", (0.012, 0.012, 0.012), rough=0.5)
        with self.group("pedal_knob", (x, y, z), (0, 0, turn)):
            R = 6.2 * MM
            self.lathe("skirt", [(R, 0.0002), (R, 0.0016), (R * .96, 0.0026), (R * .80, 0.0048), (R * .55, 0.0066), (R * .2, 0.0074)], m, seg=36)
            # the pointer, from tail to tip: (y mm, half width at the foot, at the top, top height, foot height)
            rows = [(-10.6, 3.2, 2.5, 8.6, .6), (-10.2, 3.5, 2.75, 9.5, .5), (-7.5, 3.4, 2.5, 10.2, .5), (-3.0, 3.1, 2.1, 10.6, 1.0), (1.0, 2.7, 1.75, 10.6, 1.6),
                    (4.5, 2.0, 1.25, 10.1, 2.2), (7.5, 1.35, .85, 9.2, 2.8), (9.6, .95, .62, 8.2, 3.2), (9.9, .75, .5, 7.8, 3.4)]
            ring = lambda r: [(sx * MM, r[0] * MM, sz * MM) for sx, sz in
                              ((-r[1], r[4]), (r[1], r[4]), (r[2] * 1.06, r[3] - .7), (r[2] * .78, r[3] - .12), (r[2] * .30, r[3]), (r[2] * .2, r[3] - .18), (-r[2] * .2, r[3] - .18),
                               (-r[2] * .30, r[3]), (-r[2] * .78, r[3] - .12), (-r[2] * 1.06, r[3] - .7))]
            rr = [ring(r) for r in rows]
            n = len(rr[0])
            v = [p for r in rr for p in r]
            f = [(a * n + i, (a + 1) * n + i, (a + 1) * n + (i + 1) % n, a * n + (i + 1) % n) for a in range(len(rr) - 1) for i in range(n)]
            f += [tuple(range(n)), tuple((len(rr) - 1) * n + i for i in range(n))[::-1]]
            self.obj("pointer", v, f, m, smooth=32)
            h = lambda yy: np.interp(yy, [r[0] for r in rows], [r[3] for r in rows]) + .06
            q = [(sx * .3 * MM, yy * MM, h(yy) * MM) for yy in (5.4, 7.5, 9.5) for sx in (-1, 1)]
            self.obj("mark", q, [(0, 1, 3, 2), (2, 3, 5, 4)], dark)

    def fluted(self, x, y, z, turn):
        """Nolly: a dark grey knob, wide ribbed skirt, smaller dished cap with a white dot at its edge."""
        m = self.pbr("knob_grey", lin("#4A4946"), rough=0.42, spec=0.5, metallic=0.25)
        cap = self.pbr("knob_grey_cap", lin("#83817C"), rough=0.40, spec=0.45, metallic=0.5)
        dot = self.pbr("knob_mark_white", (0.86, 0.86, 0.84), rough=0.45)
        with self.group("pedal_knob", (x, y, z), (0, 0, turn)):
            ribs, seg = 15, 60

            def flute(a, r, zz):
                if not 0.0022 < zz < 0.0122:
                    return r
                t = (a * ribs / (2 * pi)) % 1.0
                return r + 0.00062 * max(0.0, 1 - (abs(t - 0.5) / 0.30) ** 2)
            self.lathe("skirt", [(8.5 * MM, 0.0002), (8.5 * MM, 0.0014), (8.25 * MM, 0.0021), (7.75 * MM, 0.0025), (7.2 * MM, 0.0080), (6.75 * MM, 0.0120), (6.6 * MM, 0.0124)], m, seg=seg, flute=flute, smooth=50)
            self.lathe("cap", [(6.6 * MM, 0.0122), (6.6 * MM, 0.0130), (6.35 * MM, 0.0135), (6.0 * MM, 0.0135), (4.6 * MM, 0.0130), (2.4 * MM, 0.01275), (.3 * MM, 0.0127)], cap, seg=44, bottom=False)
            self.lathe("mark", [(.62 * MM, 0.0), (.55 * MM, 0.00022)], dot, (0, 5.15 * MM, 0.01325), seg=12, bottom=False)

    def barred(self, x, y, z, turn):
        """Darkglass: a glossy black round knob with a flat grip standing across it and a white line on the grip."""
        m = self.pbr("knob_gloss_black", (0.010, 0.010, 0.011), rough=0.20, spec=0.6)
        g = self.pbr("knob_grip_black", (0.020, 0.020, 0.023), rough=0.38, spec=0.5)
        w = self.pbr("knob_mark_white", (0.86, 0.86, 0.84), rough=0.45)
        with self.group("pedal_knob", (x, y, z), (0, 0, turn)):
            R, hw = 8.3 * MM, 3.3 * MM
            self.lathe("skirt", [(R, 0.0002), (R, 0.0050), (R * .97, 0.0062), (R * .86, 0.0070), (R * .5, 0.0074)], m, seg=40)

            def outline(inset, z1):
                r, h = R * .985 - inset, hw - inset
                a = math.asin(min(1.0, h / r))
                up = [(r * sin(a - 2 * a * k / 6), r * cos(a - 2 * a * k / 6), z1) for k in range(7)]           # far end, right to left
                return up + [(-px, -py, pz) for px, py, pz in up]
            self.rings("grip", [outline(0, 0.004), outline(0, 0.0128), outline(.00025, 0.0134), outline(.0007, 0.0136)], g, smooth=30)
            self.obj("mark", [(-.00045, .0020, .01366), (.00045, .0020, .01366), (.00045, R * .985 - .0007, .01366), (-.00045, R * .985 - .0007, .01366)], [(0, 1, 2, 3)], w)

    # -------------------------------------------------------------- switches, lamps, screens, jacks
    def nut(self, r, h, z, m, turn=0.0):
        self.lathe("nut", [(r, z), (r, z + h * .8), (r * .9, z + h)], m, rot=(0, 0, turn), seg=6, smooth=20)

    def footswitch(self, x, y, z, dark=False):
        with self.group("footswitch_fixed", (x, y, z)):
            self.lathe("washer", [(7.9 * MM, 0.0), (7.9 * MM, 0.0007), (7.6 * MM, 0.0009)], self.satin_steel, seg=32)
            self.nut(9.0 * MM, 0.0034, 0.0009, self.chrome, 0.3)
            self.lathe("collar", [(6.2 * MM, 0.004), (6.2 * MM, 0.0062), (5.9 * MM, 0.0066)], self.chrome, seg=32)
        with self.group("pedal_footswitch", (x, y, z)):
            self.lathe("button", [(5.4 * MM, 0.006), (5.4 * MM, 0.0122), (5.15 * MM, 0.0130), (4.5 * MM, 0.0134), (2.5 * MM, 0.01355)], self.pbr("switch_black", (0.014, 0.014, 0.015), rough=0.35) if dark else self.satin_steel, seg=36)

    def lamp(self, x, y, z, colour):
        with self.group("lamp_fixed", (x, y, z)):
            self.lathe("bezel", [(2.1 * MM, 0.0), (2.1 * MM, 0.0006), (1.75 * MM, 0.0009), (1.5 * MM, 0.0005)], self.chrome, seg=20, top=False)
        with self.group("pedal_lamp", (x, y, z)):
            self.lathe("lens", [(1.55 * MM, 0.0002), (1.5 * MM, 0.0007), (1.1 * MM, 0.0012), (.5 * MM, 0.0014)], self.pbr("lamp_off_%.2f_%.2f_%.2f" % colour, tuple(c * .10 for c in colour), rough=0.08, spec=0.8), seg=16)

    def toggle(self, x, y, z):
        with self.group("toggle_fixed", (x, y, z)):
            self.lathe("washer", [(4.3 * MM, 0.0), (4.3 * MM, 0.0004)], self.satin_steel, seg=20)
            self.nut(3.9 * MM, 0.0017, 0.0004, self.satin_steel, 0.2)
            self.lathe("throat", [(2.6 * MM, 0.002), (2.6 * MM, 0.0032), (2.1 * MM, 0.0035)], self.chrome, seg=18)
            self.lathe("socket", [(1.9 * MM, 0.0034), (1.8 * MM, 0.00355)], self.hole, seg=16)
        with self.group("pedal_toggle", (x, y, z), (radians(-17), 0, 0)):          # the bat alone: thin at the pivot, fat at the end, leaning
            self.lathe("bat", [(.75 * MM, 0.0030), (.95 * MM, 0.0070), (1.35 * MM, 0.0118), (1.3 * MM, 0.0128), (.8 * MM, 0.0135)], self.chrome, seg=14)

    def screen(self, x, y, z, w, d, colour):
        bez = self.pbr("screen_frame", (0.010, 0.010, 0.011), rough=0.3, spec=0.6)
        self.slab("screen_frame", w + .0022, d + .0022, .0016, [(0, 0), (.0002, .0005), (.0006, .0006)], bez, (x, y, z), seg=3)
        self.slab("screen_glass", w, d, .0008, [(0, .0005), (0, .0007)], self.pbr("screen_%.2f_%.2f_%.2f" % colour, colour, rough=0.12, spec=0.6), (x, y, z), seg=2)

    def back_jack(self, x, y, z, kind):
        self.RS["cyl"](0.0074, 0.0022, (x, y + 0.0011, z), (radians(-90), 0, 0), self.chrome, seg=6)
        self.RS["cyl"](0.0056, 0.005, (x, y + 0.0030, z), (radians(-90), 0, 0), self.chrome, seg=16)
        import pedals
        return pedals.marker(self.RS, "pedal_" + kind, (x, y + 0.006, z), (radians(-90), 0, 0))

    def side_plug(self, sx, x, y, z, kind):
        """Nolly: a jack in the pedal's side with a flat black angle plug in it, its lead leaving toward the back."""
        with self.group("plug_" + kind, (x, y, z)):
            self.slab("plug", .0092, .0150, .0022, self.edge(.0016, -.0065, .0065, 3, .001), self.black, (sx * .0048, 0, 0), seg=3)
            for k in range(3):
                self.RS["box"]((.0012, .0155, .0135), (sx * (.0024 + k * .0024), 0, 0), m=self.black, bev=.0004)
            self.RS["cyl"](.0034, .0040, (sx * .0048, .0090, 0), (radians(-90), 0, 0), self.black, r2=.0028, seg=14)
            import pedals
            return pedals.marker(self.RS, "pedal_" + kind, (sx * .0048, .0108, 0), (radians(-90), 0, 0))

    # -------------------------------------------------------------- a pedal
    def pedal(self, style, sp, i, model=None):
        w, d = sp["size"]
        ink = sp["ink"]
        if style == "nolly":
            h, lamp = 0.046, (0.46, 0.30, 0.95)
            key = sp["top"].strip("#").lower()
            base = self.pbr("nolly_base_" + key, tuple(.028 + .07 * c for c in lin(sp["top"])), rough=0.45, metallic=0.3)
            self.slab("pedal_base", w, d, .0045, self.edge(.0004, .002, h - .0122, 1, .0012), base)
            self.slab("pedal_body", w, d, .0045, self.edge(.0016, h - .0118, h, 3), self.brushed("nolly_top_" + key, lin(sp["top"]), 0.36, along="Y", metallic=0.35, grain=0.05), bottom=False)
        elif style == "toneking":
            h, lamp = 0.048, (0.72, 0.84, 1.0)
            key = sp["rim"].strip("#").lower()
            paint = self.pbr("tk_paint_" + key, lin(sp["rim"]), rough=0.33, metallic=0.35, clearcoat=0.35, cc_rough=0.15)
            # one painted casting with a soft rim standing round the plate
            self.slab("pedal_body", w, d, .0095, [(.0012, .002), (0, .0032), (0, h - .0030), (.0003, h - .0016), (.0011, h - .0004), (.0020, h), (.0027, h - .0003), (.0030, h - .0010)], paint, seg=10)
            self.slab("pedal_plate", w - .0060, d - .0060, .0066, [(0, h - .0012), (.0002, h - .0005), (.0004, h - .0004)], self.brushed("tk_plate", lin("#CFCECB"), 0.36, metallic=0.35, grain=0.045), seg=10, bottom=False)
            self.slab("pedal_gap", w - .0056, d - .0056, .0068, [(0, h - .0012), (0, h - .00095)], self.hole, seg=10, bottom=False)
            h -= .0004
        elif sp.get("preamp"):
            h, lamp = 0.050, (0.45, 0.62, 1.0)
            silver = model != "b7k"
            ink = "#262528" if silver else ink
            self.slab("pedal_body", w, d, .0055, self.edge(.0026, .002, h, 5, .001), self.pbr("dg_polished", (0.60, 0.59, 0.60), rough=0.17, metallic=0.95), seg=8)
            face = self.brushed("dg_face_silver", lin("#C4C2C4"), 0.36, metallic=0.4, grain=0.04) if silver else self.pbr("dg_face_black", lin("#3D3B3E"), rough=0.48, metallic=0.2)
            self.slab("pedal_plate", w - .0076, d - .0076, .0026, [(0, h - .0003), (0, h + .0003), (.0003, h + .0005)], face, seg=4, bottom=False, smooth=30)   # (30: its flat face shaded flat, not as one with its edge)
            h += .0005
        else:
            h, lamp = 0.046, (0.45, 0.62, 1.0)
            key = sp["top"].strip("#").lower()
            self.slab("pedal_base", w, d, .0044, self.edge(.0004, .002, h - .0112, 1, .0012), self.pbr("dg_base_" + key, lin(sp["base"]), rough=0.55))
            self.slab("pedal_body", w, d, .0044, self.edge(.0022, h - .0108, h, 5), self.pbr("dg_top_" + key, lin(sp["top"]), rough=0.50, spec=0.35), seg=8, bottom=False)
        for sx in (-1, 1):                                     # feet
            for sy in (-1, 1):
                self.RS["cyl"](.005, .002, (sx * (w / 2 - .010), sy * (d / 2 - .010), .001), m=self.black, seg=12)
        A = lambda x, y: at(sp, x, y)
        self.begin_print(sp)
        small = {"nolly": 2.4, "toneking": 2.35 if "double" in sp else 2.5, "darkglass": 2.3}[style]      # (read in every window, Design/03-stage.md R16)
        top_row = min(k["y"] for k in sp["knobs"])
        for k, kn in enumerate(sp["knobs"]):
            x, y = A(kn["x"], kn["y"])
            self.of = "knob %d" % k
            {"nolly": self.fluted, "toneking": self.chicken_head, "darkglass": self.barred}[style](x, y, h, radians(-130 + (k * 97 + i * 53) % 260))
            ang = lambda t: radians(90 + 150 - 300 * t)                # a knob's sweep: 7 o'clock to 5 o'clock
            if style == "nolly":
                for j in range(23):
                    a = ang(j / 22)
                    self.disc(x + .0103 * cos(a), y + .0103 * sin(a), .00024 if j % 11 else .00036, 6)
                up = kn["y"] == top_row or "double" in sp                  # (the double one has every name above its knob, as in the plugin)
                self.label(kn["name"], x, y + ((.0130 if kn["y"] == top_row else .0126) if up else -.0130), small, widest=20)
            elif style == "toneking":
                self.of = "scale"
                for j in range(11):
                    a = ang(j / 10)
                    self.stroke([(x + .0090 * cos(a), y + .0090 * sin(a)), (x + .0099 * cos(a), y + .0099 * sin(a))], .00026)
                    self.text(str(j), x + .0113 * cos(a), y + .0114 * sin(a), 1.45)
                arc = [(x + .0090 * cos(ang(t / 40)), y + .0090 * sin(ang(t / 40))) for t in range(41)]
                self.stroke(arc, .00022)
                self.of = "knob %d" % k
                self.label(kn["name"], x, y - (.0151 if kn["name"].startswith("/") else .0139), small, widest=24)
            else:
                for j in range(11):
                    a = ang(j / 10)
                    self.stroke([(x + .0094 * cos(a), y + .0094 * sin(a)), (x + .0101 * cos(a), y + .0101 * sin(a))], .00026)
                self.label(kn["name"], x, y - .0122, small, widest=21)
        for k, (tx, ty, up, down, left, right) in enumerate(sp.get("toggles", [])):
            x, y = A(tx, ty)
            self.of = "toggle %d" % k
            self.toggle(x, y, h)
            g = .0084 if style == "nolly" and "double" in sp else .0078
            self.label(up, x, y + g, small)                # (a name above, its signs or words below or beside)
            self.label(down, x, y - .0078, small)
            self.text(left, x - .0062, y, small, align="RIGHT")
            for n, t in enumerate(right.split("|")):                       # ("a|b|c": a switch's three positions, top to bottom, in small print)
                many = "|" in right
                self.text(t, x + (.0060 if many else .0062), y + ((1 - n) * .0026 if many else 0), 1.55 if many else small, align="LEFT")
        if "screen" in sp:
            sx_, sy_, sw, sd = sp["screen"]
            self.screen(*A(sx_, sy_), h, sw * MM, sd * MM, lin(sp.get("screen_colour", "#3F4A46")))
        dm = sp["mm"][1]
        if "double" in sp:
            span = {"nolly": 43.5, "toneking": 54.0, "darkglass": 47.0}[style]
            for k, (sx, nm) in enumerate(zip((-1, 1), sp["double"])):
                x, y = A(sx * span, sp["foot"])
                self.footswitch(x, y, h, dark=k == 1 and not sp.get("preamp"))                # (tap tempo has a black cap: it does nothing yet)
                lx, ly = A(sx * span, sp["foot"] - 19) if sp.get("preamp") else A(sx * (span - 12.5), sp["foot"])
                self.lamp(lx, ly, h, lamp)
                self.of = "footswitch %d" % k
                self.label(nm, x, y + .0115, small, widest=24)
            self.of = "pedal"
            self.text(sp["name"], *A(0, sp["title"]), 5.2 if style == "nolly" else 4.6, widest=50, spaced=1.3 if style == "nolly" else 1.06)
        else:
            foot = {"nolly": 97.0, "toneking": 94.5, "darkglass": 84.0}[style]
            x, y = A(0, foot)
            self.footswitch(x, y, h)
            self.of = "pedal"
            lx, ly = {"nolly": A(0, 61.5), "toneking": A(14.5, foot), "darkglass": A(-14.5, foot)}[style]
            self.lamp(lx, ly, h, lamp)
            self.text(sp["name"], *A(0, {"nolly": 76.5, "toneking": 76.0, "darkglass": 69.0}[style]), {"nolly": 5.6, "toneking": 4.4, "darkglass": 4.0}[style], widest=w / MM - 11, spaced=1.3 if style == "nolly" else 1.06)
        if style == "nolly":
            jy = .66 * dm if "double" in sp else 82.0
            for sx in (-1, 1):                                  # the way the sound goes
                x, y = A(sx * (w / MM / 2 - 5.2), jy + (-4 if "double" in sp else 5))
                self.add([(x - .0009, y - .0010, 0), (x + .0010, y, 0), (x - .0009, y + .0010, 0)], [(0, 1, 2)])
        self.end_print(ink, h)
        if style == "nolly":
            jacks = [self.side_plug(sx, sx * w / 2, A(0, jy)[1], h * .5, nm) for sx, nm in ((-1, "in"), (1, "out"))]
        else:
            jacks = [self.back_jack(sx * (w / 2 - .016), d / 2, h * .5, nm) for sx, nm in ((-1, "in"), (1, "out"))]
        return w, d, h, jacks

    def wah(self, i):
        """Tone King's wah: a long black rocker with rounded ends, narrower at the heel, a dark rubber tread and a pivot pin a side."""
        w, d = .101, .246
        frame = self.pbr("wah_frame", lin("#555553"), rough=0.36, metallic=0.55)
        self.slab("wah_base", w, d, .0115, self.edge(.004, .002, .036, 4, .001), frame, seg=8, heel=.84)
        with self.group("treadle", (0, 0, .050), (radians(-6), 0, 0)):
            self.slab("treadle_plate", w - .002, d - .006, .0110, self.edge(.0035, -.010, .004, 4, .002), frame, seg=8, heel=.84)
            self.slab("treadle_tread", w - .0155, d - .0185, .0085, self.edge(.0007, .003, .0062, 2), self.rubber(), seg=8, heel=.84)
        for sx in (-1, 1):
            x = sx * (w / 2 * .92 + .001)
            self.lathe("pivot", [(.0085, 0), (.0085, .0022), (.0072, .0034), (.003, .0036)], self.chrome, (x, 0, .044), (0, radians(90 * sx), 0), seg=24)
        return [self.back_jack(sx * .03, d / 2, .022, nm) for sx, nm in ((-1, "in"), (1, "out"))]

    def rubber(self):
        if "wah_tread" in bpy.data.materials:
            return bpy.data.materials["wah_tread"]
        m = self.pbr("wah_tread", lin("#3C3C3B"), rough=0.82, spec=0.3)
        m["lr_tread"] = True
        nt = m.node_tree
        nz, bp = nt.nodes.new("ShaderNodeTexNoise"), nt.nodes.new("ShaderNodeBump")
        co = nt.nodes.new("ShaderNodeTexCoord")
        nz.inputs["Scale"].default_value = 900.0
        bp.inputs["Strength"].default_value, bp.inputs["Distance"].default_value = .5, .0004
        nt.links.new(co.outputs["Object"], nz.inputs["Vector"])
        nt.links.new(nz.outputs["Fac"], bp.inputs["Height"])
        nt.links.new(bp.outputs["Normal"], nt.nodes["Principled BSDF"].inputs["Normal"])
        return m

"""Room styles (owner, 2026-12-16: "all of these rooms have the same color scheme and style"): the Small and Solo rooms
re-dressed after real studios' materials (docs/competitive-research.md, "Room styles from real studios"), as MOCK-UPS for
the owner to choose from. Only the shell, its treatment, the floor, the rug, the light fittings and the light's colour
change; the room's size, camera, places, storage and stools are the room file's own, untouched.

    LIVEROOM_ROOM_STYLE=<name>   picks R["styles"][<name>] of the room file (art/build_room.py merges its "room" block
                                 into the room before the build; art/solo_room.py calls apply() once it is furnished)

Styles: brick (painted brick and concrete loft), adobe (lime plaster, grey vigas, quarry tile), tile (glazed tile
chamber), stone (rough-coursed stone, plaster ceiling). Every surface is procedural or one of the CC0 scans already on
disk (Assets/room/white_plaster_02, build-art/lookdev/polyhaven); no studio's name, sign or fitting design is copied.
Imports bpy: a build tool in art/, never part of the app.
"""
import bpy, bmesh, math, os, random
from math import radians, pi, sin, cos
from mathutils import Vector

HERE = os.path.dirname(os.path.abspath(__file__))
REPO = os.path.dirname(HERE)
PLASTER = os.path.join(REPO, "Assets", "room", "white_plaster_02")
POLY = os.path.join(REPO, "build-art", "lookdev", "polyhaven")

KELVIN = {1900: (1.0, 0.47, 0.16), 2400: (1.0, 0.58, 0.28), 2700: (1.0, 0.64, 0.33), 3000: (1.0, 0.70, 0.42),
          3200: (1.0, 0.73, 0.47), 3500: (1.0, 0.77, 0.55), 4000: (1.0, 0.82, 0.64), 4500: (1.0, 0.87, 0.74),
          5600: (1.0, 0.95, 0.90), 6500: (0.94, 0.96, 1.0)}


def kelvin(k):
    return KELVIN[min(KELVIN, key=lambda x: abs(x - k))]


def name():
    return os.environ.get("LIVEROOM_ROOM_STYLE", "")


def chosen(R):
    """The room file's style block for LIVEROOM_ROOM_STYLE, or None."""
    return (R.get("styles") or {}).get(name())


# ============================================================================ node helpers
class N:
    """A node material built by hand: N(name) clears it and gives a Principled BSDF wired to the output."""

    def __init__(self, nm):
        m = bpy.data.materials.get(nm) or bpy.data.materials.new(nm)
        m.use_nodes = True
        self.m, self.nt = m, m.node_tree
        self.nt.nodes.clear()
        self.out = self.new("ShaderNodeOutputMaterial")
        self.b = self.new("ShaderNodeBsdfPrincipled")
        self.link(self.b.outputs["BSDF"], self.out.inputs["Surface"])
        self._geo = None

    def new(self, kind, **props):
        n = self.nt.nodes.new(kind)
        for k, v in props.items():
            setattr(n, k, v)
        return n

    def link(self, a, b):
        self.nt.links.new(a, b)

    def put(self, sock, v):
        """v: a number, a colour tuple or an output socket."""
        if hasattr(v, "is_output"):
            self.link(v, sock)
        elif isinstance(v, (tuple, list)):
            sock.default_value = (*v, 1) if len(v) == 3 and len(sock.default_value) == 4 else v
        else:
            sock.default_value = v

    def geo(self):
        if self._geo is None:
            self._geo = self.new("ShaderNodeNewGeometry")
        return self._geo

    def pos(self):
        return self.geo().outputs["Position"]

    def xyz(self, v=None):
        s = self.new("ShaderNodeSeparateXYZ")
        self.link(v or self.pos(), s.inputs[0])
        return s.outputs

    def vec(self, x, y, z=0.0):
        c = self.new("ShaderNodeCombineXYZ")
        for i, v in enumerate((x, y, z)):
            self.put(c.inputs[i], v)
        return c.outputs[0]

    def wall_uv(self):
        """Along the wall (world X + Y: one of them is constant on any wall, so a box's faces all take it) and up (Z)."""
        p = self.xyz()
        return self.vec(self.op("ADD", p[0], p[1]), p[2])

    def floor_uv(self):
        p = self.xyz()
        return self.vec(p[0], p[1])

    def op(self, kind, a, b=0.0, c=None):
        n = self.new("ShaderNodeMath", operation=kind)
        self.put(n.inputs[0], a)
        self.put(n.inputs[1], b)
        if c is not None:
            self.put(n.inputs[2], c)
        return n.outputs[0]

    def smooth(self, x, a, b):
        """0 below a, 1 above b, a smooth step between."""
        n = self.new("ShaderNodeMapRange", interpolation_type="SMOOTHSTEP")
        self.put(n.inputs["Value"], x)
        n.inputs["From Min"].default_value, n.inputs["From Max"].default_value = a, b
        return n.outputs["Result"]

    def vop(self, kind, a, b=None, scale=None):
        n = self.new("ShaderNodeVectorMath", operation=kind)
        self.put(n.inputs[0], a)
        if b is not None:
            self.put(n.inputs[1], b)
        if scale is not None:
            self.put(n.inputs["Scale"], scale)
        return n.outputs[0]

    def noise(self, v, scale, detail=4.0, rough=0.55, dims="3D", w=0.0, distort=0.0):
        n = self.new("ShaderNodeTexNoise", noise_dimensions=dims)
        self.link(v, n.inputs["Vector"])
        n.inputs["Scale"].default_value, n.inputs["Detail"].default_value = scale, detail
        n.inputs["Roughness"].default_value, n.inputs["Distortion"].default_value = rough, distort
        if dims == "4D":
            n.inputs["W"].default_value = w
        return n.outputs

    def ramp(self, fac, stops, interp="LINEAR"):
        r = self.new("ShaderNodeValToRGB")
        r.color_ramp.interpolation = interp
        el = r.color_ramp.elements
        el[0].position, el[0].color = stops[0][0], (*stops[0][1], 1)
        el[1].position, el[1].color = stops[-1][0], (*stops[-1][1], 1)
        for p, c in stops[1:-1]:
            e = el.new(p)
            e.color = (*c, 1)
        self.put(r.inputs["Fac"], fac)
        return r.outputs["Color"]

    def mix(self, fac, a, b, blend="MIX"):
        n = self.new("ShaderNodeMixRGB", blend_type=blend)
        self.put(n.inputs["Fac"], fac)
        self.put(n.inputs["Color1"], a)
        self.put(n.inputs["Color2"], b)
        return n.outputs["Color"]

    def bw(self, c):
        n = self.new("ShaderNodeRGBToBW")
        self.link(c, n.inputs[0])
        return n.outputs[0]

    def brick(self, v, w, h, mortar, offset=0.5, freq=2, squash=1.0, sqfreq=2, c1=(0.4, 0.4, 0.4), c2=(0.6, 0.6, 0.6),
              smooth=0.1, bias=0.0):
        n = self.new("ShaderNodeTexBrick", offset=offset, offset_frequency=freq, squash=squash, squash_frequency=sqfreq)
        self.link(v, n.inputs["Vector"])
        n.inputs["Scale"].default_value = 1.0
        n.inputs["Brick Width"].default_value, n.inputs["Row Height"].default_value = w, h
        n.inputs["Mortar Size"].default_value, n.inputs["Mortar Smooth"].default_value = mortar, smooth
        n.inputs["Bias"].default_value = bias
        n.inputs["Color1"].default_value, n.inputs["Color2"].default_value = (*c1, 1), (*c2, 1)
        return n.outputs            # Color (a random grey per brick, between c1 and c2), Fac (1 in the mortar)

    def voronoi(self, v, scale, feature="F1", rand=1.0, metric="EUCLIDEAN"):
        n = self.new("ShaderNodeTexVoronoi", feature=feature, distance=metric, voronoi_dimensions="3D")
        self.link(v, n.inputs["Vector"])
        n.inputs["Scale"].default_value, n.inputs["Randomness"].default_value = scale, rand
        return n.outputs

    def image(self, path, v, colour=True, scale=1.0):
        im = bpy.data.images.get(os.path.basename(path) + ("" if colour else "~nc"))
        if im is None:
            im = bpy.data.images.load(path)
            im.name = os.path.basename(path) + ("" if colour else "~nc")
            if not colour:
                im.colorspace_settings.name = "Non-Color"
        t = self.new("ShaderNodeTexImage")
        t.image = im
        t.interpolation = "Cubic"
        self.link(self.vop("SCALE", v, scale=scale) if scale != 1.0 else v, t.inputs["Vector"])
        return t.outputs["Color"]

    def bump(self, height, strength=0.3, distance=0.002, normal=None):
        n = self.new("ShaderNodeBump")
        n.inputs["Strength"].default_value, n.inputs["Distance"].default_value = strength, distance
        self.put(n.inputs["Height"], height)
        if normal is not None:
            self.link(normal, n.inputs["Normal"])
        return n.outputs["Normal"]

    def normal_map(self, col, strength=1.0):
        n = self.new("ShaderNodeNormalMap")
        n.inputs["Strength"].default_value = strength
        self.link(col, n.inputs["Color"])
        return n.outputs["Normal"]

    def displace(self, height, scale, mid=0.0):
        d = self.new("ShaderNodeDisplacement")
        self.put(d.inputs["Height"], height)
        d.inputs["Midlevel"].default_value, d.inputs["Scale"].default_value = mid, scale
        self.link(d.outputs[0], self.out.inputs["Displacement"])
        self.m.cycles.displacement_method = "DISPLACEMENT"

    def set(self, **kw):
        for k, v in kw.items():
            self.put(self.b.inputs[{"colour": "Base Color", "rough": "Roughness", "normal": "Normal", "spec": "Specular",
                                    "cc": "Clearcoat", "ccrough": "Clearcoat Roughness", "metal": "Metallic",
                                    "sheen": "Sheen", "emit": "Emission", "strength": "Emission Strength"}.get(k, k)], v)
        return self.m


# ============================================================================ surfaces
def mat_painted_brick(nm, paint, brick=(0.215, 0.065), mortar=0.011, chip=0.03, disp=0.007):
    n = N(nm)
    uv = n.wall_uv()
    bw, bh = brick
    b = n.brick(uv, bw + mortar, bh + mortar, mortar, c1=(0.0, 0.0, 0.0), c2=(1.0, 1.0, 1.0), smooth=0.25)
    tone = n.bw(b[0])                                         # each brick its own value, 0..1
    big = n.noise(uv, 0.7, 3.0)[0]                            # the paint's uneven coat and the wall's grime
    fine = n.noise(uv, 90.0, 6.0, 0.7)[0]
    # the painted face: off-white, each brick a touch lighter or darker, the mortar lines a little greyer
    face = n.ramp(n.op("ADD", n.op("MULTIPLY", tone, 0.35), n.op("MULTIPLY", big, 0.65)),
                  [(0.25, tuple(c * 0.90 for c in paint)), (0.75, tuple(min(1, c * 1.02) for c in paint))])
    col = n.mix(n.op("MULTIPLY", b[1], 0.55), face, tuple(c * 0.70 for c in paint))
    # chips: here and there the paint is off a brick's corner, the red-brown brick showing
    chips = n.op("GREATER_THAN", n.noise(uv, 9.0, 5.0, 0.6, "4D", 3.3)[0], 1.0 - chip)
    chips = n.op("MULTIPLY", chips, n.op("SUBTRACT", 1.0, b[1]))
    col = n.mix(chips, col, (0.20, 0.075, 0.045))
    # low on the wall a slow darkening where boots and cases knock it
    z = n.xyz()[2]
    low = n.op("MULTIPLY", n.op("SUBTRACT", 1.0, n.op("MINIMUM", n.op("DIVIDE", z, 0.45), 1.0)), 0.35)
    col = n.mix(low, col, (0.30, 0.29, 0.27), "MULTIPLY")
    # height: the brick face proud of the mortar, rounded at its edges, a little pitted under the paint
    face_h = n.op("SUBTRACT", 1.0, b[1])
    h = n.op("ADD", face_h, n.op("MULTIPLY", fine, 0.12))
    h = n.op("SUBTRACT", h, n.op("MULTIPLY", chips, 0.25))
    n.set(colour=col, rough=n.op("ADD", 0.78, n.op("MULTIPLY", fine, 0.15)), spec=0.35,
          normal=n.bump(n.op("MULTIPLY", fine, 1.0), 0.25, 0.002))
    n.displace(h, disp)
    return n.m


def mat_block(nm, colour, block=(0.39, 0.19), mortar=0.010, disp=0.004):
    """Raw concrete block, stretcher bond."""
    n = N(nm)
    uv = n.wall_uv()
    b = n.brick(uv, block[0] + mortar, block[1] + mortar, mortar, c1=(0.0, 0.0, 0.0), c2=(1.0, 1.0, 1.0), smooth=0.05)
    tone = n.bw(b[0])
    speck = n.noise(uv, 260.0, 2.0, 0.5)[0]
    big = n.noise(uv, 1.2, 4.0)[0]
    face = n.ramp(n.op("ADD", n.op("MULTIPLY", tone, 0.3), n.op("ADD", n.op("MULTIPLY", big, 0.5), n.op("MULTIPLY", speck, 0.2))),
                  [(0.30, tuple(c * 0.82 for c in colour)), (0.70, tuple(c * 1.12 for c in colour))])
    pits = n.op("GREATER_THAN", speck, 0.68)
    face = n.mix(n.op("MULTIPLY", pits, 0.6), face, tuple(c * 0.45 for c in colour))
    col = n.mix(n.op("MULTIPLY", b[1], 0.8), face, tuple(c * 1.15 for c in colour))
    h = n.op("SUBTRACT", n.op("SUBTRACT", 1.0, b[1]), n.op("MULTIPLY", pits, 0.15))
    n.set(colour=col, rough=0.9, spec=0.3, normal=n.bump(speck, 0.35, 0.002))
    n.displace(h, disp)
    return n.m


def mat_polished_concrete(nm, colour, joint=1.8):
    n = N(nm)
    uv = n.floor_uv()
    big = n.noise(uv, 0.45, 5.0, 0.6)[0]
    mid = n.noise(uv, 3.5, 6.0, 0.6)[0]
    speck = n.noise(uv, 220.0, 2.0)[0]
    col = n.ramp(n.op("ADD", n.op("MULTIPLY", big, 0.6), n.op("MULTIPLY", mid, 0.4)),
                 [(0.3, tuple(c * 0.78 for c in colour)), (0.5, colour), (0.72, tuple(c * 1.15 for c in colour))])
    aggr = n.op("GREATER_THAN", speck, 0.7)
    col = n.mix(n.op("MULTIPLY", aggr, 0.35), col, tuple(c * 1.5 for c in colour))
    # saw-cut joints in a grid, and a few paint drips
    b = n.brick(uv, joint, joint, 0.006, offset=0.0, smooth=0.0)
    col = n.mix(n.op("MULTIPLY", b[1], 0.85), col, (0.02, 0.02, 0.02))
    drip = n.op("GREATER_THAN", n.noise(uv, 14.0, 2.0, 0.5, "4D", 7.1)[0], 0.79)
    col = n.mix(drip, col, (0.62, 0.61, 0.58))
    rough = n.op("ADD", 0.16, n.op("MULTIPLY", mid, 0.22))
    n.set(colour=col, rough=rough, spec=0.5, cc=0.25, ccrough=0.12,
          normal=n.bump(n.op("SUBTRACT", 1.0, b[1]), 0.5, 0.003, normal=n.bump(mid, 0.03, 0.002)))
    return n.m


def mat_paint(nm, colour, rough=0.85, grain=0.08, stain=0.0, gloss=0.0):
    n = N(nm)
    v = n.pos()
    big = n.noise(v, 0.8, 4.0)[0]
    fine = n.noise(v, 120.0, 4.0)[0]
    col = n.ramp(big, [(0.3, tuple(c * (1 - grain) for c in colour)), (0.7, tuple(min(1, c * (1 + grain)) for c in colour))])
    if stain:
        st = n.op("GREATER_THAN", n.noise(v, 1.6, 6.0, 0.7, "4D", 2.2)[0], 0.62)
        col = n.mix(n.op("MULTIPLY", st, stain), col, (0.45, 0.38, 0.26), "MULTIPLY")
    n.set(colour=col, rough=rough, spec=0.4, cc=gloss, ccrough=0.25, normal=n.bump(fine, 0.12, 0.002))
    return n.m


def mat_plaster(nm, colour, scale=1.6, worn=0.0, low=0.0):
    """Lime plaster: the CC0 plaster scan's relief and grain, in the given colour, hand-trowelled unevenness on top."""
    n = N(nm)
    uv = n.wall_uv()
    p = n.xyz()
    v3 = n.vec(n.op("ADD", p[0], p[1]), p[2], 0.0)
    diff = n.image(os.path.join(PLASTER, "diffuse.jpg"), v3, True, 1.0 / scale)
    nor = n.image(os.path.join(PLASTER, "normal.jpg"), v3, False, 1.0 / scale)
    trowel = n.noise(uv, 1.3, 3.0, 0.5)[0]
    grain = n.bw(diff)
    col = n.ramp(n.op("ADD", n.op("MULTIPLY", grain, 0.5), n.op("MULTIPLY", trowel, 0.5)),
                 [(0.25, tuple(c * 0.86 for c in colour)), (0.55, colour), (0.8, tuple(min(1, c * 1.06) for c in colour))])
    if low:
        z = p[2]
        lo = n.op("MULTIPLY", n.op("SUBTRACT", 1.0, n.op("MINIMUM", n.op("DIVIDE", z, 0.6), 1.0)), low)
        col = n.mix(lo, col, tuple(c * 0.72 for c in colour))
    n.set(colour=col, rough=0.92, spec=0.3,
          normal=n.bump(trowel, 0.18, 0.01, normal=n.normal_map(nor, 0.8)))
    return n.m


def mat_quarry(nm, colour, size=0.30, grout=0.008, grout_col=(0.30, 0.27, 0.23), gloss=0.0):
    n = N(nm)
    uv = n.floor_uv()
    b = n.brick(uv, size, size, grout, offset=0.0, c1=(0.0, 0.0, 0.0), c2=(1.0, 1.0, 1.0), smooth=0.2)
    tone = n.bw(b[0])
    mott = n.noise(uv, 6.0, 6.0, 0.6)[0]
    wear = n.noise(uv, 0.7, 3.0)[0]
    face = n.ramp(n.op("ADD", n.op("MULTIPLY", tone, 0.55), n.op("MULTIPLY", mott, 0.45)),
                  [(0.25, tuple(c * 0.72 for c in colour)), (0.5, colour), (0.78, tuple(min(1, c * 1.22) for c in colour))])
    face = n.mix(n.op("MULTIPLY", n.op("GREATER_THAN", wear, 0.6), 0.25), face, (0.55, 0.5, 0.45), "SCREEN")
    col = n.mix(b[1], face, grout_col)
    n.set(colour=col, rough=n.op("ADD", 0.55 - gloss, n.op("MULTIPLY", mott, 0.25)), spec=0.45,
          normal=n.bump(n.op("SUBTRACT", 1.0, b[1]), 0.6, 0.003, normal=n.bump(mott, 0.08, 0.002)))
    return n.m


def mat_terrazzo(nm, colour, joint=0.6):
    n = N(nm)
    uv = n.floor_uv()
    v3 = n.vec(n.xyz()[0], n.xyz()[1], 0.0)
    chips = n.voronoi(n.vop("SCALE", v3, scale=1.0), 70.0, "F1", 1.0)
    small = n.voronoi(v3, 180.0, "F1", 1.0)
    base = n.ramp(n.noise(uv, 1.2, 4.0)[0], [(0.3, tuple(c * 0.9 for c in colour)), (0.7, tuple(c * 1.08 for c in colour))])
    pick = n.ramp(n.bw(chips[1]), [(0.0, (0.05, 0.05, 0.05)), (0.3, (0.55, 0.54, 0.5)), (0.55, (0.20, 0.19, 0.18)),
                                    (0.75, (0.42, 0.33, 0.25)), (1.0, (0.75, 0.74, 0.70))], "CONSTANT")
    chip_on = n.op("LESS_THAN", chips[0], 0.30)
    col = n.mix(chip_on, base, pick)
    pick2 = n.ramp(n.bw(small[1]), [(0.0, (0.08, 0.08, 0.08)), (0.5, (0.6, 0.6, 0.58)), (1.0, (0.3, 0.3, 0.29))], "CONSTANT")
    col = n.mix(n.op("LESS_THAN", small[0], 0.25), col, pick2)
    b = n.brick(uv, joint, joint, 0.004, offset=0.0, smooth=0.0)
    col = n.mix(n.op("MULTIPLY", b[1], 0.6), col, (0.15, 0.15, 0.15))
    mott = n.noise(uv, 4.0, 5.0)[0]
    n.set(colour=col, rough=n.op("ADD", 0.22, n.op("MULTIPLY", mott, 0.2)), spec=0.5, cc=0.3, ccrough=0.15,
          normal=n.bump(n.op("SUBTRACT", 1.0, b[1]), 0.3, 0.002))
    return n.m


def mat_glazed_tile(nm, colour, upto, band_col, above, tile=(0.15, 0.075), grout=0.003):
    """Glazed ceramic tile in running bond up to `upto` m, a dark bullnose band at its top, painted concrete above."""
    n = N(nm)
    uv = n.wall_uv()
    z = n.xyz()[2]
    b = n.brick(uv, tile[0] + grout, tile[1] + grout, grout, c1=(0.0, 0.0, 0.0), c2=(1.0, 1.0, 1.0), smooth=0.35)
    tone = n.bw(b[0])
    wave = n.noise(uv, 3.0, 2.0)[0]
    face = n.ramp(n.op("ADD", n.op("MULTIPLY", tone, 0.6), n.op("MULTIPLY", wave, 0.4)),
                  [(0.2, tuple(c * 0.90 for c in colour)), (0.8, tuple(min(1, c * 1.04) for c in colour))])
    tiles = n.mix(b[1], face, (0.36, 0.37, 0.34))
    # above: painted concrete, a little stained
    big = n.noise(n.pos(), 0.9, 5.0)[0]
    st = n.op("GREATER_THAN", n.noise(n.pos(), 1.4, 6.0, 0.7, "4D", 5.0)[0], 0.64)
    paint = n.ramp(big, [(0.3, tuple(c * 0.92 for c in above)), (0.7, above)])
    paint = n.mix(n.op("MULTIPLY", st, 0.25), paint, (0.55, 0.45, 0.3), "MULTIPLY")
    is_tile = n.op("LESS_THAN", z, upto)
    col = n.mix(is_tile, paint, tiles)
    # the tile's glaze: each tile slightly domed (its own little wave in the reflections), the grout matte
    dome = n.op("MULTIPLY", n.op("SUBTRACT", 1.0, b[1]), n.op("ADD", 0.9, n.op("MULTIPLY", wave, 0.1)))
    h = n.op("MULTIPLY", dome, is_tile)
    fine = n.noise(n.pos(), 140.0, 3.0)[0]
    h = n.op("ADD", h, n.op("MULTIPLY", fine, n.op("SUBTRACT", 1.0, is_tile)))
    rough = n.op("ADD", n.op("MULTIPLY", is_tile, n.op("ADD", 0.08, n.op("MULTIPLY", b[1], 0.75))),
                 n.op("MULTIPLY", n.op("SUBTRACT", 1.0, is_tile), 0.55))
    n.set(colour=col, rough=rough, spec=0.6, cc=n.op("MULTIPLY", is_tile, n.op("SUBTRACT", 1.0, b[1])), ccrough=0.04,
          normal=n.bump(h, 0.5, 0.0015))
    return n.m


def mat_stone(nm, scale=6.5, squash=1.8, disp=0.04, stones=None, gain=1.0):
    """Rough-coursed stone: cells of a Voronoi pattern stretched sideways, each a stone of its own tone; deep, shadowed
    joints of lime mortar; a lumpy, pitted face."""
    n = N(nm)
    p = n.xyz()
    along = n.op("ADD", p[0], p[1])
    flat = n.vec(along, p[2])
    warp = n.noise(flat, 1.5, 2.0)[1]                         # a little wander in the courses
    v = n.vec(n.op("DIVIDE", along, squash), p[2], 0.0)
    v = n.vop("ADD", v, n.vop("SCALE", n.vop("SUBTRACT", warp, (0.5, 0.5, 0.5)), scale=0.04))
    jag = n.noise(flat, 9.0, 0.0, 0.5)[1]                     # ragged stone edges (smooth, no fine octaves: they alias)
    v = n.vop("ADD", v, n.vop("SCALE", n.vop("SUBTRACT", jag, (0.5, 0.5, 0.5)), scale=0.018))
    f1 = n.voronoi(v, scale, "F1", 0.9)
    edge = n.voronoi(v, scale, "DISTANCE_TO_EDGE", 0.9)[0]
    cell = n.bw(f1[1])
    g = gain
    stones = stones or [(0.0, (0.23, 0.22, 0.195)), (0.18, (0.29, 0.275, 0.25)), (0.33, (0.18, 0.18, 0.18)),
                        (0.47, (0.26, 0.235, 0.20)), (0.6, (0.17, 0.18, 0.19)), (0.74, (0.31, 0.30, 0.28)),
                        (0.86, (0.24, 0.21, 0.17)), (1.0, (0.21, 0.21, 0.205))]
    base = n.ramp(cell, [(t, tuple(c * g for c in col)) for t, col in stones], "CONSTANT")
    lump = n.noise(flat, 9.0, 6.0, 0.6)[0]                    # the face's large unevenness
    fine = n.noise(flat, 40.0, 8.0, 0.7)[0]
    pit = n.noise(flat, 120.0, 3.0, 0.6)[0]
    shade = n.ramp(n.op("ADD", n.op("MULTIPLY", lump, 0.5), n.op("MULTIPLY", fine, 0.5)), [(0.3, (0.62, 0.62, 0.62)), (0.7, (1.25, 1.22, 1.18))])
    face = n.mix(1.0, base, shade, "MULTIPLY")
    rust = n.op("MULTIPLY", n.op("GREATER_THAN", n.noise(flat, 3.0, 4.0, 0.6, "4D", 4.4)[0], 0.64), 0.5)
    face = n.mix(rust, face, (0.30 * g, 0.16 * g, 0.07 * g), "MULTIPLY")
    # joints: lime mortar, raked back and in shadow
    jw = n.op("SUBTRACT", 1.0, n.op("MINIMUM", n.op("DIVIDE", edge, 0.022), 1.0))
    mortar = n.ramp(pit, [(0.3, (0.09 * g, 0.085 * g, 0.075 * g)), (0.7, (0.15 * g, 0.14 * g, 0.12 * g))])
    col = n.mix(n.smooth(jw, 0.15, 0.45), face, mortar)
    col = n.mix(n.op("MULTIPLY", n.smooth(jw, 0.55, 0.9), 0.6), col, (0.02, 0.02, 0.018))
    # height: each stone rounded off toward its edge and lumpy; the mortar well back
    dome = n.op("POWER", n.smooth(edge, 0.0, 0.16), 0.45)
    h = n.op("MULTIPLY", dome, n.op("ADD", 0.55, n.op("ADD", n.op("MULTIPLY", cell, 0.2), n.op("MULTIPLY", lump, 0.35))))
    h = n.op("ADD", h, n.op("MULTIPLY", fine, 0.08))
    n.set(colour=col, rough=n.op("ADD", 0.78, n.op("MULTIPLY", fine, 0.18)), spec=0.3,
          normal=n.bump(n.op("ADD", pit, n.op("MULTIPLY", fine, 0.6)), 0.35, 0.003))
    n.displace(h, disp)
    return n.m


def mat_flagstone(nm, colour=(0.16, 0.155, 0.145), size=(0.62, 0.48)):
    """Large flagstones in rough courses: a brick pattern of random lengths, its joints wandering, each stone its own
    tone."""
    n = N(nm)
    p = n.xyz()
    flat = n.vec(p[0], p[1])
    warp = n.noise(flat, 2.5, 2.0)[1]
    v = n.vop("ADD", flat, n.vop("SCALE", n.vop("SUBTRACT", warp, (0.5, 0.5, 0.5)), scale=0.05))
    b = n.brick(v, size[0], size[1], 0.007, offset=0.37, freq=1, squash=0.7, sqfreq=3, c1=(0.0, 0.0, 0.0), c2=(1.0, 1.0, 1.0), smooth=0.6)
    tone = n.bw(b[0])
    fine = n.noise(flat, 12.0, 8.0, 0.6)[0]
    worn = n.noise(flat, 0.9, 3.0)[0]
    base = n.ramp(n.op("ADD", n.op("MULTIPLY", tone, 0.6), n.op("MULTIPLY", fine, 0.4)),
                  [(0.2, tuple(c * 0.70 for c in colour)), (0.5, colour), (0.8, tuple(c * 1.35 for c in colour))])
    base = n.mix(n.op("MULTIPLY", n.op("GREATER_THAN", n.noise(flat, 2.0, 3.0, 0.5, "4D", 8.0)[0], 0.62), 0.5), base,
                 (colour[0] * 1.2, colour[1] * 1.05, colour[2] * 0.85))
    col = n.mix(n.op("MULTIPLY", b[1], 0.8), base, (0.07, 0.065, 0.06))
    n.set(colour=col, rough=n.op("SUBTRACT", 0.82, n.op("MULTIPLY", worn, 0.35)), spec=0.4,
          normal=n.bump(n.op("ADD", n.op("SUBTRACT", 1.0, b[1]), n.op("MULTIPLY", fine, 0.25)), 0.7, 0.005))
    return n.m


def mat_weathered_wood(nm, colour, along="X"):
    """Grey weathered timber: streaks along the grain, checks, no orange."""
    n = N(nm)
    p = n.xyz()
    v = n.vec(n.op("MULTIPLY", p[0] if along == "X" else p[1], 0.08), p[1] if along == "X" else p[0], p[2])
    streak = n.noise(v, 30.0, 8.0, 0.65)[0]
    big = n.noise(n.pos(), 1.0, 3.0)[0]
    col = n.ramp(n.op("ADD", n.op("MULTIPLY", streak, 0.7), n.op("MULTIPLY", big, 0.3)),
                 [(0.3, tuple(c * 0.6 for c in colour)), (0.55, colour), (0.75, tuple(min(1, c * 1.3) for c in colour))])
    check = n.op("GREATER_THAN", n.noise(v, 55.0, 2.0, 0.5, "4D", 1.7)[0], 0.72)
    col = n.mix(n.op("MULTIPLY", check, 0.7), col, (0.03, 0.028, 0.025))
    n.set(colour=col, rough=0.85, spec=0.3, normal=n.bump(n.op("SUBTRACT", streak, n.op("MULTIPLY", check, 0.5)), 0.5, 0.003))
    return n.m


def mat_reeds(nm, colour, pitch=0.035):
    """Latillas: peeled reeds laid side by side across the beams (running along Y)."""
    n = N(nm)
    p = n.xyz()
    w = n.new("ShaderNodeTexWave", wave_type="BANDS", bands_direction="X", wave_profile="SIN")
    n.link(n.vec(n.op("DIVIDE", p[0], pitch * 6.28), p[1], 0.0), w.inputs["Vector"])
    w.inputs["Scale"].default_value, w.inputs["Distortion"].default_value = 1.0, 0.0
    w.inputs["Phase Offset"].default_value = 0.0
    ridge = w.outputs["Fac"]
    tone = n.noise(n.vec(n.op("DIVIDE", p[0], pitch), n.op("MULTIPLY", p[1], 0.3), 0.0), 1.0, 3.0)[0]
    col = n.ramp(n.op("ADD", n.op("MULTIPLY", ridge, 0.4), n.op("MULTIPLY", tone, 0.6)),
                 [(0.25, tuple(c * 0.55 for c in colour)), (0.6, colour), (0.85, tuple(min(1, c * 1.15) for c in colour))])
    n.set(colour=col, rough=0.8, spec=0.3, normal=n.bump(ridge, 0.6, 0.005))
    return n.m


def mat_fabric(nm, colour, weave="rough_linen", metres=0.5, strength=1.0):
    n = N(nm)
    v = n.pos()
    diff = n.image(os.path.join(POLY, weave + "_diff_2k.jpg"), v, True, 1.0 / metres)
    nor = n.image(os.path.join(POLY, weave + "_nor_gl_2k.jpg"), v, False, 1.0 / metres)
    big = n.noise(v, 1.5, 3.0)[0]
    col = n.ramp(n.op("ADD", n.op("MULTIPLY", n.bw(diff), 0.6), n.op("MULTIPLY", big, 0.4)),
                 [(0.25, tuple(c * 0.8 for c in colour)), (0.75, tuple(min(1, c * 1.15) for c in colour))])
    n.set(colour=col, rough=0.97, spec=0.12, sheen=0.3, normal=n.normal_map(nor, strength))
    return n.m


def mat_stripes(nm, stops, period, along="X", weave="hessian_230", base=None):
    """A flat-woven rug: bands across it (object space, so they follow the rug's turn), a fine weave, worn patches."""
    n = N(nm)
    tc = n.new("ShaderNodeTexCoord")
    o = n.xyz(tc.outputs["Object"])
    t = {"X": o[0], "Y": o[1], "Z": o[2]}[along]
    frac = n.op("FRACT", n.op("DIVIDE", t, period))
    col = n.ramp(frac, stops, "CONSTANT")
    v = n.pos()
    across = {"X": o[1], "Y": o[0], "Z": o[0]}[along]          # abrash: the wool's dye drifting along each band
    ab = n.noise(n.vec(n.op("MULTIPLY", t, 9.0), n.op("MULTIPLY", across, 0.8)), 2.5, 3.0)[0]
    col = n.mix(1.0, col, n.ramp(ab, [(0.3, (0.9, 0.9, 0.9)), (0.7, (1.05, 1.05, 1.05))]), "MULTIPLY")
    heather = n.noise(n.pos(), 380.0, 2.0, 0.5)[0]                # the wool's flecks
    col = n.mix(1.0, col, n.ramp(heather, [(0.35, (0.8, 0.8, 0.8)), (0.65, (1.15, 1.13, 1.1))]), "MULTIPLY")
    wear = n.noise(v, 1.6, 5.0, 0.6)[0]
    col = n.mix(n.op("MULTIPLY", n.op("GREATER_THAN", wear, 0.68), 0.10), col, (0.6, 0.58, 0.54), "SCREEN")
    nor = n.image(os.path.join(POLY, weave + "_nor_gl_2k.jpg"), v, False, 1.0 / 0.09)
    diff = n.image(os.path.join(POLY, weave + "_diff_2k.jpg"), v, True, 1.0 / 0.09)
    col = n.mix(0.3, col, n.mix(1.0, col, diff, "MULTIPLY"))
    n.set(colour=col, rough=1.0, spec=0.2, sheen=0.8, normal=n.normal_map(nor, 1.0))
    return n.m


def mat_rubber_mat(nm, colour):
    n = N(nm)
    v = n.pos()
    fine = n.noise(v, 300.0, 2.0)[0]
    big = n.noise(v, 2.0, 3.0)[0]
    col = n.ramp(big, [(0.3, tuple(c * 0.85 for c in colour)), (0.7, tuple(c * 1.1 for c in colour))])
    n.set(colour=col, rough=n.op("ADD", 0.6, n.op("MULTIPLY", big, 0.2)), spec=0.4, normal=n.bump(fine, 0.25, 0.001))
    return n.m


def mat_glow(nm, colour, strength, frost=None):
    n = N(nm)
    n.set(colour=frost or (0.8, 0.8, 0.8), rough=0.5, emit=colour, strength=strength)
    return n.m


def mat_window(nm, sky, strength, frosted=True):
    """A frosted or clear pane lit from outside: brighter toward its top, a soft mottle."""
    n = N(nm)
    p = n.xyz()
    grad = n.op("ADD", 0.75, n.op("MULTIPLY", n.op("FRACT", n.op("DIVIDE", p[2], 4.0)), 0.6))
    mott = n.noise(n.pos(), 1.5 if frosted else 0.6, 1.0)[0]
    s = n.op("MULTIPLY", strength, n.op("ADD", n.op("MULTIPLY", grad, 0.85), n.op("MULTIPLY", mott, 0.3)))
    n.set(colour=(0.7, 0.72, 0.74), rough=0.3, emit=sky, strength=s)
    return n.m


# ============================================================================ the build
def apply(S, R, scene, RS, claim, MK):
    """Re-dress the furnished room after style block S of the room file."""
    box, cyl, tube, sphere, torus, group, pbr = (RS[k] for k in ("box", "cyl", "tube", "sphere", "torus", "group", "pbr"))
    rnd = random.Random(31)
    W, D, H = R["room"]["width"], R["room"]["depth"], R["room"]["height"]
    HW = W / 2
    metal, chrome, steel, rubber = RS["mat_black_metal"](), RS["mat_chrome"](), RS["mat_steel"](), RS["mat_rubber"]()
    madeby = []

    def mine(o):
        madeby.append(o)
        return o

    # ---------------------------------------------------------------- the old dress off
    gone = ("slats_", "cloth_", "dado_", "panel_", "solo_backing", "solo_dado", "solo_head", "solo_slats", "solo_wall_",
            "solo_zone", "solo_back", "solo_over_qrd", "solo_under_qrd", "qrd", "trap_", "sill_front", "iso_door",
            "wall_left", "wall_right", "wall_back", "cove_slot", "solo_trunking", "solo_wallplate", "fabric_", "door_",
            "gobo", "drape")
    if S.get("hideCloud", True):
        gone += ("cloud",)
    bronze = {"sconce_bronze", "sconce_glow", "downlight_trim", "downlight_lens"}
    for o in scene.objects:
        if o.type == "LIGHT":
            continue
        if o.name.startswith(gone) or (o.type == "MESH" and any(s.material and s.material.name.split(".")[0] in bronze for s in o.material_slots)):
            o.hide_render = True
        if o.parent is not None and o.parent.name.startswith(("solo_wallplate",)):
            o.hide_render = True
    for o in scene.objects:                    # the wall plate's sockets and the like
        p = o.parent
        while p is not None:
            if p.hide_render and p.type == "EMPTY":
                o.hide_render = True
                break
            p = p.parent

    # ---------------------------------------------------------------- walls
    def grid(nm, wall, a0, a1, z0, z1, m, res):
        """A wall's face as a grid (fine enough for the material's displacement), facing into the room, on the room's
        own wall plane. a: along the wall (y on a side wall, x on the back wall)."""
        nu, nv = max(1, int(round((a1 - a0) / res))), max(1, int(round((z1 - z0) / res)))
        verts = []
        for j in range(nv + 1):
            z = z0 + (z1 - z0) * j / nv
            for i in range(nu + 1):
                a = a0 + (a1 - a0) * i / nu
                verts.append((-HW, a, z) if wall == "left" else (HW, a, z) if wall == "right" else (a, D, z))
        faces = []
        for j in range(nv):
            for i in range(nu):
                q = (j * (nu + 1) + i, j * (nu + 1) + i + 1, (j + 1) * (nu + 1) + i + 1, (j + 1) * (nu + 1) + i)
                faces.append(q)
        want = Vector((1, 0, 0) if wall == "left" else (-1, 0, 0) if wall == "right" else (0, -1, 0))
        q = faces[0]
        nrm = (Vector(verts[q[1]]) - Vector(verts[q[0]])).cross(Vector(verts[q[3]]) - Vector(verts[q[0]]))
        if nrm.dot(want) < 0:
            faces = [f[::-1] for f in faces]
        me = bpy.data.meshes.new(nm)
        me.from_pydata(verts, [], faces)
        me.update()
        me.materials.append(m)
        o = bpy.data.objects.new(nm, me)
        scene.collection.objects.link(o)
        return mine(o)

    def wall(wallname, m, res, openings=(), a_range=None, z_range=(-0.05, None)):
        a0, a1 = a_range or ((-0.3, D + 0.06) if wallname != "back" else (-HW - 0.06, HW + 0.06))
        z0, z1 = z_range[0], z_range[1] if z_range[1] is not None else H + 0.05
        ops = sorted([o for o in openings if o["wall"] == wallname], key=lambda o: o["a"][0])
        cuts = sorted({a0, a1} | {v for o in ops for v in o["a"]})
        for c0, c1 in zip(cuts, cuts[1:]):
            here = [o for o in ops if o["a"][0] <= c0 + 1e-6 and c1 <= o["a"][1] + 1e-6]
            zs = sorted({z0, z1} | {v for o in here for v in o["z"]})
            for zz0, zz1 in zip(zs, zs[1:]):
                if any(o["z"][0] <= zz0 + 1e-6 and zz1 <= o["z"][1] + 1e-6 for o in here):
                    continue
                grid("style_wall_" + wallname, wallname, c0, c1, zz0, zz1, m, res)

    mats = {}
    for key, spec in S["surfaces"].items():
        kind = spec["kind"]
        args = {k: (tuple(v) if isinstance(v, list) else v) for k, v in spec.items() if k not in ("kind",)}
        mats[key] = {"painted_brick": mat_painted_brick, "block": mat_block, "polished_concrete": mat_polished_concrete,
                     "paint": mat_paint, "plaster": mat_plaster, "quarry": mat_quarry, "terrazzo": mat_terrazzo,
                     "glazed_tile": mat_glazed_tile, "stone": mat_stone, "flagstone": mat_flagstone,
                     "weathered_wood": mat_weathered_wood, "reeds": mat_reeds, "fabric": mat_fabric,
                     "stripes": mat_stripes, "rubber_mat": mat_rubber_mat}[kind]("style_" + key, **args)
    openings = S.get("windows", []) + S.get("doors", [])
    for wn, spec in S["walls"].items():
        wall(wn, mats[spec["surface"]], spec.get("res", 0.25), openings)
    fl = bpy.data.objects.get("floor")
    fl.data.materials.clear()
    fl.data.materials.append(mats[S["floor"]])
    ce = bpy.data.objects.get("ceiling")
    ce.data.materials.clear()
    ce.data.materials.append(mats[S["ceiling"]])
    for g in R["rugs"]:
        o = bpy.data.objects.get(g["id"])
        if o is not None and S.get("rug"):
            o.data.materials.clear()
            o.data.materials.append(mats[S["rug"]])
            o.hide_render = False
        elif o is not None and S.get("rug") is None:
            o.hide_render = True

    # rounded inside corners (plaster rooms): a concave fillet up each back corner
    if S.get("fillet"):
        r = S["fillet"]
        for sx in (-1, 1):
            verts, faces = [], []
            k = 10
            prof = [(0.0, 0.0)] + [(r - r * cos(t), r - r * sin(t)) for t in [i * (pi / 2) / k for i in range(k + 1)]]
            # prof: (into the room from the side wall, toward the camera from the back wall)
            for z in (-0.02, H + 0.02):
                for u, v in prof:
                    verts.append((sx * (HW - u), D - v, z))
            n_ = len(prof)
            for i in range(n_):
                faces.append((i, (i + 1) % n_, n_ + (i + 1) % n_, n_ + i))
            faces.append(tuple(range(n_))[::-1])
            faces.append(tuple(range(n_, 2 * n_)))
            me = bpy.data.meshes.new("style_fillet")
            me.from_pydata(verts, [], faces)
            me.update()
            me.materials.append(mats[S["walls"]["back"]["surface"]])
            o = bpy.data.objects.new("style_fillet", me)
            scene.collection.objects.link(o)
            mine(o)
            for p in me.polygons:
                p.use_smooth = True

    # ---------------------------------------------------------------- windows and doors
    def frame_bars(nm, wallname, a0, a1, z0, z1, depth, cols, rows, bar, m):
        """Glazing bars: a frame round the opening and `cols` x `rows` lites, `depth` into the wall from the room."""
        def b(a_, z_, wa, hz):
            if wallname == "back":
                box((wa, 0.03, hz), (a_, D + depth, z_), m=m, name=nm)
            else:
                sx = -1 if wallname == "left" else 1
                box((0.03, wa, hz), (sx * (HW + depth), a_, z_), m=m, name=nm)
        b((a0 + a1) / 2, z0 + bar / 2, a1 - a0, bar)
        b((a0 + a1) / 2, z1 - bar / 2, a1 - a0, bar)
        b(a0 + bar / 2, (z0 + z1) / 2, bar, z1 - z0)
        b(a1 - bar / 2, (z0 + z1) / 2, bar, z1 - z0)
        for i in range(1, cols):
            b(a0 + (a1 - a0) * i / cols, (z0 + z1) / 2, bar * 0.6, z1 - z0)
        for j in range(1, rows):
            b((a0 + a1) / 2, z0 + (z1 - z0) * j / rows, a1 - a0, bar * 0.6)

    for w in S.get("windows", []):
        wn, (a0, a1), (z0, z1), dep = w["wall"], w["a"], w["z"], w.get("depth", 0.25)
        rev = mats[w.get("reveal", S["walls"][wn]["surface"])]
        lip = w.get("lip", -0.002)                              # (-0.002: just behind the wall's face, which covers the margin)

        def rbox(a_, z_, wa, hz, d0, d1, m, nm="style_reveal"):
            if wn == "back":
                return box((wa, d1 - d0, hz), (a_, D + (d0 + d1) / 2, z_), m=m, name=nm)
            sx = -1 if wn == "left" else 1
            return box((d1 - d0, wa, hz), (sx * (HW + (d0 + d1) / 2), a_, z_), m=m, name=nm)
        # the reveal: the wall's thickness round the opening
        mine(rbox((a0 + a1) / 2, z0 - 0.15, a1 - a0 + 0.6, 0.3, -lip, dep + 0.1, rev))
        mine(rbox((a0 + a1) / 2, z1 + 0.15, a1 - a0 + 0.6, 0.3, -lip, dep + 0.1, rev))
        mine(rbox(a0 - 0.15, (z0 + z1) / 2, 0.3, z1 - z0, -lip, dep + 0.1, rev))
        mine(rbox(a1 + 0.15, (z0 + z1) / 2, 0.3, z1 - z0, -lip, dep + 0.1, rev))
        if w.get("sill"):
            mine(rbox((a0 + a1) / 2, z0 + 0.015, a1 - a0 + 0.06, 0.03, -0.04, dep * 0.6, mats[w["sill"]] if w["sill"] in mats else metal))
        if w.get("lintel"):
            mine(rbox((a0 + a1) / 2, z1 + 0.09, a1 - a0 + 0.3, 0.18, -0.02, dep * 0.5, mats[w["lintel"]]))
        fm = pbr("style_window_frame_" + w.get("frameColour", "black"), tuple(w.get("frame", (0.015, 0.016, 0.017))), rough=0.45, metallic=0.6)
        glass = mat_window("style_glass_%d" % len(madeby), kelvin(w["kelvin"]), w.get("glow", 4.0), w.get("frosted", True))
        frame_bars("style_window_bar", wn, a0, a1, z0, z1, dep * 0.55, w.get("cols", 1), w.get("rows", 1), w.get("bar", 0.04), fm)
        pane = mine(rbox((a0 + a1) / 2, (z0 + z1) / 2, a1 - a0, z1 - z0, dep * 0.55 + 0.02, dep * 0.55 + 0.025, glass, "style_pane"))
        pane.visible_shadow = False                            # the daylight outside comes through it
        # the daylight it lets in: a soft panel just outside, or the sun through it
        ld = bpy.data.lights.new("style_daylight", "AREA")
        ld.shape, ld.size, ld.size_y = "RECTANGLE", a1 - a0, z1 - z0
        ld.energy, ld.color = w.get("watts", 200.0), kelvin(w["kelvin"])
        lo = bpy.data.objects.new("style_daylight", ld)
        scene.collection.objects.link(lo)
        if wn == "back":
            lo.location, lo.rotation_euler = ((a0 + a1) / 2, D + dep * 0.55 + 0.05, (z0 + z1) / 2), (radians(-90), 0, 0)
        else:
            sx = -1 if wn == "left" else 1
            lo.location, lo.rotation_euler = (sx * (HW + dep * 0.55 + 0.05), (a0 + a1) / 2, (z0 + z1) / 2), (0, radians(sx * 90), 0)
        lo.visible_camera, lo.visible_glossy = False, False
        for o in (lo,):
            o.data.use_shadow = True
        if w.get("sun"):
            s = w["sun"]                                       # a hard sun patch: a small, distant spot through the opening
            ld = bpy.data.lights.new("style_sun", "SPOT")
            ld.energy, ld.color, ld.shadow_soft_size = s["watts"], kelvin(s.get("kelvin", 4500)), 0.02
            ld.spot_size, ld.spot_blend = radians(s.get("cone", 14)), 0.05
            so = bpy.data.objects.new("style_sun", ld)
            scene.collection.objects.link(so)
            tgt = Vector(s["aim"])
            so.location = Vector(s["from"])
            so.rotation_euler = (tgt - so.location).to_track_quat("-Z", "Y").to_euler()
            so.visible_camera = False

    for d in S.get("doors", []):
        wn, (a0, a1), (z0, z1) = d["wall"], d["a"], d["z"]
        dm = pbr("style_door", tuple(d["colour"]), rough=0.4, metallic=0.5, clearcoat=0.3)
        fr = pbr("style_door_frame", tuple(d.get("frame", d["colour"])), rough=0.45, metallic=0.6)
        # (doors on the back wall only)
        mine(box((a1 - a0 + 0.12, 0.08, z1 - z0 + 0.06), ((a0 + a1) / 2, D + 0.03, (z0 + z1) / 2 + 0.03), m=fr, name="style_door_frame"))
        mine(box((a1 - a0 - 0.01, 0.05, z1 - z0 - 0.01), ((a0 + a1) / 2, D + 0.0, (z0 + z1) / 2), m=dm, bev=0.004, name="style_door"))
        if d.get("vision"):
            vx0, vx1, vz0, vz1 = d["vision"]
            wire = pbr("style_wired_glass", (0.06, 0.07, 0.07), rough=0.05, spec=0.6)
            mine(box((vx1 - vx0, 0.056, vz1 - vz0), ((a0 + a1) / 2 + (vx0 + vx1) / 2, D, (vz0 + vz1) / 2), m=fr, name="style_door_vision_frame"))
            mine(box((vx1 - vx0 - 0.04, 0.06, vz1 - vz0 - 0.04), ((a0 + a1) / 2 + (vx0 + vx1) / 2, D - 0.001, (vz0 + vz1) / 2), m=wire, name="style_door_glass"))
            for k in range(1, 6):
                mine(box((0.002, 0.062, vz1 - vz0 - 0.04), ((a0 + a1) / 2 + vx0 + 0.02 + (vx1 - vx0 - 0.04) * k / 6, D - 0.001, (vz0 + vz1) / 2), m=steel, name="style_door_wire"))
            for k in range(1, 8):
                mine(box((vx1 - vx0 - 0.04, 0.062, 0.002), ((a0 + a1) / 2 + (vx0 + vx1) / 2, D - 0.001, vz0 + 0.02 + (vz1 - vz0 - 0.04) * k / 8), m=steel, name="style_door_wire"))
        for sz in (0.95,):                                    # a lever handle, a kick plate
            hx = a1 - 0.09 if d.get("hinge", "left") == "left" else a0 + 0.09
            mine(tube((hx, D - 0.025, sz), (hx, D - 0.075, sz), 0.012, steel))
            mine(tube((hx, D - 0.075, sz), (hx - 0.12 * (1 if d.get("hinge", "left") == "left" else -1), D - 0.075, sz), 0.011, steel))
        mine(box((a1 - a0 - 0.06, 0.054, 0.22), ((a0 + a1) / 2, D - 0.001, 0.13), m=steel, name="style_kickplate"))

    # ---------------------------------------------------------------- features: pillars, beams, bands, ducts, trays
    for f in S.get("features", []):
        k = f["kind"]
        if k == "pillar":                                       # a boxed pillar in a corner, in the wall's own surface
            (x0, x1), (y0, y1) = f["x"], f["y"]
            mine(box((x1 - x0, y1 - y0, H + 0.04), ((x0 + x1) / 2, (y0 + y1) / 2, H / 2), m=mats[f["surface"]], name="style_pillar"))
        elif k == "band":                                       # a bullnose / dado band round the tiled walls
            m = pbr("style_band", tuple(f["colour"]), rough=0.12, clearcoat=1.0, cc_rough=0.03)
            z, r = f["z"], f.get("r", 0.018)
            mine(tube((-HW + 0.002, -0.3, z), (-HW + 0.002, D, z), r, m, seg=16, name="style_band"))
            mine(tube((HW - 0.002, -0.3, z), (HW - 0.002, D, z), r, m, seg=16, name="style_band"))
            mine(tube((-HW, D - 0.002, z), (HW, D - 0.002, z), r, m, seg=16, name="style_band"))
            for (x0, x1), (y0, y1) in [(p_["x"], p_["y"]) for p_ in S.get("features", []) if p_["kind"] == "pillar"]:
                for a, b in (((x0 - r * 0.2, y0), (x1 + r * 0.2, y0)), ((x1, y0 - r * 0.2), (x1, y1)), ((x0, y0), (x0, y1))):
                    mine(tube((a[0], a[1], z), (b[0], b[1], z), r, m, seg=16, name="style_band"))
            if f.get("skirting"):
                sk = pbr("style_skirting", tuple(f["skirting"]), rough=0.15, clearcoat=1.0)
                mine(box((0.02, D + 0.3, 0.12), (-HW + 0.01, D / 2 - 0.15, 0.06), m=sk, name="style_skirting"))
                mine(box((0.02, D + 0.3, 0.12), (HW - 0.01, D / 2 - 0.15, 0.06), m=sk, name="style_skirting"))
                mine(box((W, 0.02, 0.12), (0, D - 0.01, 0.06), m=sk, name="style_skirting"))
        elif k == "vigas":                                      # round beams across the room, reeds laid over them
            wood = mats[f["surface"]]
            r, pitch = f.get("r", 0.11), f.get("pitch", 0.62)
            y = f.get("first", 0.35)
            k_ = 0
            while y < D:
                rr = r * rnd.uniform(0.88, 1.08)
                o = cyl(rr, W + 0.2, (0, y, H - rr * 0.95), (0, radians(90), 0), m=wood, seg=24, name="style_viga")
                o.rotation_euler[0] = radians(rnd.uniform(-0.6, 0.6))
                mine(o)
                if f.get("batts") and k_ in f["batts"]:
                    batt = mats[f["batt"]]
                    mine(box((W - 0.1, pitch - 2 * r - 0.05, 0.07), (0, y + pitch / 2, H - 0.035), m=batt, bev=0.01, name="style_batt"))
                y += pitch
                k_ += 1
        elif k == "beam":
            m = mats[f["surface"]]
            mine(box((W + 0.1, f["size"][0], f["size"][1]), (0, f["y"], H - f["size"][1] / 2), m=m, bev=0.01, name="style_beam"))
        elif k == "duct":                                       # exposed spiral duct, painted out with the ceiling
            m = pbr("style_duct", tuple(f.get("colour", (0.02, 0.02, 0.022))), rough=0.45, metallic=0.5)
            x, z, r = f["x"], f["z"], f["r"]
            mine(cyl(r, D + 0.3, (x, D / 2 - 0.15, z), (radians(90), 0, 0), m=m, seg=48, name="style_duct"))
            for yy in [i * 0.3 for i in range(int(D / 0.3) + 1)]:   # its spiral seam, as rings
                mine(torus(r + 0.002, 0.005, (x, yy, z), (radians(90), 0, 0), m=m, seg=48, rseg=6, name="style_duct_seam"))
            for yy in f.get("hangers", []):
                mine(tube((x, yy, z + r), (x, yy, H), 0.006, metal, seg=6))
                mine(torus(r + 0.01, 0.008, (x, yy, z), (radians(90), 0, 0), m=metal, seg=40, rseg=6, name="style_duct_strap"))
            for yy in f.get("grilles", []):
                gm = pbr("style_grille", (0.03, 0.03, 0.032), rough=0.5, metallic=0.5)
                mine(box((0.28, 0.40, 0.05), (x, yy, z - r - 0.01), m=gm, bev=0.004, name="style_grille"))
        elif k == "tray":                                       # a wire cable tray with a few cables in it
            m = metal
            x, z, w = f["x"], f["z"], f.get("w", 0.30)
            for sx in (-1, 1):
                mine(tube((x + sx * w / 2, -0.3, z), (x + sx * w / 2, D, z), 0.004, m, seg=6))
                mine(tube((x + sx * w / 2, -0.3, z + 0.06), (x + sx * w / 2, D, z + 0.06), 0.004, m, seg=6))
            for yy in [i * 0.1 for i in range(-3, int(D / 0.1))]:
                mine(tube((x - w / 2, yy, z), (x + w / 2, yy, z), 0.0025, m, seg=4))
            for i, c in enumerate([(0.02, 0.02, 0.02), (0.05, 0.05, 0.12), (0.02, 0.02, 0.02), (0.15, 0.13, 0.04)]):
                cm = pbr("style_cable_%d" % i, c, rough=0.5)
                mine(tube((x - w / 2 + 0.05 + i * 0.06, -0.3, z + 0.012), (x - w / 2 + 0.05 + i * 0.06, D, z + 0.012), 0.009, cm, seg=8))
            for yy in f.get("hangers", []):
                mine(tube((x - w / 2 - 0.02, yy, z - 0.01), (x - w / 2 - 0.02, yy, H), 0.006, m, seg=6))
                mine(tube((x + w / 2 + 0.02, yy, z - 0.01), (x + w / 2 + 0.02, yy, H), 0.006, m, seg=6))
                mine(tube((x - w / 2 - 0.02, yy, z - 0.01), (x + w / 2 + 0.02, yy, z - 0.01), 0.008, m, seg=6))
        elif k == "conduit":                                    # surface conduit up a wall to a lamp or a box
            m = pbr("style_conduit", tuple(f.get("colour", (0.5, 0.5, 0.5))), rough=0.35, metallic=0.7)
            for a, b in zip(f["points"], f["points"][1:]):
                mine(tube(tuple(a), tuple(b), f.get("r", 0.011), m, seg=10, name="style_conduit"))

    # ---------------------------------------------------------------- treatment
    def framed_panel(nm, x, y, yaw, w, h, d, fabric, frame, z0=0.0, lean=0.0, feet=True):
        with group(nm, (x, y, 0.0), (0, 0, radians(yaw))):
            with group(nm + "_lean", (0, 0, z0), (radians(-lean), 0, 0)):
                box((w - 0.03, d - 0.01, h - 0.03), (0, 0, h / 2), m=fabric, bev=0.012, name=nm + "_fabric")
                if frame is not None:
                    for sx in (-1, 1):
                        box((0.025, d, h), (sx * (w / 2 - 0.0125), 0, h / 2), m=frame, bev=0.003, name=nm + "_frame")
                    for zz in (0.0125, h - 0.0125):
                        box((w, d, 0.025), (0, 0, zz), m=frame, bev=0.003, name=nm + "_frame")
            if feet:
                for sx in (-1, 1):
                    box((0.05, 0.36, 0.025), (sx * (w / 2 - 0.12), 0, 0.0125), m=metal, bev=0.004, name=nm + "_foot")
                    if z0 > 0.03:                                  # a post from the foot up to the raised panel
                        tube((sx * (w / 2 - 0.12), 0, 0.02), (sx * (w / 2 - 0.12), 0, z0 + 0.2), 0.012, metal, seg=10)
    for t in S.get("treatment", []):
        k = t["kind"]
        if k == "panel":
            x, y, yaw = t["pos"][0], t["pos"][1], t.get("yaw", 0)
            w, h, d = t["size"]
            lean = t.get("lean", 0.0)
            reach = h * sin(radians(lean)) if lean else 0.0
            claim("panel", x, y, w, d + (0.36 if t.get("feet", True) else 0.0) + reach, yaw, 0, h + 0.2)
            fr = pbr("style_panel_frame_" + t.get("frameName", "black"), tuple(t.get("frame", (0.012, 0.012, 0.013))), rough=0.5, metallic=0.3) \
                if t.get("frame", True) is not None else None
            framed_panel("style_panel", x, y, yaw, w, h, d, mats[t["fabric"]], fr, t.get("z0", 0.0), lean, t.get("feet", True))
        elif k == "cornertrap":                                 # a tall free-standing triangular trap in a back corner
            sx = -1 if t["corner"] == "left" else 1
            f_ = t["face"]
            h = t["height"]
            verts = [(sx * HW, D, 0), (sx * (HW - f_), D, 0), (sx * HW, D - f_, 0)]
            verts += [(v[0], v[1], h) for v in verts]
            me = bpy.data.meshes.new("style_trap")
            me.from_pydata(verts, [], [(0, 1, 2), (3, 5, 4), (0, 3, 4, 1), (1, 4, 5, 2), (2, 5, 3, 0)])
            me.update()
            for p in me.polygons:
                if p.normal.dot(Vector((p.center.x - sx * HW, p.center.y - D, 0))) < -1e-6 and abs(p.normal.z) < 0.5:
                    pass
            me.materials.append(mats[t["fabric"]])
            o = bpy.data.objects.new("style_trap", me)
            scene.collection.objects.link(o)
            mine(o)
            bv = o.modifiers.new("bevel", "BEVEL")
            bv.width, bv.segments = 0.012, 2
        elif k == "cloud":                                      # a felt cloud hung on wires, at its own tilt
            x, y = t["pos"]
            w, d = t["size"]
            z = t["z"]
            tx, ty = t.get("tilt", (0, 0))
            m = mats[t["fabric"]]
            with group("style_cloud", (x, y, z), (radians(tx), radians(ty), radians(t.get("yaw", 0)))) as g:
                box((w, d, t.get("thick", 0.05)), (0, 0, 0), m=m, bev=0.01, name="style_cloud_felt")
            bpy.context.view_layer.update()
            for cx_, cy_ in ((-1, -1), (1, -1), (-1, 1), (1, 1)):
                p = g.matrix_world @ Vector((cx_ * (w / 2 - 0.08), cy_ * (d / 2 - 0.08), 0.025))
                mine(tube(tuple(p), (p.x, p.y, H), 0.0012, steel, seg=4, name="style_cloud_wire"))
        elif k == "blanket":                                    # a woven blanket hung from a pole on the wall
            x0, x1, z1, drop = t["x"][0], t["x"][1], t["z"], t["drop"]
            pole = mats.get(t.get("pole")) or metal
            mine(tube((x0 - 0.12, D - 0.06, z1 + 0.03), (x1 + 0.12, D - 0.06, z1 + 0.03), 0.018, pole, seg=16, name="style_pole"))
            for xx in (x0 - 0.08, x1 + 0.08):
                mine(tube((xx, D - 0.002, z1 + 0.03), (xx, D - 0.06, z1 + 0.03), 0.01, metal, seg=8))
            # the cloth: a gently folded sheet
            nu, nv = 60, 40
            verts, faces = [], []
            for j in range(nv + 1):
                z = z1 - drop * j / nv
                for i in range(nu + 1):
                    x = x0 + (x1 - x0) * i / nu
                    fold = 0.012 * sin(i / nu * pi * 9) * (0.4 + 0.6 * j / nv)
                    verts.append((x, D - 0.06 + 0.004 + fold + 0.02 * (j / nv), z))
            for j in range(nv):
                for i in range(nu):
                    faces.append((j * (nu + 1) + i, (j + 1) * (nu + 1) + i, (j + 1) * (nu + 1) + i + 1, j * (nu + 1) + i + 1))
            me = bpy.data.meshes.new("style_blanket")
            me.from_pydata(verts, [], faces)
            me.update()
            for p in me.polygons:
                p.use_smooth = True
            me.materials.append(mats[t["fabric"]])
            o = bpy.data.objects.new("style_blanket", me)
            scene.collection.objects.link(o)
            sol = o.modifiers.new("solid", "SOLIDIFY")
            sol.thickness = 0.008
            mine(o)

    # ---------------------------------------------------------------- light fittings
    def lamp_light(nm, kind, loc, watts, k, size=0.05, rot=None, cone=None):
        ld = bpy.data.lights.new(nm, kind)
        ld.energy, ld.color, ld.shadow_soft_size = watts, kelvin(k), size
        if cone:
            ld.spot_size, ld.spot_blend = radians(cone), 0.6
        o = bpy.data.objects.new(nm, ld)
        scene.collection.objects.link(o)
        o.location = loc
        if rot is not None:
            o.rotation_euler = rot
        o.visible_camera = False
        return o

    bulb_cache = {}

    def bulb_mat(k, strength):
        key = (k, strength)
        if key not in bulb_cache:
            bulb_cache[key] = mat_glow("style_bulb_%d_%d" % (k, strength), kelvin(k), strength, (1.0, 0.95, 0.85))
        return bulb_cache[key]

    for L in S.get("lamps", []):
        k = L["kind"]
        kel = L.get("kelvin", 2700)
        if k == "dome":                                         # a black enamel warehouse pendant, a warm bulb in it
            x, y = L["pos"]
            zb = L["bottom"]
            enamel = pbr("style_enamel_black", (0.02, 0.02, 0.022), rough=0.25, clearcoat=0.6)
            inner = pbr("style_enamel_white", (0.8, 0.79, 0.76), rough=0.3)
            with group("style_dome", (x, y, zb)):
                o = cyl(0.21, 0.16, (0, 0, 0.08), m=enamel, r2=0.05, seg=48, cap=False, name="style_dome_shade")
                sol = o.modifiers.new("solid", "SOLIDIFY")
                sol.thickness, sol.offset = 0.004, 1.0
                o.data.materials.append(inner)
                sol.material_offset = 1
                cyl(0.05, 0.07, (0, 0, 0.19), m=enamel, seg=24)
                sphere(0.045, (0, 0, 0.05), m=bulb_mat(kel, L.get("glow", 22)), scale=(1, 1, 1.3))
            mine(tube((x, y, zb + 0.22), (x, y, H), 0.004, metal, seg=6))
            lamp_light("style_dome_light", "SPOT", (x, y, zb + 0.02), L["watts"], kel, 0.05, (0, 0, 0), 120)
            lamp_light("style_dome_up", "POINT", (x, y, zb + 0.12), L["watts"] * 0.12, kel, 0.05)
        elif k == "can":                                        # a small black surface spot on the ceiling or a beam
            x, y = L["pos"]
            z = L.get("z", H)
            mine(cyl(0.05, 0.12, (x, y, z - 0.06), m=metal, seg=24, name="style_can"))
            mine(cyl(0.04, 0.003, (x, y, z - 0.121), m=bulb_mat(kel, 15), seg=24, name="style_can_lens"))
            lamp_light("style_can_light", "SPOT", (x, y, z - 0.13), L["watts"], kel, 0.04, (0, 0, 0), L.get("cone", 70))
        elif k == "bulkhead":                                   # a caged bulkhead: cast body, a glass dome, a wire cage
            x, y, z = L["pos"]
            face = L.get("face", "down")
            body = pbr("style_bulkhead_body", tuple(L.get("body", (0.30, 0.31, 0.30))), rough=0.4, metallic=0.4)
            if face == "down":
                rot, out = (0, 0, 0), Vector((0, 0, -1))
            else:
                sx = -1 if face == "left" else 1                 # on a side wall; face: the wall it is on
                rot, out = (0, radians(sx * 90), 0), Vector((-sx, 0, 0))
            with group("style_bulkhead", (x, y, z), rot):
                cyl(0.11, 0.04, (0, 0, 0.0), m=body, seg=40, bev=0.006)
                sphere(0.085, (0, 0, -0.03), m=bulb_mat(kel, L.get("glow", 9)), scale=(1, 1, 0.75))
                for a in range(6):
                    an = a * pi / 3
                    tube((0.1 * cos(an), 0.1 * sin(an), -0.02), (0.04 * cos(an), 0.04 * sin(an), -0.1), 0.005, body, seg=6)
                torus(0.1, 0.005, (0, 0, -0.02), m=body, seg=40, rseg=6)
                torus(0.075, 0.005, (0, 0, -0.07), m=body, seg=40, rseg=6)
            p = Vector((x, y, z)) + out * 0.10
            lamp_light("style_bulkhead_light", "POINT", tuple(p), L["watts"], kel, 0.06)
        elif k == "bare":                                       # a bare bulb on its flex
            x, y, z = L["pos"]
            hold = pbr("style_bakelite", (0.015, 0.012, 0.01), rough=0.3)
            mine(tube((x, y, z + 0.09), (x, y, H), 0.0035, pbr("style_flex", (0.02, 0.02, 0.02), rough=0.4), seg=6))
            mine(cyl(0.02, 0.06, (x, y, z + 0.07), m=hold, seg=20))
            mine(sphere(0.032, (x, y, z), m=bulb_mat(kel, L.get("glow", 25)), scale=(1, 1, 1.35)))
            lamp_light("style_bare_light", "POINT", (x, y, z), L["watts"], kel, 0.03)
        elif k == "chandelier":                                 # a wrought-iron ring of candle bulbs on a chain
            x, y, z = L["pos"]
            iron = pbr("style_iron", (0.018, 0.016, 0.015), rough=0.6, metallic=0.7)
            wax = pbr("style_candle", (0.8, 0.76, 0.66), rough=0.4)
            rr = L.get("r", 0.36)
            with group("style_chandelier", (x, y, z)):
                torus(rr, 0.011, (0, 0, 0), m=iron, seg=64, rseg=8)
                torus(rr * 0.35, 0.008, (0, 0, 0.0), m=iron, seg=32, rseg=8)
                n_ = L.get("arms", 6)
                for i in range(n_):
                    a = 2 * pi * i / n_
                    tube((rr * 0.35 * cos(a), rr * 0.35 * sin(a), 0.0), (rr * cos(a), rr * sin(a), 0.0), 0.007, iron, seg=6)
                    tube((0, 0, 0.42), (rr * cos(a), rr * sin(a), 0.0), 0.005, iron, seg=6)
                    cyl(0.03, 0.02, (rr * cos(a), rr * sin(a), 0.01), m=iron, seg=16)
                    cyl(0.012, 0.08, (rr * cos(a), rr * sin(a), 0.06), m=wax, seg=16)
                    sphere(0.011, (rr * cos(a), rr * sin(a), 0.112), m=bulb_mat(kel, L.get("glow", 40)), scale=(1, 1, 1.8))
                tube((0, 0, -0.08), (0, 0, 0.42), 0.012, iron, seg=10)
                sphere(0.025, (0, 0, -0.09), m=iron)
            for i in range(n_):
                a = 2 * pi * i / n_
                lamp_light("style_candle_light", "POINT", (x + rr * cos(a), y + rr * sin(a), z + 0.11), L["watts"] / n_, kel, 0.02)
            mine(tube((x, y, z + 0.42), (x, y, H), 0.008, iron, seg=8))
        elif k in ("lantern", "sconce"):                        # on a side wall: a pierced-tin lantern or an iron candle sconce
            x, y, z = L["pos"]
            sx = -1 if x < 0 else 1
            wx = sx * HW
            iron = pbr("style_iron", (0.018, 0.016, 0.015), rough=0.6, metallic=0.7)
            if k == "lantern":
                tin = N("style_pierced_tin")
                tc = tin.new("ShaderNodeTexCoord")
                vor = tin.voronoi(tc.outputs["Object"], 55.0, "F1", 0.0)[0]
                holes = tin.op("LESS_THAN", vor, 0.18)
                tin.set(colour=(0.35, 0.33, 0.3), rough=0.45, metal=0.8, emit=kelvin(kel), strength=tin.op("MULTIPLY", holes, 30.0))
                cx = wx - sx * 0.14
                mine(box((0.012, 0.10, 0.16), (wx - sx * 0.006, y, z + 0.05), m=iron, bev=0.003))
                mine(tube((wx - sx * 0.012, y, z + 0.1), (cx, y, z + 0.1), 0.008, iron, seg=8))
                mine(cyl(0.075, 0.22, (cx, y, z), m=tin.m, seg=8, name="style_lantern"))
                mine(cyl(0.085, 0.06, (cx, y, z + 0.14), m=tin.m, r2=0.02, seg=8, name="style_lantern_roof"))
                lamp_light("style_lantern_light", "POINT", (cx, y, z), L["watts"], kel, 0.05)
            else:
                cx = wx - sx * 0.16
                mine(box((0.012, 0.07, 0.20), (wx - sx * 0.006, y, z - 0.02), m=iron, bev=0.003))
                mine(tube((wx - sx * 0.012, y, z - 0.08), (cx, y, z - 0.02), 0.008, iron, seg=8))
                mine(cyl(0.035, 0.015, (cx, y, z - 0.02), m=iron, seg=20))
                mine(cyl(0.013, 0.09, (cx, y, z + 0.03), m=pbr("style_candle", (0.8, 0.76, 0.66), rough=0.4), seg=16))
                mine(sphere(0.013, (cx, y, z + 0.09), m=bulb_mat(kel, L.get("glow", 40)), scale=(1, 1, 1.8)))
                lamp_light("style_sconce_light", "POINT", (cx, y, z + 0.09), L["watts"], kel, 0.03)

    # ---------------------------------------------------------------- the room's own working light: retuned
    G = S.get("light", {})
    drop = G.get("trackDrop", 0.0)
    for o in scene.objects:
        if o.name.startswith("style_"):
            continue
        if drop and o.name.startswith("track") and o.parent is None:      # rails, cans and their lights under the beams
            o.location.z -= drop
        if o.type != "LIGHT":
            continue
        nm = o.name
        for pre, g in G.get("gains", {}).items():
            if nm.startswith(pre):
                o.data.energy *= g
        for pre, k in G.get("kelvin", {}).items():
            if nm.startswith(pre):
                o.data.color = kelvin(k)
        if nm.startswith(("cove", "ceilingfill", "wallwash", "cloudfill")):
            o.visible_glossy = False
        if G.get("under") and not nm.startswith("track") and o.location.z > G["under"]:   # nothing lights from inside a beam
            o.location.z = G["under"]
        if nm.startswith("sconce_wash"):                          # the wash lights to the style's wall lamps, at the wall
            sx = 1 if o.location.x > 0 else -1
            o.location.x = sx * (HW - G.get("washFromWall", 0.16))
    if "exposure" in G:
        scene.view_settings.exposure = G["exposure"]
    if "hdri" in G and scene.world and scene.world.node_tree:
        for nd in scene.world.node_tree.nodes:
            if nd.type == "BACKGROUND":
                nd.inputs["Strength"].default_value = G["hdri"]
    print("ROOM STYLE %s: %d pieces of its own" % (name(), len(madeby)), flush=True)

"""The amps themselves (2026-12-10, rebuilt so that each looks like the one in its plugin): the Tone King combo in five
colours, Archetype Nolly's four heads and four cabs, Darkglass's 2x10 pair and 8x10.

    # the default since 2026-12-10 (LIVEROOM_NEW_AMPS=0: the amps before): amps.install(RS, tex) then puts these in place: same names, same jacks
    amp_shapes.build(name)                         # the shapes alone as plain numbers, without Blender
    python3 art/amp_shapes.py                      # (any Python with numpy) triangles and picture memory of every amp
    python3 art/amp_shapes.py --boxes              # their sizes into art/stage/gear_shapes.json, for the room's file

Measured by eye against pictures of the plugins' own windows and manual (proportions, places, colours, knob kinds and
counts); nothing was traced, imported or used as a picture, and the cut patterns of the two grille plates are our own.
Only plain functional words are printed. No maker's name, logo, badge, signature or model name.

Every surface with a texture uses a small picture that repeats, mapped in real size, shared by all the amps (TILES, made
here from numbers): no amp needs a picture of its own. Grille cloth and metal mesh are such pictures with see-through
holes, over real speakers, valves and transformers; a second, darker sheet just behind a metal plate gives it thickness.

Frame: an amp stands on z 0 facing -Y, x to the right. Imports bpy only to build in Blender: a build tool in art/.
"""
import math, os, sys
from math import cos, pi, radians, sin
import numpy as np
try:
    import bpy
except ImportError:
    bpy = None

HERE = os.path.dirname(os.path.abspath(__file__))
MM = 0.001


def lin(h):
    c = [int(h[i:i + 2], 16) / 255 for i in (1, 3, 5)]
    return tuple(v / 12.92 if v <= 0.04045 else ((v + 0.055) / 1.055) ** 2.4 for v in c)


# ----------------------------------------------------------------------------- pictures that repeat
def grid(n, m=None):
    """Pixel centres as 0..1 across (u) and up (v)."""
    return np.meshgrid((np.arange(n) + 0.5) / n, (np.arange(m or n) + 0.5) / (m or n))


def wave(u, v, seed, lo, hi, count=24):
    """Smooth noise that repeats, about -1..1: a sum of whole waves."""
    r, a = np.random.default_rng(seed), 0.0
    for _ in range(count):
        fx, fy = r.integers(-hi, hi + 1, 2)
        if max(abs(fx), abs(fy)) < lo:
            fx = lo
        a = a + np.cos(2 * pi * (fx * u + fy * v + r.random()))
    return a / math.sqrt(count / 2) / 1.6


def cells(u, v, nx, ny, seed, jitter=0.8, p=2.0):
    """Cells that repeat: the nearest and second nearest distance (in cells) and the nearest one's number."""
    r = np.random.default_rng(seed)
    jx, jy = r.random((2, ny, nx)) * jitter + (1 - jitter) / 2
    x, y = (u % 1) * nx, (v % 1) * ny
    ix, iy = np.floor(x).astype(int), np.floor(y).astype(int)
    f1, f2, who = np.full(u.shape, 9.0), np.full(u.shape, 9.0), np.zeros(u.shape, int)
    for dy in range(-2, 3):
        for dx in range(-2, 3):
            cx, cy = (ix + dx) % nx, (iy + dy) % ny
            d = (np.abs(ix + dx + jx[cy, cx] - x) ** p + np.abs(iy + dy + jy[cy, cx] - y) ** p) ** (1 / p)
            near = d < f1
            f2 = np.where(near, f1, np.minimum(f2, d))
            who = np.where(near, cy * nx + cx, who)
            f1 = np.where(near, d, f1)
    return f1, f2, who


def step(a, b, x):
    t = np.clip((x - a) / (b - a), 0, 1)
    return t * t * (3 - 2 * t)


def grey(a):
    return np.repeat(np.asarray(a)[..., None], 3, -1)


def halve(a):
    return (a[0::2, 0::2] + a[1::2, 0::2] + a[0::2, 1::2] + a[1::2, 1::2]) / 4


def tile_tolex(n=512):
    """Coated cloth with a pebbled leather grain, about 2 mm a pebble."""
    u, v = grid(n)
    a, b = u + 0.006 * wave(u, v, 1, 2, 7), v + 0.006 * wave(u, v, 2, 2, 7)
    f1, f2, _ = cells(a, b, 30, 30, 3)
    h = step(0.0, 0.42, f2 - f1) * (1 - 0.35 * f1) + 0.12 * wave(u, v, 4, 6, 20)
    return dict(size=(0.066, 0.066), height=h * 0.16, colour=grey(0.72 + 0.28 * step(0.0, 0.3, f2 - f1)))


def tile_croc(n=1024):
    """Pressed crocodile scales: uneven blocks in uneven rows, dull scales between paler creases."""
    u, v = grid(n)
    a, b = u + 0.020 * wave(u, v, 11, 1, 3), v + 0.016 * wave(u, v, 12, 1, 3)
    f1, f2, who = cells(a, b, 15, 17, 13, jitter=0.45, p=6.0)
    e = f2 - f1 + 0.02 * wave(u, v, 14, 10, 40)
    scale, shade = step(0.03, 0.22, e), np.random.default_rng(15).random(15 * 17)[who]
    fine = wave(u, v, 16, 20, 70, 40)
    c = (1 - step(0.02, 0.10, e)) * 0.80 + step(0.02, 0.10, e) * (0.22 + 0.16 * shade + 0.04 * fine)
    return dict(size=(0.235, 0.235), height=scale * 0.75 + 0.05 * fine + 0.1 * shade, colour=grey(c), ratio=None)


def woven(n, threads, warp, weft, dirt=0.06, seed=21):
    """Plain weave: the colour of each upright and each lying thread, one over the other in turn."""
    u, v = grid(n)
    x, y = u * threads + 0.10 * wave(u, v, seed, 1, 5), v * threads + 0.10 * wave(u, v, seed + 1, 1, 5)
    i, j = np.floor(x).astype(int) % threads, np.floor(y).astype(int) % threads
    fx, fy = x % 1 - 0.5, y % 1 - 0.5
    over = (i + j) % 2 == 0
    across, along = np.where(over, fx, fy), np.where(over, fy, fx)
    h = np.sqrt(np.clip(1 - (across / 0.52) ** 2, 0, 1)) * (0.55 + 0.45 * np.cos(along * pi))
    wa, we = np.array([warp[k % len(warp)] for k in range(threads)]), np.array([weft[k % len(weft)] for k in range(threads)])
    c = np.where(over[..., None], wa[i], we[j]) * (0.30 + 0.70 * h[..., None]) * (1 + dirt * wave(u, v, seed + 2, 8, 60, 40)[..., None])
    return c, h


def tk_cloth(dark, mid, light, accent, seed):
    """The combo's cloth: bands of upright threads, uneven like the plugin's, crossed by a light and a dark thread."""
    d, m, l, a = (np.array(lin(c)) for c in (dark, mid, light, accent))
    warp = [a, a, a, l, d, d, l, m, l, d, a, a, l, l, d, m, m, d, l, a, d, d, l, l]
    c, h = woven(512, 48, warp, [l, d, d, m], seed=seed)
    return dict(size=(0.060, 0.060), height=h * 0.35, colour=c)


def tile_cloth_striped(n=512):
    """Fine lying cords in two greys, twisted, a thin mesh the speakers show through."""
    u, v = grid(n)
    rows = 40
    y = v * rows
    j, fy = np.floor(y).astype(int), y % 1 - 0.5
    cord = np.sqrt(np.clip(1 - (fy / 0.47) ** 2, 0, 1))
    twist = 0.5 + 0.5 * np.cos(2 * pi * (u * 52 + fy * 1.1 * np.where(j % 2, 1, -1)))
    c = np.where(j % 4 == 3, 0.52, np.where(j % 4 == 1, 0.68, 0.82)) * (0.62 + 0.38 * twist) * (0.55 + 0.45 * cord)
    return dict(size=(0.066, 0.066), height=cord * 0.25 + 0.10 * twist * cord, colour=grey(c), alpha=0.14 + 0.34 * step(0.15, 0.7, cord))


def tile_cloth_black(n=512):
    u, v = grid(n)
    c, h = woven(n, 48, [np.array((x,) * 3) for x in (.020, .026, .017, .030, .022, .018)], [np.array((.020,) * 3), np.array((.030,) * 3)], seed=31)
    return dict(size=(0.052, 0.052), height=h * 0.3, colour=c * (1 + 0.25 * wave(u, 0 * v, 34, 1, 6, 6)[..., None]), alpha=0.62 + 0.34 * step(0.1, 0.5, h))


def hexes(x, y):
    """x, y in widths of a hexagon (flat sides left and right, rows sqrt(3)/2 apart): its centre and the point from it."""
    s = math.sqrt(3)
    ax, ay = np.round(x), np.round(y / s) * s
    bx, by = np.floor(x) + 0.5, (np.floor(y / s) + 0.5) * s
    near = (x - ax) ** 2 + (y - ay) ** 2 < (x - bx) ** 2 + (y - by) ** 2
    cx, cy = np.where(near, ax, bx), np.where(near, ay, by)
    return cx, cy, x - cx, y - cy


def sheet(solid, size, n, height=0.0, colour=1.0):
    """A cut metal sheet: solid is drawn at twice the size and softened to the edge's share of a pixel."""
    s = halve(solid.astype(float))
    return dict(size=size, colour=None, height=None if not height else s * height, alpha=s, shade=colour)


def tile_bars(n=512):
    """The cream head's plate, our own: each hexagon three lozenges, each lozenge cut into bars along its other side."""
    u, v = grid(2 * n)
    cx, cy, px, py = hexes(u, v * math.sqrt(3))
    ang = (np.degrees(np.arctan2(py, px)) - 30) % 360
    k = np.floor(ang / 120)
    a = np.radians(30 + 120 * k)                           # each lozenge's bars run along its first side
    along, off = px * np.cos(a) + py * np.sin(a), np.abs(-px * np.sin(a) + py * np.cos(a))
    t = off / 0.5 * 5.0                                    # five bars a lozenge
    rim = np.abs(off) < 0.034
    for m in range(3):
        b = np.radians(30 + 120 * m)
        rim |= (px * np.cos(b) + py * np.sin(b) > 0) & (np.abs(-px * np.sin(b) + py * np.cos(b)) < 0.030)
    return sheet((np.abs(t - np.round(t)) < 0.235) | rim, (0.062, 0.062 * math.sqrt(3)), n)


def tile_whirl(n=512):
    """The black head's plate, our own: hexagons of six turning fans, each fan two bent slots between thin webs."""
    u, v = grid(2 * n)
    cx, cy, px, py = hexes(u, v * math.sqrt(3))
    r, ang = np.hypot(px, py), np.degrees(np.arctan2(py, px)) % 360
    a = np.radians(np.floor(ang / 60) * 60)
    off = -px * np.sin(a) + py * np.cos(a)                 # from the fan's first spoke
    b = a + pi / 3
    other = px * np.sin(b) - py * np.cos(b)                # from its second one
    spoke = np.abs(off) < 0.024
    web = np.abs(off - 0.150) < 0.022
    web2 = (np.abs(off - 0.290) < 0.022)
    hub = np.abs(r - 0.135) < 0.020
    solid = ((spoke | web | web2) & (r > 0.125)) | hub | ((other < 0.024) & (off > 0.29))
    return sheet(solid, (0.056, 0.056 * math.sqrt(3)), n)


def tile_holes(n=256):
    """Round holes in staggered rows (the all-metal head): 11.5 mm apart, 9 mm wide."""
    u, v = grid(2 * n)
    _, _, px, py = hexes(u * 2, v * 2 * math.sqrt(3) / 1)
    return sheet(np.hypot(px, py) > 0.39, (0.023, 0.023 * math.sqrt(3)), n)


def tile_honeycomb(n=256):
    """Hexagonal holes with thin walls (two of the guitar cabs): 13 mm apart."""
    u, v = grid(2 * n)
    _, _, px, py = hexes(u * 2, v * 2 * math.sqrt(3))
    d = np.max([np.abs(px * cos(q) + py * sin(q)) for q in (0, pi / 3, 2 * pi / 3)], 0)
    return sheet(d > 0.435, (0.026, 0.026 * math.sqrt(3)), n)


def tile_expanded(n=512):
    """Stretched metal (the bass cabs): flat oblong holes in brick rows, each with a lip that catches the light."""
    u, v = grid(n)
    x, y = u * 4, v * 8
    j = np.floor(y).astype(int)
    fx, fy = (x + 0.5 * (j % 2)) % 1 - 0.5, y % 1 - 0.5
    d = (np.abs(fx / 0.43) ** 3 + np.abs(fy / 0.30) ** 3) ** (1 / 3)
    hole = 1 - step(0.90, 1.0, d)
    lip = step(0.12, 0.40, -fy) * step(1.9, 1.0, d)
    return dict(size=(0.048, 0.040), height=lip * 0.9, colour=grey(0.40 + 0.60 * lip), alpha=1 - hole)


TILES = {
    "tolex": tile_tolex, "croc": tile_croc, "cloth_striped": tile_cloth_striped, "cloth_black": tile_cloth_black,
    "bars": tile_bars, "whirl": tile_whirl, "holes": tile_holes, "honeycomb": tile_honeycomb, "expanded": tile_expanded,
    "tk_cloth_dark": lambda: tk_cloth("#1B130D", "#6B5238", "#B79C72", "#3A2618", 41),
    "tk_cloth_silver": lambda: tk_cloth("#26241F", "#8E8C86", "#D2D0C8", "#5A5750", 44),
    "tk_cloth_red": lambda: tk_cloth("#3A3634", "#9B9793", "#DCD9D4", "#A3262A", 47),
    "tk_cloth_teal": lambda: tk_cloth("#23393A", "#8FA3A2", "#DDE2DF", "#1F7F82", 50),
}
MADE = {}


def tile(name):
    """The picture's numbers: size (metres it covers), colour (linear) or None, alpha or None, normal (0..1) or None."""
    if name not in MADE:
        t = TILES[name]()
        h = t.pop("height", None)
        t["normal"] = None
        if h is not None:
            rows, cols = h.shape
            gx = (np.roll(h, -1, 1) - np.roll(h, 1, 1)) * MM / (2 * t["size"][0] / cols)
            gy = (np.roll(h, -1, 0) - np.roll(h, 1, 0)) * MM / (2 * t["size"][1] / rows)
            q = np.stack([-gx, -gy, np.ones_like(gx)], -1)
            t["normal"] = q / np.linalg.norm(q, axis=-1, keepdims=True) * 0.5 + 0.5
        t.setdefault("alpha", None)
        MADE[name] = t
    return MADE[name]


def tile_bytes(name):
    """What a tile costs on the graphics chip: 8 bits a pixel each (BC7, BC5), with its smaller copies."""
    t = tile(name)
    px = lambda a: a.shape[0] * a.shape[1]
    return sum(px(a) for a in (t["colour"] if t["colour"] is not None else t["alpha"], t["normal"]) if a is not None) * 4 / 3


# ----------------------------------------------------------------------------- materials (colour, rough, metal, ...)
def M(colour, rough=0.5, metal=0.0, tile=None, **kw):
    return dict(colour=lin(colour) if isinstance(colour, str) else colour, rough=rough, metal=metal, tile=tile, **kw)


MATS = {
    "amp_chrome2": M((.66, .66, .67), .14, 1.0), "amp_steel_grey": M((.36, .36, .37), .34, .9), "amp_black_steel": M((.028, .028, .030), .34, .85),
    "amp_black": M((.014, .014, .015), .45), "amp_gap": M((.003, .003, .003), .9), "amp_rubber": M((.018, .018, .018), .75),
    "knob_ivory2": M("#E6E0CA", .34, clearcoat=.25), "knob_white2": M("#F1F0EC", .32, clearcoat=.25), "knob_black2": M((.012, .012, .013), .30, clearcoat=.2),
    "knob_spun": M((.055, .055, .058), .27, .85), "amp_ink_dark": M((.012, .012, .012), .5), "amp_ink_white": M((.80, .80, .78), .5), "amp_ink_cream": M("#D8CDA8", .5),
    "lamp_pearl": M((.80, .80, .76), .12, glow=(1.0, .93, .80), strength=.6), "rocker_red": M((.42, .010, .008), .22, glow=(1.0, .05, .03), strength=.22),
    "valve_glass2": M((.35, .37, .40), .04, alpha=.16), "valve_grey": M((.10, .10, .11), .45, .7), "valve_silver": M((.55, .55, .56), .2, 1.0),
    "valve_hot": M((1, .42, .12), .5, glow=(1.0, .36, .07), strength=14.0),
    "transformer_black": M((.020, .020, .021), .42, .3), "transformer_pale": M((.50, .50, .49), .35, .6), "chassis_grey": M((.30, .30, .31), .4, .8), "chassis_dark": M((.02, .02, .02), .5, .6),
    "speaker_paper": M((.030, .030, .032), .62), "speaker_rim": M((.050, .050, .053), .42), "speaker_cap": M((.060, .060, .064), .36), "baffle_black": M((.010, .010, .010), .85),
    "horn_plate": M((.050, .050, .054), .45, .3),
    "leather_tan": M("#A9603A", .5, tile="tolex"), "leather_black2": M((.020, .020, .021), .5, tile="tolex"),
    "cover_croc": M("#8C8177", .42, tile="croc"), "cover_cream": M("#E2DCCD", .48, tile="tolex"), "cover_black": M((.034, .034, .036), .46, tile="tolex"), "cover_bass": M((.052, .050, .052), .50, tile="tolex"),
    "plate_cream": M("#DDD8CC", .42, .1, tile="bars"), "plate_black": M((.050, .050, .052), .42, .4, tile="whirl"), "plate_holes": M((.050, .050, .052), .40, .6, tile="holes"),
    "mesh_honeycomb": M((.040, .040, .042), .38, .7, tile="honeycomb"), "mesh_expanded": M((.085, .083, .087), .40, .55, tile="expanded"),
    "cloth_grey_striped": M((1, 1, 1), .85, tile="cloth_striped"), "cloth_plain_black": M((1, 1, 1), .85, tile="cloth_black"),
    "plate_cream_solid": M("#DDD8CC", .42, .1), "plate_black_solid": M((.050, .050, .052), .42, .4), "chassis_black": M((.050, .050, .052), .40, .6),
    "panel_iron": M((.085, .085, .088), .38, .7), "panel_iron_dark": M((.040, .040, .042), .40, .6), "panel_bone": M("#DDD2C1", .42), "panel_line": M("#8E8A7C", .4, .5),
}
TK = {       # shell, its frame, panel, cloth, knobs, print
    "black": ("#1A1A1B", "#D9D2BF", "#0E0D0C", "dark", "ivory", "cream"), "brown": ("#4B2F20", "#D9D2BF", "#2B1C14", "silver", "ivory", "cream"),
    "cream": ("#DAD2BE", "#E0D9C6", "#2B1C14", "dark", "ivory", "cream"), "red": ("#A61E1E", "#ECEAE4", "#6E1214", "red", "white", "white"),
    "turquoise": ("#2FB6B7", "#ECEAE4", "#0F5557", "teal", "white", "white"),
}
for _k, (_s, _f, _p, _c, _, _) in TK.items():
    MATS["tk2_shell_" + _k] = M(_s, .45, tile="tolex")
    MATS["tk2_frame_" + _f.strip("#").lower()] = M(_f, .5, tile="tolex")
    MATS["tk2_panel_" + _p.strip("#").lower()] = M(_p, .38, .2)
    MATS["tk2_cloth_" + _c] = M((1, 1, 1), .85, tile="tk_cloth_" + _c)
for _k in ("plate_cream", "plate_black", "plate_holes"):           # the sheet's thickness, seen through its own holes
    MATS[_k + "_edge"] = dict(MATS[_k], colour=tuple(c * .30 for c in MATS[_k]["colour"]))


# ----------------------------------------------------------------------------- shapes
def rrect(w, h, r, seg, cx=0.0, cz=0.0):
    """A rounded rectangle's points seen from the front, counter-clockwise."""
    out, r = [], min(max(r, 1e-5), w / 2, h / 2)
    for sx, sz, a0 in ((1, 1, 0), (-1, 1, 90), (-1, -1, 180), (1, -1, 270)):
        for k in range(seg + 1):
            a = radians(a0 + 90 * k / seg)
            out.append((cx + sx * (w / 2 - r) + r * cos(a), cz + sz * (h / 2 - r) + r * sin(a)))
    return out


class Plain:
    """Takes the shapes as numbers: triangles, positions, pictures' coordinates. Stands in for Blender."""
    def __init__(self):
        self.stack, self.parts, self.words, self.marks = [np.eye(4)], [], [], {}

    def push(self, name, loc, rot):
        cx, cy, cz = (cos(a) for a in rot)
        sx, sy, sz = (sin(a) for a in rot)
        m = np.eye(4)
        m[:3, :3] = np.array([[cz, -sz, 0], [sz, cz, 0], [0, 0, 1]]) @ np.array([[cy, 0, sy], [0, 1, 0], [-sy, 0, cy]]) @ np.array([[1, 0, 0], [0, cx, -sx], [0, sx, cx]])
        m[:3, 3] = loc
        self.stack.append(self.stack[-1] @ m)
        self.marks.setdefault(name, []).append(self.stack[-1][:3, 3])

    def pop(self):
        self.stack.pop()

    def part(self, name, v, f, uv, mat, smooth):
        m = self.stack[-1]
        v = np.asarray(v, float) @ m[:3, :3].T + m[:3, 3]
        self.parts.append((name, v, f, uv, mat))
        self.marks.setdefault(name, []).append(v.mean(0))

    def word(self, s, x, z, y, cap, mat):
        self.words.append((s, self.stack[-1][:3, 3] + (x, y, z), cap, mat))


class Build:
    def __init__(self, to):
        self.to = to

    # ---- frames
    def at(self, name, loc=(0, 0, 0), rot=(0, 0, 0)):
        b = self

        class Frame:
            def __enter__(s): b.to.push(name, loc, rot)
            def __exit__(s, *a): b.to.pop()
        return Frame()

    # ---- meshes
    def mesh(self, name, v, f, mat, smooth=38, plane=None):
        """plane: how a picture lies on it: None = the side each face looks to, in metres."""
        uv = None
        if MATS[mat]["tile"]:
            sx, sy = tile(MATS[mat]["tile"])["size"]
            p, uv = np.asarray(v, float), []
            for q in f:
                a = p[list(q)]
                n = np.cross(a[1] - a[0], a[2] - a[0]) if len(q) == 3 else np.cross(a[2] - a[0], a[3 % len(q)] - a[1])
                k = int(np.argmax(np.abs(n) * (1.0, 1.02, 1.01)))
                i, j = ((1, 2), (0, 2), (0, 1))[k]
                uv.append([(c[i] / sx, c[j] / sy) for c in a])
        self.to.part(name, v, f, uv, mat, smooth)

    def loft(self, name, rings, mat, back=False, front=False, smooth=38):
        """Rings of as many points each, from the back to the front (as seen from the front counter-clockwise)."""
        n, v = len(rings[0]), [p for r in rings for p in r]
        f = [(a * n + i, a * n + (i + 1) % n, (a + 1) * n + (i + 1) % n, (a + 1) * n + i) for a in range(len(rings) - 1) for i in range(n)]
        if back:
            f.append(tuple(range(n))[::-1])
        if front:
            f.append(tuple((len(rings) - 1) * n + i for i in range(n)))
        self.mesh(name, v, f, mat, smooth)

    def frame(self, name, sections, mat, seg=4, cx=0.0, **kw):
        """sections of (w, h, corner radius, z of the middle, y)."""
        self.loft(name, [[(x, y, z) for x, z in rrect(w, h, r, seg, cx, cz)] for w, h, r, cz, y in sections], mat, **kw)

    def block(self, name, w, h, y0, y1, mat, cx=0.0, cz=0.0, r=0.002, e=0.001, seg=3, back=False):
        """A plate with rounded corners, its back at y0, its face at y1 (toward the player, so smaller), edge rounded by e."""
        self.frame(name, [(w, h, r, cz, y0), (w, h, r, cz, y1 + e), (w - .6 * e, h - .6 * e, r, cz, y1 + .3 * e), (w - 2 * e, h - 2 * e, max(r - e, 2e-4), cz, y1)], mat, seg, cx, front=True, back=back)

    def slab(self, name, size, loc, mat, e=0.0015, seg=2):
        """A box whose every edge is a little rounded: standing on loc's z, its middle at loc's x and y."""
        w, d, h = size
        self.block(name, w, h, loc[1] + d / 2, loc[1] - d / 2, mat, loc[0], loc[2] + h / 2, r=min(e * 1.5, w / 2, h / 2), e=min(e, d / 3), seg=seg, back=True)

    def turned(self, name, profile, mat, seg=24, smooth=38, close=True, flat=False):
        """(radius, z) turned about z, from the foot up; the top closed by a point or a flat."""
        v, f, n = [], [], seg
        for r, z in profile:
            v += [(r * cos(2 * pi * i / n), r * sin(2 * pi * i / n), z) for i in range(n)]
        for a in range(len(profile) - 1):
            f += [(a * n + i, a * n + (i + 1) % n, (a + 1) * n + (i + 1) % n, (a + 1) * n + i) for i in range(n)]
        if close:
            f.append(tuple((len(profile) - 1) * n + i for i in range(n)))
        self.mesh(name, v, f, mat, smooth)

    def facing(self, name, x, y, z, turn=0.0):
        """A frame whose z comes out of the amp's front at (x, y, z), its y up; turned clockwise as the player sees it by -turn."""
        return self.at(name, (x, y, z), (pi / 2, -turn, 0))

    def sweep(self, name, path, section, mat, smooth=50):
        """section points (a, b) along path: a to the path's side (y), b to its outside, in the x-z plane."""
        p = np.asarray(path, float)
        t = np.gradient(p, axis=0)
        t /= np.linalg.norm(t, axis=1, keepdims=True)
        out = np.stack([-t[:, 2], 0 * t[:, 0], t[:, 0]], 1)
        n, v = len(section), [tuple(p[i] + out[i] * b + np.array((0, a, 0))) for i in range(len(p)) for a, b in section]
        f = [(a * n + i, (a + 1) * n + i, (a + 1) * n + (i + 1) % n, a * n + (i + 1) % n) for a in range(len(p) - 1) for i in range(n)]
        f += [tuple(range(n)), tuple((len(p) - 1) * n + i for i in range(n))[::-1]]
        self.mesh(name, v, [q[::-1] for q in f], mat, smooth)

    def rod(self, name, path, r, mat, seg=8):
        self.sweep(name, path, [(r * cos(2 * pi * i / seg), r * sin(2 * pi * i / seg)) for i in range(seg)], mat)

    def word(self, s, x, z, y, cap, mat):
        self.to.word(s, x, z, y, cap, mat)

    # ---- small parts, all facing the player
    def screw(self, x, y, z, r=0.0032, mat="amp_chrome2"):
        with self.facing("screw", x, y, z):
            self.turned("screw_head", [(r, 0), (r * .92, r * .30), (r * .5, r * .48)], mat, 8)

    def chicken(self, x, y, z, size, mat, mark, turn, skirt=1.0):
        """The pointer knob of the plugins' amps: a domed skirt, the pointer moulded across it, a line on its tip.
        size: 1 is a pointer 20.5 mm long; skirt: how much wider its base is than a pedal's."""
        s = size * MM
        with self.facing("knob", x, y, z, turn):
            R = 6.2 * s * skirt
            self.turned("skirt", [(R, 0), (R, .0016 * size), (R * .95, .0027 * size), (R * .80, .0048 * size), (R * .50, .0066 * size)], mat, 24)
            rows = [(-10.6, 3.2, 2.5, 8.6, .6), (-10.1, 3.5, 2.75, 9.5, .5), (-6.5, 3.35, 2.4, 10.3, .6), (1.0, 2.7, 1.75, 10.6, 1.6), (4.5, 2.0, 1.25, 10.1, 2.2), (7.5, 1.35, .85, 9.2, 2.8), (9.9, .80, .5, 7.8, 3.4)]
            ring = lambda q: [(sx * s, q[0] * s, sz * s) for sx, sz in ((-q[1], q[4]), (q[1], q[4]), (q[2], q[3] - .5), (q[2] * .55, q[3]), (-q[2] * .55, q[3]), (-q[2], q[3] - .5))]
            n, v = 6, [p for q in rows for p in ring(q)]
            f = [(a * n + i, (a + 1) * n + i, (a + 1) * n + (i + 1) % n, a * n + (i + 1) % n) for a in range(len(rows) - 1) for i in range(n)]
            f += [tuple(range(n)), tuple((len(rows) - 1) * n + i for i in range(n))[::-1]]
            self.mesh("pointer", v, f, mat, 32)
            h = lambda t: float(np.interp(t, [q[0] for q in rows], [q[3] for q in rows])) + .08
            self.mesh("mark", [(sx * .38 * s, t * s, h(t) * s) for t in (4.5, 7.5, 9.7) for sx in (-1, 1)], [(0, 1, 3, 2), (2, 3, 5, 4)], mark)

    def spun(self, x, y, z, r, turn):
        """The all-metal head's knob: a plain black turned cap with a white line."""
        with self.facing("knob", x, y, z, turn):
            self.turned("skirt", [(r, 0), (r, .014), (r * .97, .0152), (r * .93, .0155), (r * .90, .0149)], "knob_spun", 36, close=False)
            self.turned("cap", [(r * .90, .0149), (r * .05, .0146)], "knob_spun", 36)
            self.mesh("mark", [(-.0009, r * .42, .01525), (.0009, r * .42, .01525), (.0009, r * .88, .0154), (-.0009, r * .88, .0154)], [(0, 1, 2, 3)], "amp_ink_white")

    def toggle(self, x, y, z, up=True, size=1.0):
        s = size
        with self.facing("toggle", x, y, z):
            self.turned("nut", [(.0075 * s, 0), (.0075 * s, .0025 * s), (.0066 * s, .0034 * s)], "amp_chrome2", 6, 20)
            self.turned("collar", [(.0044 * s, .003 * s), (.0044 * s, .0062 * s), (.0036 * s, .0068 * s)], "amp_chrome2", 14)
        lean = .0075 * s * (1 if up else -1)
        q = np.array([(0, 0), (.45, .40), (.85, .85), (1, 1)])
        n, rr, v = 8, (.0015, .0018, .0025, .0014), []
        for (a, b), r in zip(q, rr):
            v += [(x + r * s * cos(2 * pi * i / n), y - .006 * s - .013 * s * a, z + lean * b + r * s * sin(2 * pi * i / n)) for i in range(n)]
        f = [(a * n + i, a * n + (i + 1) % n, (a + 1) * n + (i + 1) % n, (a + 1) * n + i) for a in range(3) for i in range(n)] + [tuple(3 * n + i for i in range(n))]
        self.mesh("lever", v, f, "amp_chrome2")

    def jack(self, x, y, z):
        """The input: its name and place are what the pedalboard's lead looks for (pedals.jack_of)."""
        with self.facing("jack_fixed", x, y, z):
            self.turned("amp_input", [(.0095, 0), (.0095, .0030), (.0086, .0040)], "amp_chrome2", 6, 20)
            self.turned("jack_tube", [(.0066, .003), (.0066, .0085), (.0058, .0090), (.0034, .0090)], "amp_chrome2", 18, close=False)
            self.turned("jack_hole", [(.0034, .0088)], "amp_gap", 12)

    def rocker(self, x, y, z, w=.022, h=.032):
        self.block("rocker_bezel", w + .007, h + .008, y, y - .0035, "amp_black", x, z, r=.003, e=.001)
        hw, v = w / 2, []
        for zz, yy in ((-h / 2, .0060), (-h / 4, .0068), (0, .0052), (h / 2, .0105)):
            v += [(x - hw, y - yy, z + zz), (x + hw, y - yy, z + zz)]
        v += [(x - hw, y, z - h / 2), (x + hw, y, z - h / 2), (x - hw, y, z + h / 2), (x + hw, y, z + h / 2)]
        self.mesh("rocker", v, [(0, 1, 3, 2), (2, 3, 5, 4), (4, 5, 7, 6), (8, 9, 1, 0), (6, 7, 11, 10), (8, 0, 2, 4, 6, 10), (1, 9, 11, 7, 5, 3)], "rocker_red", 10)

    def scale(self, x, y, z, r, mat, dots=11, size=.0009, line=0.0):
        """The ring of small marks round a knob, open at the bottom."""
        v, f = [], []
        for k in range(dots):
            a = radians(225 - 270 * k / (dots - 1))
            b = len(v)
            v += [(x + r * cos(a) + size * cos(q * pi / 3), y, z + r * sin(a) + size * sin(q * pi / 3)) for q in range(6)]
            f.append(tuple(range(b, b + 6)))
        if line:                                              # the thin ring the marks sit on
            b, n = len(v), 30
            v += [(x + q * cos(radians(225 - 270 * k / n)), y + .00002, z + q * sin(radians(225 - 270 * k / n))) for k in range(n + 1) for q in (r - line / 2, r + line / 2)]
            f += [(b + 2 * k, b + 2 * k + 2, b + 2 * k + 3, b + 2 * k + 1) for k in range(n)]
        self.mesh("scale", v, f, mat)

    def foot(self, x, y, z, r=.021, h=.02):
        with self.at("foot", (x, y, z - h)):
            self.turned("foot_rubber", [(r * .86, 0), (r * .93, .001), (r, h)], "amp_rubber", 20, close=False)
            self.mesh("foot_sole", [(r * .86 * cos(-2 * pi * i / 20), r * .86 * sin(-2 * pi * i / 20), 0) for i in range(20)], [tuple(range(20))], "amp_rubber")

    def corner(self, x, y, z, sx, sy, sz, mat, L=.036, r=.010, proud=.0014):
        """A pressed metal corner over three sides, cut away between its arms, with a screw in each arm seen."""
        g = [0, r * .3, r * .65, r, L * .62, L]
        v, f, seen = [], [], {}

        def pt(p):
            key = tuple(round(c, 6) for c in p)
            if key not in seen:
                q = np.maximum(p, r)
                n = np.array(p) - q
                n = n / np.linalg.norm(n)
                o = q + n * (r + proud)
                seen[key] = len(v)
                v.append((x - sx * o[0], y - sy * o[1], z - sz * o[2]))
            return seen[key]
        flip = sx * sy * sz > 0
        for axis in range(3):
            for i in range(5):
                for j in range(5):
                    if i == 4 and j == 4:
                        continue
                    q = []
                    for a, b in ((i, j), (i + 1, j), (i + 1, j + 1), (i, j + 1)):
                        p = [0.0, 0.0, 0.0]
                        p[(axis + 1) % 3], p[(axis + 2) % 3] = g[a], g[b]
                        q.append(pt(p))
                    f.append(tuple(q if flip else q[::-1]))
        edges = {}                                            # the pressed metal's own thickness, down to the covering
        for q in f:
            for a, b in zip(q, q[1:] + q[:1]):
                edges[(a, b)] = 1
        rim = [(a, b) for a, b in edges if (b, a) not in edges]
        low = {}
        for a in {a for e in rim for a in e}:
            p = (np.array(v[a]) - (x, y, z)) * (-sx, -sy, -sz)
            p = np.where(p < 0, p + proud + .0004, p)
            low[a] = len(v)
            v.append((x - sx * p[0], y - sy * p[1], z - sz * p[2]))
        f += [(b, a, low[a], low[b]) for a, b in rim]
        self.mesh("corner", v, f, mat, 45)
        self.screw(x - sx * L * .80, y + sy * (proud if sy < 0 else 0) * 1.0, z - sz * L * .30, r=.0030, mat=mat) if sy < 0 else None
        with self.at("screw", (x + sx * proud, y - sy * L * .80, z - sz * L * .30), (0, sx * pi / 2, 0)):
            self.turned("screw_head", [(.003, 0), (.0027, .0009), (.0015, .0015)], mat, 8)

    # ---- bodies
    def shell(self, w, h, d, t, depth, mat, r=.010, edge=.009, z0=0.0):
        """The covered box, open at the front: its edges and corners round, its mouth depth deep."""
        y0, y1, cz = d / 2, -d / 2, z0 + h / 2
        s = [(w - 2 * edge, h - 2 * edge, r, cz, y0)]
        for k in (1, 2, 3):                                   # the back edge, then the front one
            a = radians(30 * k)
            i = edge * (1 - sin(a))
            s.append((w - 2 * i, h - 2 * i, r, cz, y0 - edge * (1 - cos(a))))
        for k in range(4):
            a = radians(30 * k)
            i = edge * (1 - cos(a))
            s.append((w - 2 * i, h - 2 * i, r, cz, y1 + edge * (1 - sin(a))))
        e = min(.003, (t - edge) / 2 if t > edge + .002 else .001)
        s += [(w - 2 * (t - e), h - 2 * (t - e), .003, cz, y1), (w - 2 * t, h - 2 * t, .0025, cz, y1 + e), (w - 2 * t, h - 2 * t, .0025, cz, y1 + depth)]
        self.frame("shell", s, mat, 4, back=True)

    def see_through(self, name, w, h, cx, cz, y, mat, behind=None, gap=.0018):
        """A flat sheet with a cut-out picture, and the same sheet again, darker, just behind it: its thickness."""
        q = lambda yy: [(cx - w / 2, yy, cz - h / 2), (cx + w / 2, yy, cz - h / 2), (cx + w / 2, yy, cz + h / 2), (cx - w / 2, yy, cz + h / 2)]
        if behind:
            self.mesh(name + "_edge", q(y + gap), [(0, 1, 2, 3)], behind)
        self.mesh(name, q(y), [(0, 1, 2, 3)], mat)

    def speaker(self, x, y, z, r, kind="ridged", seg=40):
        """Facing the player, its frame's face at y. ridged: rings pressed in the cone, a small cap; domed: a big one."""
        with self.facing("speaker", x, y, z):
            p = [(r, 0), (r, .004), (r * .985, .0055), (r * .90, .0055), (r * .885, .004)]
            self.turned("speaker_frame", p, "speaker_rim", seg, close=False)
            roll = [(r * .885, .004), (r * .86, .0075), (r * .82, .0088), (r * .78, .0072), (r * .755, .0025)]
            self.turned("surround", roll, "speaker_paper", seg, close=False, smooth=60)
            if kind == "ridged":
                cone, fall = [], lambda q: .0015 - .30 * r * (.74 - q)      # nine rings pressed in the paper
                for k in range(9):
                    q = .745 - .058 * k
                    cone += [(r * q, fall(q) - .0012), (r * (q - .020), fall(q - .020) + .0014), (r * (q - .038), fall(q - .038) + .0010)]
                self.turned("cone", cone, "speaker_rim", seg, 32, close=False)
                low = cone[-1][1]
                self.turned("cone_foot", [cone[-1], (r * .17, low - .12 * r)], "speaker_paper", seg, close=False)
                self.turned("cap", [(r * .17, low - .12 * r), (r * .155, low - .05 * r), (r * .11, low - .01 * r), (r * .05, low + .005 * r)], "speaker_cap", 24, 60)
            else:
                self.turned("cone", [(r * .74, .002), (r * .50, -.030 * r * 8 * .6)], "speaker_rim", seg, close=False)
                b = -.030 * r * 8 * .6
                self.turned("cap", [(r * .50, b)] + [(r * .50 * cos(radians(a)), b + r * .20 * sin(radians(a))) for a in (15, 32, 50, 70, 84)], "speaker_cap", seg, 60)
        for k in range(8):
            a = radians(22.5 + 45 * k)
            self.screw(x + r * .943 * cos(a), y - .0055, z + r * .943 * sin(a), .0032, "amp_black_steel")

    def baffle(self, x, y, z, w, h, cx, cz, r, seg=40):
        """The board one speaker sits in: w x h round (x, z), with a round hole of r at (cx, cz)."""
        ring = []
        for i in range(seg):
            c, q = cos(2 * pi * i / seg), sin(2 * pi * i / seg)
            t = min((x + (w / 2 if c > 0 else -w / 2) - cx) / c if abs(c) > 1e-9 else 9, (z + (h / 2 if q > 0 else -h / 2) - cz) / q if abs(q) > 1e-9 else 9)
            ring.append((cx + c * t, cz + q * t))
        for px, pz in ((1, 1), (-1, 1), (-1, -1), (1, -1)):                    # the nearest points to the corners
            c = (x + px * w / 2, z + pz * h / 2)
            ring[min(range(seg), key=lambda i: math.hypot(ring[i][0] - c[0], ring[i][1] - c[1]))] = c
        self.loft("baffle", [[(a, y, b) for a, b in ring], [(cx + r * cos(2 * pi * i / seg), y, cz + r * sin(2 * pi * i / seg)) for i in range(seg)]], "baffle_black")

    def valve(self, x, y, z, h, r, seg=16):
        with self.at("valve", (x, y, z)):
            self.turned("valve_base", [(r * .95, 0), (r * .95, h * .10), (r * .88, h * .12)], "amp_black", seg)
            self.turned("valve_plate", [(r * .58, h * .20), (r * .58, h * .68)], "valve_grey", 8, 20)
            self.turned("valve_hot", [(r * .30, h * .13), (r * .30, h * .19)], "valve_hot", 8)
            self.turned("valve_hot", [(r * .34, h * .70), (r * .34, h * .74)], "valve_hot", 8)
            self.turned("valve_top", [(r * .62, h * .90), (r * .45, h * .95), (r * .2, h * .975)], "valve_silver", seg)
            self.turned("valve_glass", [(r * .86, h * .12), (r, h * .24), (r, h * .74), (r * .90, h * .86), (r * .62, h * .95), (r * .25, h)], "valve_glass2", seg, 60)

    def transformer(self, x, y, z, w, d, h, mat):
        self.slab("transformer", (w, d, h), (x, y, z), mat, .003)
        self.slab("transformer_band", (w * 1.08, d * .5, h * .62), (x, y, z + h * .19), mat, .002)

    # ---- handles
    def strap(self, half, z, rise, mat, w=.022, h=.011, sag=0.0):
        n = 14
        path = [(half * (2 * k / n - 1), 0, z + rise * (1 - (2 * k / n - 1) ** 2) ** .9 + sag) for k in range(n + 1)]
        self.sweep("strap", path, [(a * w / 2, b * h / 2) for a, b in ((-.75, -1), (.75, -1), (1, -.4), (1, .4), (.7, 1), (0, 1.25), (-.7, 1), (-1, .4), (-1, -.4))], mat)

    def moulded_handle(self, half, z, mat):
        """A leather handle cut in one piece: an arch widening to a foot at each end, each foot on a chrome pin."""
        n, v = 18, []
        for k in range(n + 1):
            t = 2 * k / n - 1
            mid, thick = z + .011 + .030 * (1 - t * t), .0052 + .0050 * step(.70, .92, abs(t)) - .0055 * step(.96, 1.0, abs(t))
            wide = .0125 - .003 * step(.96, 1.0, abs(t))
            lean = -2 * t * .030 / half                          # the arch's slope: each ring square to it
            c = 1 / math.hypot(1, lean)
            for a, q in ((-.82, -1), (.82, -1), (1, -.6), (1, .6), (.82, 1), (-.82, 1), (-1, .6), (-1, -.6)):
                v.append((half * t - lean * c * q * thick, a * wide, mid + c * q * thick))
        m = 8
        f = [(a * m + i, (a + 1) * m + i, (a + 1) * m + (i + 1) % m, a * m + (i + 1) % m) for a in range(n) for i in range(m)]
        self.mesh("strap", v, [q[::-1] for q in f] + [tuple(range(m))[::-1], tuple(n * m + i for i in range(m))], mat, 50)
        for s in (-1, 1):
            with self.at("pin", (s * half * .88, 0, z)):
                self.turned("handle_pin", [(.0095, 0), (.0095, .003), (.0045, .005), (.0045, .012)], "amp_chrome2", 12)


# ----------------------------------------------------------------------------- the amps
def turn_of(i, n=7):
    """Each knob set a little differently, the same every time."""
    return radians((-38, 14, -52, 30, -12, 46, -28, 38, 4)[i % 9])


def tone_king(b, colour):
    s, fr, pa, cl, kn, ink = TK[colour]
    w, h, d, t = .6, .5, .26, .0125
    shell, frame, panel, cloth = "tk2_shell_" + colour, "tk2_frame_" + fr.strip("#").lower(), "tk2_panel_" + pa.strip("#").lower(), "tk2_cloth_" + cl
    knob, ink = "knob_%s2" % kn, "amp_ink_" + ink
    front = -d / 2
    X = lambda f: (f - .5) * w
    ph, pz = .055, .4595
    with b.at("tone_king_" + colour, (0, 0, .02)):
        b.shell(w, h, d, t, .060, shell, edge=.007)
        y = front + .016                                                       # the panel: a pale sheet, dark fields on it
        iw = w - 2 * t
        b.block("panel", iw, ph, y + .012, y, "panel_line", cz=pz, r=.001, e=.0004, seg=1)
        for a, c in ((.0235, .103), (.1065, .290), (.2945, .352), (.3565, .540), (.5445, .615), (.6195, .745), (.7495, .9765)):
            b.block("field", X(c) - X(a), ph - .004, y, y - .0005, panel, cx=(X(a) + X(c)) / 2, cz=pz, r=.003, e=.0002, seg=2)
        y -= .0006
        for i, (f, word) in enumerate(zip((.135, .197, .259, .3945, .4565, .5185, .580, .6505, .7145), ("VOLUME", "TONE", "MID BITE", "VOLUME", "TREBLE", "BASS", "REVERB", "SPEED", "DEPTH"))):
            b.scale(X(f), y, pz - .001, .0170, ink, line=.0004)
            b.chicken(X(f), y, pz - .001, 1.75, knob, "amp_ink_dark", turn_of(i), 1.20)
            b.word(word, X(f), pz - .0225, y, 2.6, ink)
        for x0, x1, word in ((.112, .284, "LEAD CHANNEL"), (.362, .534, "RHYTHM CHANNEL"), (.625, .740, "TREMOLO")):
            m, half = (x0 + x1) / 2, len(word) * .0013 + .004                 # a thin bracket either side of the heading
            b.word(word, X(m), pz + .0215, y, 2.6, ink)
            for e0, e1 in ((X(x0) + .003, X(m) - half), (X(m) + half, X(x1) - .003)):
                b.mesh("rule", [(e0, y, pz + .0212), (e1, y, pz + .0212), (e1, y, pz + .0218), (e0, y, pz + .0218)], [(0, 1, 2, 3)], ink)
        b.toggle(X(.3235), y, pz, size=1.15)
        b.word("LEAD", X(.3235), pz + .0135, y, 2.4, ink)
        b.word("RHYTHM", X(.3235), pz - .0150, y, 2.4, ink)
        b.word("INSTRUMENT", X(.064), pz - .0225, y, 2.4, ink)
        b.jack(-.255, front + .014, pz + .004)
        with b.facing("lamp", X(.932), y, pz):
            b.turned("lamp_bezel", [(.0125, 0), (.0125, .003), (.0105, .0045), (.0098, .0040)], "amp_chrome2", 24, close=False)
            b.turned("lamp", [(.0098, .003), (.0094, .0065), (.0075, .0090), (.0040, .0105)], "lamp_pearl", 20, 60)
        # the frame round the cloth, in one piece
        z1, z0 = pz - ph / 2 - .0008, t
        fh, fz, fy = z1 - z0, (z0 + z1) / 2, front + .010
        ow, oh, oz = X(.9235) - X(.0765), .3650, .2325
        b.frame("frame", [(iw, fh, .001, fz, fy + .020), (iw, fh, .001, fz, fy + .002), (iw - .003, fh - .003, .001, fz, fy),
                          (ow + .006, oh + .006, .021, oz, fy), (ow + .002, oh + .002, .019, oz, fy + .0012), (ow, oh, .018, oz, fy + .004), (ow, oh, .018, oz, fy + .016)], frame, 6)
        b.see_through("grille", ow + .004, oh + .004, 0, oz, fy + .014, cloth)
        # the handle: folded metal ends, a padded strap bowed between them
        for sx in (-1, 1):
            v = [(sx * x, yy, h + z) for yy in (-.017, .017) for x, z in ((.076, 0), (.134, 0), (.126, .010), (.076, .013))]
            f = [(0, 1, 2, 3), (7, 6, 5, 4), (0, 3, 7, 4), (3, 2, 6, 7), (2, 1, 5, 6)]
            b.mesh("handle_cap", v, f if sx > 0 else [q[::-1] for q in f], "amp_steel_grey", 10)
            for x in (.088, .110):
                b.screw(sx * x, -.0172, h + .006, .0022)
            b.rod("handle_wire", [(sx * .084, 0, h + .006), (sx * .074, 0, h + .009), (sx * .066, 0, h + .014)], .0032, "amp_chrome2", 8)
        b.strap(.068, h + .013, .020, "leather_black2", w=.026, h=.012)
        for sx in (-1, 1):
            for cy in (front + .05, d / 2 - .05):
                b.foot(sx * (w / 2 - .07), cy, 0.0)


HEADS = {     # width, height, the panel's share of it, shell, corners, jack hole..., the knobs' places across and words
    "clean": dict(w=.66, h=.290, panel=.25, shell="cover_croc", corner="amp_black_steel", face="panel_iron", knob=("knob_white2", "amp_ink_dark", 2.30, 1.10), ink="amp_ink_white", rocker=.823, toggle=.165, rules=(),
                  at=(.240, .337, .435, .534, .631, .728), words=("GAIN", "BASS", "MIDDLE", "TREBLE", "MASTER", "OUTPUT")),
    "crunch": dict(w=.66, h=.272, panel=.277, shell="cover_cream", corner="amp_chrome2", face="panel_iron_dark", knob=("knob_black2", "amp_ink_white", 2.00, .90), ink="amp_ink_white", rocker=.832, toggle=.136, rules=(.236, .475),
                   at=(.197, .277, .356, .435, .515, .595, .674, .752), words=("GAIN", "BASS", "MID", "TREBLE", "PRESENCE", "DEPTH", "MASTER", "OUTPUT")),
    "rhythm": dict(w=.66, h=.272, panel=.270, shell="cover_black", corner="amp_black_steel", face="panel_bone", knob=("knob_black2", "amp_ink_white", 2.00, .90), ink="amp_ink_dark", rocker=.833, toggle=None, rules=(.195, .453),
                   at=(.149, .237, .325, .409, .496, .584, .668, .754), words=("GAIN", "BASS", "MID", "TREBLE", "RESONANCE", "PRESENCE", "MASTER", "OUTPUT")),
    "lead": dict(w=.58, h=.242, panel=.345, shell="chassis_black", corner=None, face="chassis_black", knob=None, ink="amp_ink_white", rocker=.840, toggle=None, rules=(),
                 at=(.154, .273, .392, .510, .630, .747), words=("GAIN", "BASS", "MIDDLE", "TREBLE", "MASTER", "OUTPUT")),
}


NOLLY_HEAD_W = float(os.environ.get("NOLLY_HEAD_W", "0.59"))  # the owner, 2026-12-14: the guitar heads this wide (the plugin's are
# ~80 % of the cab; 0.66 before), their height with it; the knobs' places are shares of the width, the knobs keep their
# real size; lead as it is (0.58). NOLLY_HEAD_W=0: the heads as they were


def nolly_head(b, kind):
    k = HEADS[kind]
    if NOLLY_HEAD_W and kind != "lead":
        k = dict(k, w=NOLLY_HEAD_W, h=k["h"] * NOLLY_HEAD_W / k["w"])
    w, h, d, t = k["w"], k["h"], .23, .021 if kind != "lead" else .0035
    front = -d / 2
    X = lambda f: (f - .5) * w
    iw, ph = w - 2 * t, h * k["panel"]
    with b.at("nolly_head_" + kind, (0, 0, .022)):
        if kind == "lead":                                                     # folded steel: a cage on a chassis
            b.shell(w, h - ph, d, .0022, d - .010, "chassis_black", r=.006, edge=.0016, z0=ph)
            b.block("panel", w - .006, ph - .003, d / 2 - .004, front, "chassis_black", cz=ph / 2, r=.004, e=.0025, seg=4, back=True)
            y, zc = front - .0003, ph * .50
            uz, uh = ph + (h - ph) / 2, h - ph
            gw, gh = w - .030, uh - .034                                       # the rolled edge round the holes
            b.frame("cage_rim", [(w - .0045, uh - .0045, .004, uz, front + .0012), (w - .0045, uh - .0045, .004, uz, front + .0006), (gw, gh, .0006, uz, front + .0006)], "chassis_black", 2)
            b.see_through("grille", gw, gh, 0, uz, front + .0006, "plate_holes", "plate_holes_edge", .0012)
            for sx in (-1, 1):
                with b.at("screw", (sx * (w / 2), front + .02, ph * .75), (0, sx * pi / 2, 0)):
                    b.turned("screw_head", [(.004, 0), (.0036, .0015), (.002, .0022)], "amp_chrome2", 8)
            b.slab("chassis", (w - .012, d - .020, .003), (0, 0, ph), "chassis_dark", .0006, 1)
            b.mesh("liner", [(-w / 2 + .003, d / 2 - .011, ph), (w / 2 - .003, d / 2 - .011, ph), (w / 2 - .003, d / 2 - .011, h - .003), (-w / 2 + .003, d / 2 - .011, h - .003)], [(0, 1, 2, 3)], "baffle_black")
            floor = ph + .003
        else:
            b.shell(w, h, d, t, d - 2 * .018, k["shell"])
            b.mesh("liner", [(-iw / 2, d / 2 - .0185, t), (iw / 2, d / 2 - .0185, t), (iw / 2, d / 2 - .0185, h - t), (-iw / 2, d / 2 - .0185, h - t)], [(0, 1, 2, 3)], "baffle_black")
            y0, zc = front + .018, t + ph * .46
            b.block("panel", iw - .001, ph, y0 + .010, y0, k["face"], cz=t + ph / 2, r=.001, e=.0006, seg=1)
            y = y0 - .0002
            uz, uh = t + ph + (h - 2 * t - ph) / 2, h - 2 * t - ph
            floor = t + ph + .003
            if kind == "clean":                                                # a padded front in the same covering
                b.block("face", iw - .004, uh - .004, y0 + .022, y0 + .002, k["shell"], cz=uz, r=.003, e=.005, seg=2)
            else:
                plate = "plate_cream" if kind == "crunch" else "plate_black"
                gw, gh, yy = iw - .026, uh - .020, y0 + .004
                b.frame("grille_rim", [(iw - .001, uh - .001, .0008, uz, yy + .002), (iw - .001, uh - .001, .0008, uz, yy), (gw, gh, .0006, uz, yy)], plate + "_solid", 1)
                b.see_through("grille", gw, gh, 0, uz, yy, plate, plate + "_edge", .0020)
                for sx in (-1, 1):
                    for sz in (-1, 1):
                        b.screw(sx * (iw / 2 - .007), yy, uz + sz * (uh / 2 - .006), .0034, "amp_black_steel")
                b.slab("chassis", (iw, d - .060, .003), (0, .008, t + ph), "chassis_grey" if kind == "crunch" else "chassis_dark", .0006, 1)
        # what shows through the plate
        if kind != "clean":
            up = uh - .020
            iron = "transformer_pale" if kind == "crunch" else "transformer_black"
            for x, ww in ((-.205, .100), (0.0, .075), (.205, .100)) if kind != "lead" else ((-.185, .085), (0, .110), (.185, .085)):
                b.transformer(x, .045, floor, ww, .075, up * .62, iron)
            big = (-.115, -.040, .035, .110) if kind != "lead" else (-.125, -.045, .045, .125)
            for x in big:
                b.valve(x, -.020, floor, up * (.80 if kind != "crunch" else .72), .0185)
            for x in {"crunch": (-.150, .155), "rhythm": (-.190, -.110, -.035, .040, .115, .150), "lead": (-.160, -.085, .005, .085, .165)}[kind]:
                b.valve(x, -.058, floor, up * .46, .0105, 12)
        # the panel's own parts
        for i, (f, word) in enumerate(zip(k["at"], k["words"])):
            if kind == "lead":
                b.spun(X(f), y, zc, .0182, turn_of(i + 1))
                b.scale(X(f), y, zc, .0225, k["ink"], size=.0007)
                b.word(word, X(f), zc + .0285, y, 3.0, k["ink"])
            else:
                m, mark, size, wide = k["knob"]
                b.scale(X(f), y, zc, 9.6 * size * MM, k["ink"], size=.0008)
                b.chicken(X(f), y, zc, size, m, mark, turn_of(i + 2), wide)
                b.word(word, X(f), zc + ph * .40, y, 3.0, k["ink"])
        for f in k["rules"]:
            b.mesh("rule", [(X(f) - .0003, y, zc - ph * .28), (X(f) + .0003, y, zc - ph * .28), (X(f) + .0003, y, zc + ph * .34), (X(f) - .0003, y, zc + ph * .34)], [(0, 1, 2, 3)], k["ink"])
        if k["toggle"]:
            b.toggle(X(k["toggle"]), y, zc, size=1.25)
            b.word("BRIGHT", X(k["toggle"]), zc + ph * .28, y, 3.0, k["ink"])
        b.jack(-w / 2 + (.018 if kind != "lead" else .003) + .035, y, zc)
        b.rocker(X(k["rocker"]), y, zc, .022, ph * .46)
        # the handle
        if kind == "clean":
            for sx in (-1, 1):
                b.slab("handle_cap", (.062, .034, .0115), (sx * .143, 0, h), "amp_steel_grey", .0015)
            b.strap(.116, h + .0055, .0125, "leather_black2", w=.022, h=.0065)
        elif kind == "lead":
            n, hh, hw, r = 5, .042, .105, .009
            arc = [(-hw + r - r * cos(radians(90 * q / n)), 0, h + hh - r + r * sin(radians(90 * q / n))) for q in range(n + 1)]
            b.rod("bail", [(-hw, 0, h - .001)] + arc + [(-x, yy, z) for x, yy, z in arc[::-1]] + [(hw, 0, h - .001)], .0036, "amp_steel_grey", 10)
        else:
            b.moulded_handle(.096, h, "leather_tan" if kind == "crunch" else "leather_black2")
        if k["corner"]:
            for sx in (-1, 1):
                for sz, z in ((1, h), (-1, 0)):
                    for sy, cy in ((-1, front), (1, d / 2)):
                        b.corner(sx * w / 2, cy, z, sx, sy, sz, k["corner"])
        for sx in (-1, 1):
            for cy in (front + .05, d / 2 - .05):
                b.foot(sx * (w / 2 - .09), cy, 0.0, .030 if kind != "lead" else .024, .022)


CAB = dict(w=.74, d=.34, tall=.74, low=.50)        # tall: the whole cab with its four speakers, the one in use (2026-12-10); low: only the upper two


def nolly_cab(b, kind, tall=True):
    w, d, h, t = CAB["w"], CAB["d"], CAB["tall" if tall else "low"], .032
    front, foot = -d / 2, .02
    shell, corner, grille, edge = {"clean": ("cover_croc", "amp_black_steel", "mesh_honeycomb", None), "crunch": ("cover_cream", "amp_chrome2", "cloth_grey_striped", None),
                                   "rhythm": ("cover_black", "amp_black_steel", "cloth_plain_black", None), "lead": ("cover_black", "amp_black_steel", "mesh_honeycomb", None)}[kind]
    with b.at("cab"):
        H, cz = h - foot, foot + (h - foot) / 2
        b.shell(w, H, d, t, .080, shell, r=.012, edge=.011, z0=foot)
        iw, ih = w - 2 * t, H - 2 * t
        b.see_through("grille", iw, ih, 0, cz, front + .016, grille)
        for sz in ((-1, 1) if tall else (0,)):
            for sx in (-1, 1):
                x, z = sx * iw * .25, cz + sz * ih * .25
                b.baffle(x, front + .046, z, iw / 2, ih / 2 if tall else ih, x, z, .150)
                b.speaker(x, front + .046, z, .152)
        for sx in (-1, 1):
            b.side_handle(sx * w / 2, sx, cz + .04)
            for sz, z in ((1, h), (-1, foot)):
                for sy, y in ((-1, front), (1, d / 2)):
                    b.corner(sx * w / 2, y, z, sx, sy, sz, corner, L=.044, r=.012)
            for y in (front + .06, d / 2 - .06):
                b.foot(sx * (w / 2 - .07), y, foot)


def side_handle(b, x, sx, z, y=0.0):
    """A black dish let into the side with a bar across it, upright."""
    with b.at("side_handle", (x, y, z), (0, 0, sx * pi / 2)):                 # its front looks out of the side
        b.frame("handle_dish", [(.122, .232, .014, 0, .001), (.122, .232, .014, 0, -.0022), (.116, .226, .012, 0, -.0032), (.092, .196, .012, 0, -.0032), (.084, .186, .010, 0, -.0004)], "amp_black", 3, front=True)
        b.slab("handle_bar", (.024, .010, .176), (0, -.004, -.088), "amp_black", .003)
        for q in (-1, 1):
            for p in (-1, 1):
                b.screw(q * .052, -.0032, p * .104, .0032, "amp_black_steel")


Build.side_handle = side_handle


def horn(b, x, y, z, s):
    """The treble horn: a square plate stood on its corner, screwed at each, a round throat in its middle."""
    y -= .012
    with b.facing("horn", x, y, z):
        sq = lambda q, zz: [(p[0] * cos(pi / 4) - p[1] * sin(pi / 4), p[0] * sin(pi / 4) + p[1] * cos(pi / 4), zz) for p in rrect(q, q, .010, 5)]
        n = 24
        rnd = lambda r, zz: [(r * cos(2 * pi * i / n + pi / 4), r * sin(2 * pi * i / n + pi / 4), zz) for i in range(n)]
        b.loft("horn_plate", [sq(s, -.012), sq(s, .003), sq(s - .003, .004), rnd(s * .40, .004), rnd(s * .37, .002), rnd(s * .20, -.0115)], "horn_plate")
        b.turned("horn_throat", [(s * .20, -.0114)], "amp_gap", 24)
    for k in range(4):
        a = pi / 2 * k
        b.screw(x + s * .58 * cos(a), y - .004, z + s * .58 * sin(a), .0034, "amp_black_steel")


def darkglass_one(b, w, h, d, z, rows, under):
    """One bass cab: stretched black metal over the whole front; behind it the speakers, the horn and the slots for air."""
    t, foot, front = .022, .02, -d / 2
    with b.at("dg_cab", (0, 0, z)):
        H, cz = h - foot, foot + (h - foot) / 2
        b.shell(w, H, d, t, .100, "cover_bass", r=.010, edge=.009, z0=foot)
        iw, ih = w - 2 * t, H - 2 * t
        yb = front + .050
        b.mesh("liner", [(-iw / 2, front + .0995, cz - ih / 2), (iw / 2, front + .0995, cz - ih / 2), (iw / 2, front + .0995, cz + ih / 2), (-iw / 2, front + .0995, cz + ih / 2)], [(0, 1, 2, 3)], "baffle_black")
        b.see_through("grille", iw - .004, ih - .004, 0, cz, front + .012, "mesh_expanded")
        b.frame("grille_rim", [(iw, ih, .004, cz, front + .018), (iw, ih, .004, cz, front + .009), (iw - .012, ih - .012, .004, cz, front + .009), (iw - .012, ih - .012, .004, cz, front + .013)], "amp_black_steel", 2)

        def slot(zz, hh):
            b.mesh("slot", [(-iw / 2, yb - .001, zz), (iw / 2, yb - .001, zz), (iw / 2, yb - .001, zz + hh), (-iw / 2, yb - .001, zz + hh)], [(0, 1, 2, 3)], "amp_gap")
            b.slab("slot_board", (iw, .024, .012), (0, yb - .012, zz + hh), "cover_bass", .002)
            for sx in (-1, 1):
                b.slab("slot_post", (.012, .024, hh), (sx * iw * .16, yb - .012, zz), "cover_bass", .001, 1)
        low = foot + t
        if rows == 1:
            slot(low, .030)
            r = .127
            for sx in (-1, 1):
                b.baffle(sx * iw * .25, yb, cz, iw / 2, ih, sx * iw * .25, low + .064 + r, r * .99)
                b.speaker(sx * iw * .25, yb, low + .064 + r, r)
            horn(b, 0, yb, low + ih - .078, .088)
        else:
            r, pitch = .1285, .2585
            slot(low, .026)
            slot(low + ih / 2 + .001, .026)
            for q in range(2):
                base = low + .040 + r + q * (ih / 2 + .001)
                for k in range(2):
                    for sx in (-1, 1):
                        row = 2 * q + k
                        b.baffle(sx * iw * .25, yb, (base + k * pitch if not k else base + pitch), iw / 2, pitch + .0005, sx * iw * .25, base + k * pitch, r * .99)
                        b.speaker(sx * iw * .25, yb, base + k * pitch, r, "domed")
                if q:
                    horn(b, 0, yb, base + pitch / 2, .098)
        for sx in (-1, 1):
            for sz, zz in ((-1, foot),) if under else ((1, h), (-1, foot)):
                for sy, y in ((-1, front), (1, d / 2)):
                    b.corner(sx * w / 2, y, zz, sx, sy, sz, "amp_black_steel", L=.042)
            b.side_handle(sx * w / 2, sx, cz + (.02 if rows == 1 else .25), .045)          # (clear of the jack plate)
            for y in (front + .06, d / 2 - .06):
                b.foot(sx * (w / 2 - .07), y, foot)


def darkglass_cab(b, kind):
    if kind == "2x10":
        darkglass_one(b, .62, .46, .36, 0.0, 1, True)
        darkglass_one(b, .62, .46, .36, .46, 1, False)
    else:
        darkglass_one(b, .66, 1.22, .40, 0.0, 4, False)
    w, d = (.66, .40) if kind == "8x10" else (.62, .36)
    with b.at("jack_plate", (-w / 2, -d / 2 + .1, .26), (0, 0, -pi / 2)):      # low on the left side, near the front: input and output
        b.block("jack_plate", .070, .115, .0005, -.004, "amp_black_steel", r=.004, e=.001)
        for sx in (-1, 1):
            for sz in (-1, 1):
                b.screw(sx * .027, -.004, sz * .048, .0028)
        for k, z in enumerate((.022, -.022)):
            with b.facing("jack_fixed", 0, -.004, z):
                b.turned("amp_input" if k == 0 else "amp_jack", [(.0095, 0), (.0095, .003), (.0086, .004)], "amp_chrome2", 6, 20)
                b.turned("jack_tube", [(.0066, .003), (.0066, .0085), (.0058, .009), (.0034, .009)], "amp_chrome2", 18, close=False)
                b.turned("jack_hole", [(.0034, .0088)], "amp_gap", 12)


def plain_amp(b, kind):
    """The amp of a player whose plugin the app does not know: nobody's in particular, black, no words, no name.
    combo: one speaker under a row of knobs; basscab: four speakers with a small head on them."""
    if kind == "combo":
        w, h, d, z0, n = .54, .45, .25, 0.0, 1
    else:
        w, h, d, z0, n = .60, .62, .38, 0.0, 2
    t, front, foot = .020, -d / 2, .02

    def panel(iw, ph, pz, y, knobs):
        b.block("panel", iw - .001, ph, y + .012, y, "panel_iron_dark", cz=pz, r=.001, e=.0005, seg=1)
        for i in range(knobs):
            x = (i - (knobs - 1) / 2) * .050 + .010
            b.scale(x, y - .0002, pz, .0185, "amp_ink_white", size=.0007)
            b.spun(x, y - .0002, pz, .0140, turn_of(i + 1))
        b.jack(-iw / 2 + .034, y - .0002, pz)
        b.toggle(iw / 2 - .038, y - .0002, pz, size=1.1)

    with b.at("plain_" + kind, (0, 0, 0)):
        H = h - foot
        b.shell(w, H, d, t, .060, "cover_black", r=.010, edge=.009, z0=foot)
        iw, top = w - 2 * t, h - t
        if kind == "combo":
            panel(iw, .060, top - .030, front + .014, 6)
            top -= .064
        gz, gh = (foot + t + top) / 2, top - foot - t
        b.mesh("liner", [(-iw / 2, front + .0595, foot + t), (iw / 2, front + .0595, foot + t), (iw / 2, front + .0595, top), (-iw / 2, front + .0595, top)], [(0, 1, 2, 3)], "baffle_black")
        b.see_through("grille", iw, gh, 0, gz, front + .014, "cloth_plain_black")
        for sz in ((-1, 1) if n == 2 else (0,)):
            for sx in ((-1, 1) if n == 2 else (0,)):
                x, z, r = sx * iw * .25, gz + sz * gh * .25, .127 if n == 2 else .150
                b.baffle(x, front + .044, z, iw / n, gh / n, x, z, r * .99)
                b.speaker(x, front + .044, z, r)
        for sx in (-1, 1):
            for sz, z in ((1, h), (-1, foot)):
                for sy, y in ((-1, front), (1, d / 2)):
                    b.corner(sx * w / 2, y, z, sx, sy, sz, "amp_black_steel", L=.036)
            for y in (front + .05, d / 2 - .05):
                b.foot(sx * (w / 2 - .06), y, foot)
            if n == 2:
                b.side_handle(sx * w / 2, sx, h * .62)
        if n == 1:
            for sx in (-1, 1):
                b.slab("handle_cap", (.050, .030, .010), (sx * .125, 0, h), "amp_black_steel", .0015)
            b.strap(.102, h + .005, .012, "leather_black2", w=.022, h=.007)
        else:                                                                  # the head: a low steel box on the cab
            hw, hh, hd = .44, .100, .26
            with b.at("plain_head", (0, .02, h + .012)):
                b.block("head", hw, hh, hd / 2, -hd / 2, "chassis_black", cz=hh / 2, r=.005, e=.003, seg=4, back=True)
                panel(hw - .030, hh - .026, hh / 2, -hd / 2 - .004, 5)
                for sx in (-1, 1):
                    for cy in (-hd / 2 + .04, hd / 2 - .04):
                        b.foot(sx * (hw / 2 - .05), cy, 0.0, .014, .012)


AMPS = {"plain_combo": lambda b: plain_amp(b, "combo"), "plain_basscab": lambda b: plain_amp(b, "basscab")}
for _c in TK:
    AMPS["tone_king_" + _c] = lambda b, c=_c: tone_king(b, c)
for _h in HEADS:
    AMPS["nolly_head_" + _h] = lambda b, c=_h: nolly_head(b, c)
    AMPS["nolly_cab_" + _h] = lambda b, c=_h: nolly_cab(b, c)
    AMPS["nolly_cab_low_" + _h] = lambda b, c=_h: nolly_cab(b, c, False)
AMPS["darkglass_2x10"] = lambda b: darkglass_cab(b, "2x10")
AMPS["darkglass_8x10"] = lambda b: darkglass_cab(b, "8x10")


def build(name):
    p = Plain()
    AMPS[name](Build(p))
    return p


LETTER = 26          # triangles a printed letter comes to in Blender (Roboto at the pedals' smallest setting), for the figures here


def figures(name):
    p = build(name)
    tri = sum(len(q) - 2 for _, _, f, _, _ in p.parts for q in f)
    tiles = {MATS[m]["tile"] for *_, m in p.parts if MATS[m]["tile"]}
    return tri, sum(len(s.replace(" ", "")) for s, *_ in p.words) * LETTER, tiles, {m for *_, m in p.parts}


# ----------------------------------------------------------------------------- Blender
class Scene:
    """Hands the shapes to Blender through art/render.py's helpers."""
    def __init__(self, RS):
        self.RS, self.open, self.images = RS, [], {}
        p = os.path.join(HERE, "fonts", "Roboto-Medium.ttf")
        self.font = next((f for f in bpy.data.fonts if f.filepath == p), None) or bpy.data.fonts.load(p)

    def push(self, name, loc, rot):
        g = self.RS["group"](name, loc, rot)
        g.__enter__()
        self.open.append(g)

    def pop(self):
        self.open.pop().__exit__(None, None, None)

    def picture(self, name, kind, a, alpha=None, srgb=False):
        key = "tile_amp_%s_%s" % (name, kind)
        if key not in bpy.data.images:
            h, w = a.shape[:2]
            im = bpy.data.images.new(key, w, h, alpha=alpha is not None)
            im.colorspace_settings.name = "sRGB" if srgb else "Non-Color"
            im.alpha_mode = "CHANNEL_PACKED"
            q = np.ones((h, w, 4), np.float32)
            q[..., :3] = np.clip(np.where(a <= .0031308, a * 12.92, 1.055 * np.maximum(a, 1e-9) ** (1 / 2.4) - .055) if srgb else a, 0, 1)
            if alpha is not None:
                q[..., 3] = alpha
            im.pixels.foreach_set(q.ravel())
            im.pack()
        return bpy.data.images[key]

    def material(self, name):
        full = "amp2_" + name
        if full in bpy.data.materials:
            return bpy.data.materials[full]
        s = MATS[name]
        kw = dict(emission=s["glow"], strength=s["strength"]) if "glow" in s else {}
        m = self.RS["pbr"](full, s["colour"], rough=s["rough"], metallic=s["metal"], clearcoat=s.get("clearcoat", 0.0), **kw)
        nt = m.node_tree
        pb, new, link = nt.nodes["Principled BSDF"], nt.nodes.new, nt.links.new
        if "alpha" in s:
            pb.inputs["Alpha"].default_value, m.blend_method = s["alpha"], "BLEND"
        if s["tile"]:
            t = tile(s["tile"])
            m["lr_tile"] = s["tile"]                                  # (the live room's export: a colour on a shared picture)
            colour = t["colour"] if t["colour"] is not None else np.ones((*t["alpha"].shape, 3))
            im = new("ShaderNodeTexImage")
            im.image = self.picture(s["tile"], "basecolor", colour, t["alpha"], True)
            mul = new("ShaderNodeMix")
            mul.data_type, mul.blend_type = "RGBA", "MULTIPLY"
            mul.inputs[0].default_value = 1.0
            mul.inputs[7].default_value = (*s["colour"], 1)
            link(im.outputs["Color"], mul.inputs[6])
            link(mul.outputs[2], pb.inputs["Base Color"])
            if t["alpha"] is not None:
                link(im.outputs["Alpha"], pb.inputs["Alpha"])
                m.blend_method = "BLEND"
            if t["normal"] is not None:
                ni, nm = new("ShaderNodeTexImage"), new("ShaderNodeNormalMap")
                ni.image = self.picture(s["tile"], "normal", t["normal"])
                link(ni.outputs["Color"], nm.inputs["Color"])
                link(nm.outputs["Normal"], pb.inputs["Normal"])
        return m

    def part(self, name, v, f, uv, mat, smooth):
        me = bpy.data.meshes.new(name)
        me.from_pydata([tuple(float(c) for c in p) for p in v], [], [tuple(q) for q in f])
        me.use_auto_smooth, me.auto_smooth_angle = True, radians(smooth)
        for p in me.polygons:
            p.use_smooth = True
        if uv:
            lay = me.uv_layers.new(name="UVMap")
            lay.data.foreach_set("uv", [c for q in uv for p in q for c in p])
        self.RS["place"](bpy.data.objects.new(name, me), (0, 0, 0), (0, 0, 0), self.material(mat))

    def word(self, s, x, z, y, cap, mat):
        cu = bpy.data.curves.new("w", "FONT")
        cu.body, cu.font, cu.size = s, self.font, cap * MM / 0.711
        cu.align_x, cu.resolution_u, cu.fill_mode, cu.space_character = "CENTER", 1, "FRONT", 1.06
        o = bpy.data.objects.new("w", cu)
        me = o.to_mesh()
        v = [(x + q.co.x, y - .00008, z + q.co.y - cap * MM / 2) for q in me.vertices]
        f = [tuple(p.vertices) for p in me.polygons]
        o.to_mesh_clear()
        bpy.data.objects.remove(o)
        bpy.data.curves.remove(cu)
        self.part("amp_print", v, f, None, mat, 38)


def install(RS):
    """Puts these amps in place of the old ones under the same names. A guitar head stands at RS["cab_top"]() over
    the floor; RS["NOLLY_CAB_LOW"] = True asks for the low cab."""
    to = lambda: Build(Scene(RS))

    def lead(x, y, z, back, floor):
        if RS.get("AMP_OWN_CABLE", True):          # a lead of its own only where no pedalboard brings one
            RS["cable"]([(x, y, z), (x, y - .035, z - .05), (x - .03, y - .05, floor + .06), (x - .06, y, floor), (x - .05, back, floor)], .004, RS["mat_rubber"]())

    def tk(colour):
        tone_king(to(), colour)
        lead(-.255, -.125, .48, .38, .004)

    RS.update(tone_king=tk, nolly_head=lambda kind: nolly_head(to(), kind), nolly_cab=lambda kind: nolly_cab(to(), kind, not RS.get("NOLLY_CAB_LOW")),
              darkglass_cab=lambda kind: darkglass_cab(to(), kind), plain_amp=lambda kind: plain_amp(to(), kind), cab_top=lambda: CAB["low" if RS.get("NOLLY_CAB_LOW") else "tall"])
    for c in TK:                                   # render.py's table tells its callers which colours there are
        RS["TONE_KING"].setdefault(c, {})
    return RS


def palette():
    """The plain colours of every amp side by side on one small picture, so an amp draws them all at once: where each
    material's patch is (u, v), and the picture's colour and its roughness and metal (linear). Glowing and see-through
    ones keep their own material."""
    names = [k for k, m in MATS.items() if not m["tile"] and "glow" not in m and "alpha" not in m]
    n, px = 8, 16
    assert len(names) <= n * n
    colour, orm, where = np.zeros((n * px, n * px, 3)), np.ones((n * px, n * px, 3)), {}
    for i, k in enumerate(names):
        r, c, m = i // n, i % n, MATS[k]
        patch = (slice(r * px, (r + 1) * px), slice(c * px, (c + 1) * px))
        colour[patch], orm[patch] = m["colour"], (1.0, m["rough"], m["metal"])
        where[k] = ((c + .5) / n, (r + .5) / n)
    return where, colour, orm


def boxes():
    """Writes every amp's box and click shapes into art/stage/gear_shapes.json, measured on these shapes. An item's frame is
    the catalogue's (stage_items.centred: an amp a little to the right of its spot, its lead's side free)."""
    import json, re
    p = os.path.join(HERE, "stage", "gear_shapes.json")
    doc = json.load(open(p))
    right = {"toneking": .08, "nolly": .035, "darkglass": 0.0}
    extent = {n: (lambda v: (v.min(0), v.max(0)))(np.concatenate([q[1] for q in build(n).parts])) for n in AMPS}
    r = lambda v: [round(float(c), 3) + 0.0 for c in v]
    ids = [i for g in doc["items"] if g["kind"] == "amp" for i in g["ids"]]
    ids += [i for i in ("toneking_black",) if i not in ids]
    out, seen = [], {}
    for i in ids:
        a = i.split("_")
        stack = {"toneking": [("tone_king_" + a[1], (0, 0, 0))], "darkglass": [("darkglass_" + a[1], (0, 0, 0))],
                 "nolly": [("nolly_cab_" + a[-1], (0, 0, 0)), ("nolly_head_" + a[1], (0, .01, CAB["tall"]))]}[a[0]]
        shapes, lo, hi = [], [], []
        for n, at in stack:
            l, h = extent[n][0] + at + (right[a[0]], 0, 0), extent[n][1] + at + (right[a[0]], 0, 0)
            lo.append(l), hi.append(h)
            shapes.append({"type": "box", "at": r((l + h) / 2), "size": r(h - l)})
        rec = {"kind": "amp", "measured": True, "keep": r(np.min(lo, 0)) + r(np.max(hi, 0)), "shapes": shapes}
        key = json.dumps(rec)
        if key in seen:
            seen[key]["ids"].append(i)
        else:
            out.append(seen.setdefault(key, {"ids": [i], **rec}))
    rest = [g for g in doc["items"] if g["kind"] != "amp"]
    line = lambda g: "  " + json.dumps(g)
    with open(p, "w") as f:
        f.write('{\n "note": %s,\n "items": [\n%s\n ]\n}\n' % (json.dumps(doc["note"]), ",\n".join(line(g) for g in out + rest)))
    print("%d amps measured, %d different boxes" % (len(ids), len(out)))


if __name__ == "__main__":
    if "--boxes" in sys.argv:
        sys.exit(boxes())
    used = set()
    print("%-24s %9s %8s %10s  pictures" % ("amp", "triangles", "letters", "materials"))
    for n in AMPS:
        tri, let, tiles, mats = figures(n)
        used |= tiles
        print("%-24s %9d %8d %10d  %.2f MB  %s" % (n, tri, let, len(mats), sum(tile_bytes(t) for t in tiles) / 1e6, ", ".join(sorted(tiles))))
    print("all pictures once: %.2f MB in %d" % (sum(tile_bytes(t) for t in used) / 1e6, len(used)))

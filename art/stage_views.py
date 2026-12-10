"""Each place's own view: a camera at eye height that has the place's whole rig in frame, found and checked.

The owner (2026-12-10): "when we move to the close up view we get the entire rig in the image and the drums should move to
behind the kit". A rig is everything a place can hold at its largest: the instrument on its stand, the amp, the whole
pedalboard, the mic, the leads; or keys and a mic. A view is good when

- every part of the rig, for every amp, board and instrument the place can have, is inside the frame with a margin, at
  every window size in AREAS (the lens is fixed across the width, so the widest shape shows the least height), and
  clear of the heading at the top left;
- no neighbour's gear, with every other place at its fullest, stands in front of it (rays from the camera);
- the camera is clear of all gear and walls.

    views = stage_views.Rigs(HOOK)           # on art/stage_study.py's scene
    views.check(name_of_place, camera)       # a list of failures
    views.find(name_of_place)                # the best camera this search knows

As a hook by itself it searches every place (or VIEWS_ONLY=b1,d1), writes <VIEWS_OUT>/views.json and renders a still of
each (VIEWS_SAMPLES, VIEWS_WIDTH; 0 renders none). Imports bpy: a build tool in art/, never part of the app.
"""
import bpy, json, math, os, sys
import numpy as np
from math import radians, degrees
from mathutils import Vector, Matrix
from mathutils.bvhtree import BVHTree

# The room area in points at each window size, and what the interface covers of it (Design/03-stage.md R3): the same points
# everywhere. Player settings is always open in a player's view. The engine widens the lens, from the same position towards
# the same point, until the rig is inside the safe area; a view passes when no window needs a wider lens than WIDEST.
AREAS = {"1240 x 660, settings 380": (860, 442), "1240 x 660": (940, 442), "1240 x 760": (940, 542), "1240 x 900": (940, 682), "1440 x 900": (1140, 682), "1920 x 1080": (1620, 862), "2560 x 1440": (2260, 1222)}
TOP, BOTTOM, SIDES = 44, 36, 16
DESIGN = "1440 x 900"
WIDEST = 16.0                              # mm on a 36 mm frame; below this, things near the edges look stretched


def corners(objs, frame, most=700):
    """Points that bound some objects well, in a frame: their convex hull's corners, object by object, thinned."""
    import bmesh
    dg = bpy.context.evaluated_depsgraph_get()
    inv = frame.inverted()
    out = []
    for o in objs:
        if o.type not in ("MESH", "CURVE") or o.hide_render:
            continue
        me = o.evaluated_get(dg).to_mesh()
        n = len(me.vertices)
        if n:
            co = np.empty(n * 3, np.float32)
            me.vertices.foreach_get("co", co)
            M = np.array(inv @ o.matrix_world)
            co = co.reshape(-1, 3) @ M[:3, :3].T + M[:3, 3]
            if np.isfinite(co).all():
                out.append(co[:: max(1, n // 4000)])
        o.evaluated_get(dg).to_mesh_clear()
    co = np.concatenate(out)
    # a direction sweep: the outermost point in many directions, plus a thinning of the rest for hiding
    g = np.random.default_rng(1)
    d = g.normal(size=(400, 3))
    ext = co[np.unique((co @ d.T).argmax(0))]
    return ext, co[g.permutation(len(co))[:most]]


def triangles(objs):
    dg = bpy.context.evaluated_depsgraph_get()
    vs, fs = [], []
    for o in objs:
        if o.type not in ("MESH", "CURVE") or o.hide_render:
            continue
        me = o.evaluated_get(dg).to_mesh()
        b = len(vs)
        vs += [o.matrix_world @ v.co for v in me.vertices]
        fs += [[b + i for i in p.vertices] for p in me.polygons]
        o.evaluated_get(dg).to_mesh_clear()
    return vs, fs


class Rigs:
    def __init__(self, hook, log=print):
        self.scene, self.R, self.B, self.G = hook["scene"], hook["R"], hook["B"], hook["G"]
        sys.path.insert(0, hook["HERE"])
        import pedals
        self.pedals, self.log = pedals, log
        self.SPOT = self.B["SPOT"]
        self.places = [st["id"] for st in self.R["stations"]]
        self.item, self.mesh = {}, {}
        builder, group = self.G["builder"], self.G["group"]
        ids = ["toneking_cream", "nolly_rhythm_rhythm", "darkglass_8x10_b7k", "strat", "lespaul", "es335", "acoustic", "pjbass", "pbass", "keys", "mic"]
        made = []
        for i in ids + ["board:toneking", "board:nolly", "board:darkglass:b7k"]:
            before = set(bpy.data.objects)
            with group("views_" + i, (0, 0, 0)):
                (builder(i) if not i.startswith("board:") else (lambda: self.G["RS"]["pedalboard"](i[6:])))()
            bpy.context.view_layer.update()
            new = [o for o in bpy.data.objects if o not in before]
            parts = [o for o in new if not o.name.startswith("wire")]
            self.item[i] = corners(parts, Matrix.Identity(4))
            self.mesh[i] = triangles(parts)
            made += new
        for o in made:
            bpy.data.objects.remove(o)
        # the kit as it stands, with its stool and its overheads, and every lead of this band, by place
        tops = [o for o in self.scene.objects if o.parent is None]
        tree = lambda t: [t] + list(t.children_recursive)
        self.kit = [o for t in tops if t.name.startswith(("d1.", "oh.")) for o in tree(t)]
        drums = [o for o in self.kit if not o.name.startswith("oh.")]          # (the overheads' stands may leave the picture, R3)
        ext, some = corners(drums, Matrix.Identity(4), 4000)
        foot = lambda co: co[~((co[:, 1] > 6.28) & (np.abs(co[:, 0]) < 0.35) & (co[:, 2] < 0.55))]      # (and so may the stool's foot)
        self.item["kit"], self.mesh["kit"] = (foot(ext), foot(some)), triangles(self.kit)
        owner = {}
        for t in tops:
            st = t.get("station") or (t.name.split(".")[0] if t.name.split(".")[0] in self.places else None)
            if st:
                for o in tree(t):
                    owner[o.name] = st
        self.lead = {}
        for o in self.scene.objects:
            if o.get("lead"):
                st = owner.get(o["a"]) or owner.get(o["b"])
                if st and not o.name.startswith(("lead_mic", "lead_headphones", "lead_overhead", "lead_keys")):     # those run to the wall
                    self.lead.setdefault(st, []).append(o)
        wall = [o for o in self.scene.objects if o.type == "MESH" and not o.hide_render and o.name.startswith(
            ("wall", "slats", "dado", "ceiling", "qrd", "trap", "panel", "fabric", "sconce", "booth", "floor", "riser", "cloud", "track", "cyl", "stagebox"))]
        self.room = BVHTree.FromPolygons(*triangles([o for o in wall if o.name not in owner]))
        self._near, self._pieces = {}, {}

    # ------------------------------------------------------------------ what stands where
    def frame(self, spot):
        s = self.SPOT[spot]
        return Matrix.Translation(s["pos"]) @ Matrix.Rotation(radians(s.get("yaw", 0)), 4, "Z")

    def board_frame(self, p):
        st = self.SPOT[p + ".stand"]
        pos, yaw = self.pedals.board_pose(dict(st, id=p + ".stand"), self.R.get("boards", {}).get(p))
        return Matrix.Translation((*pos, 0)) @ Matrix.Rotation(radians(yaw), 4, "Z")

    def parts(self, p):
        """[(what, item, frame)]: everything a place can hold."""
        if p == "d1":
            return [("kit", "kit", Matrix.Identity(4))]
        out = [("instrument", i, self.frame(p + ".stand")) for i in ("strat", "lespaul", "es335", "acoustic", "pjbass", "pbass")]
        out += [("amp", i, self.frame(p + ".amp")) for i in ("toneking_cream", "nolly_rhythm_rhythm", "darkglass_8x10_b7k")]
        out += [("board", "board:" + i, self.board_frame(p)) for i in ("toneking", "nolly", "darkglass:b7k")]
        return out + [("mic", "mic", self.frame(p + ".mic")), ("keys", "keys", self.frame(p + ".keys"))]

    def points(self, p, dense=False, keys=False):
        """What must be whole in the picture. A keyboard only where the player has one (R3)."""
        out = []
        for what, item, M in self.parts(p):
            if (what == "keys") != keys and "keys" in (what, "keys" if keys and what in ("instrument", "amp", "board") else ""):
                continue
            co = self.item[item][1 if dense else 0]
            m = np.array(M)
            out.append((what, item, co @ m[:3, :3].T + m[:3, 3]))
        for o in [] if keys else self.lead.get(p, []):
            out.append(("lead", o.name, np.array([(o.matrix_world @ Vector(q.co[:3]))[:] for q in o.data.splines[0].points][::4])))
        return out

    def others(self, p):
        """Everything every other place can hold, as one shape to cast rays at; keys only where nothing else is drawn larger."""
        if p not in self._near:
            vs, fs = [], []
            for q in self.places:
                if q == p:
                    continue
                for what, item, M in self.parts(q):
                    if item in ("lespaul", "acoustic", "pbass", "toneking_cream", "board:nolly", "board:darkglass:b7k") or (what == "keys" and q != "k1") or (what == "amp" and item == "nolly_rhythm_rhythm"):
                        continue                         # (the largest of each stands for them all)
                    v, f = self.mesh[item]
                    b = len(vs)
                    vs += [M @ c for c in v]
                    fs += [[b + i for i in t] for t in f]
            own = []
            for what, item, M in self.parts(p):
                v, f = self.mesh[item]
                own.append(BVHTree.FromPolygons([M @ c for c in v], f))
            self._near[p] = (BVHTree.FromPolygons(vs, fs), own)
        return self._near[p]

    # ------------------------------------------------------------------ the check
    @staticmethod
    def project(cam, co):
        """Points in a camera's frame: x and y as fractions of the half width, and depth."""
        pos = np.array(cam["position"])
        f = np.array(cam["target"]) - pos
        f /= np.linalg.norm(f)
        r = np.cross(f, (0, 0, 1.0))
        r /= np.linalg.norm(r)
        u = np.cross(r, f)
        d = co - pos
        z = d @ f
        k = cam["lensMm"] / 18.0
        return d @ r / np.maximum(z, 1e-3) * k, d @ u / np.maximum(z, 1e-3) * k, z

    @classmethod
    def fit(cls, cam, co, area, most=99.0):
        """The longest lens that holds the points in the safe area of one window size, and what stops it."""
        w, h = area
        x, y, z = cls.project(dict(cam, lensMm=18.0), co)
        if z.min() < 0.1:
            return 0.0, "behind the camera"
        y = y * w / h
        need = {"left": -x.min() / (1 - 2 * SIDES / w), "right": x.max() / (1 - 2 * SIDES / w), "top": y.max() / (1 - 2 * TOP / h), "bottom": -y.min() / (1 - 2 * BOTTOM / h)}
        side = max(need, key=need.get)
        return min(18.0 / max(need[side], 1e-3), most), side

    def check(self, p, cam, keys=False):
        """What is wrong with a view; nothing is good. Every size of window, with the lens the engine would use there."""
        fails = []
        for name, area in AREAS.items():
            for what, item, co in self.points(p, keys=keys):
                lens, side = self.fit(cam, co, area, cam["lensMm"])
                if lens < WIDEST:
                    fails.append("%s at %s: %s (%s) leaves the safe area at the %s unless the lens goes to %.1f mm" % (p, name, what, item, side, lens))
        hid = self.hidden(p, cam, keys=keys)
        fails += ["%s: %.0f%% of %s (%s) is behind a neighbour's gear" % (p, 100 * f, what, item) for (what, item), f in hid.items() if f > 0.01]
        near = self.clearance(p, cam["position"])
        if near < 0.2:
            fails.append("%s: the camera is %.2f m from gear or a wall" % (p, near))
        return fails

    def lenses(self, p, cam, keys=False):
        co = np.concatenate([c for _, _, c in self.points(p, keys=keys)])
        return {n: round(self.fit(cam, co, a, cam["lensMm"])[0], 1) for n, a in AREAS.items()}

    def pedal_points(self, p, cam, name):
        """How wide a pedal 7 cm wide is drawn, in points."""
        c = np.array(self.board_frame(p).translation)[None]
        z = self.project(cam, c)[2][0]
        return 0.07 * self.lenses(p, cam)[name] / 36.0 / z * AREAS[name][0]

    def overlap(self, p, cam):
        """How much of the amp and of the board this player's own instrument and mic hide."""
        own = self.others(p)[1]
        kinds = [what for what, _, _ in self.parts(p)]
        eye = Vector(cam["position"])
        out = 0.0
        for what, item, co in self.points(p, dense=True):
            if item not in ("toneking_cream", "board:toneking"):
                continue
            co = co[::14]
            front = [t for t, k in zip(own, kinds) if k in ("instrument", "mic")][1::3]
            out += sum(any(t.ray_cast(eye, (Vector(c) - eye).normalized(), (Vector(c) - eye).length - .01)[0] is not None for t in front) for c in co) / len(co)
        return out

    def hidden(self, p, cam, n=160, keys=False):
        tree = self.others(p)[0]
        eye = Vector(cam["position"])
        out = {}
        for what, item, co in self.points(p, dense=True, keys=keys):
            co = co[:: max(1, len(co) // n)]
            k = 0
            for c in co:
                d = Vector(c) - eye
                L = d.length
                if tree.ray_cast(eye, d / L, L - 0.01)[0] is not None:
                    k += 1
            out[(what, item)] = k / len(co)
        return out

    def clearance(self, p, pos):
        t, own = self.others(p)
        v = Vector(pos)
        return min([9.0] + [h[3] for h in [x.find_nearest(v) for x in [t, self.room] + own] if h[0] is not None])

    # ------------------------------------------------------------------ size in the picture, and who stands in the way
    def pieces(self, p):
        """[(name, tree)]: every piece another place can hold, each kind at its largest, the kit and the overheads' stands."""
        if p not in self._pieces:
            big = {"instrument": ("strat", "pjbass", "es335"), "amp": ("darkglass_8x10_b7k",), "board": ("board:toneking",), "mic": ("mic",), "keys": ("keys",)}
            out = []
            for q in self.places:
                if q == p or q == "d1":
                    continue
                for kind, names in big.items():
                    if (kind == "keys") != (q == "k1") and kind != "mic":
                        continue                                 # (the keyboard stands at Back right; its other gear is then away)
                    vs, fs = [], []
                    for what, item, M in self.parts(q):
                        if what == kind and item in names:
                            v, f = self.mesh[item]
                            b = len(vs)
                            vs += [M @ c for c in v]
                            fs += [[b + i for i in t] for t in f]
                    if vs:
                        out.append(("%s.%s" % (q, {"instrument": "stand", "board": "pedalboard"}.get(kind, kind)), BVHTree.FromPolygons(vs, fs)))
            for t in [o for o in self.scene.objects if o.parent is None and o.name.startswith("headphones")]:
                q = t.get("station")
                if q != p:
                    out.append(("%s.headphones" % q, BVHTree.FromPolygons(*triangles([t] + list(t.children_recursive)))))
            if p != "d1":
                out.append(("d1.kit", BVHTree.FromPolygons(*triangles([o for o in self.kit if not o.name.startswith("oh.")]))))
            out.append(("d1.overheads", BVHTree.FromPolygons(*triangles([o for o in self.kit if o.name.startswith("oh.")]))))
            self._pieces[p] = out
        return self._pieces[p]

    def typical(self, p, keys=False):
        """The rig a place is most likely to have, without its mic: what should be large in the picture."""
        want = ("kit",) if p == "d1" else ("keys",) if keys else ("pjbass", "darkglass_8x10_b7k", "board:darkglass:b7k") if p == "b1" else ("strat", "toneking_cream", "board:toneking")
        return [(w, i, M) for w, i, M in self.parts(p) if i in want]

    def size(self, p, cam, keys=False, area=None):
        """How much of the safe area's width and height the rig takes without its mic, at one size of window."""
        w, h = area or AREAS[DESIGN]
        co = np.concatenate([self.item[i][0] @ np.array(M)[:3, :3].T + np.array(M)[:3, 3] for _, i, M in self.typical(p, keys)])
        x, y, _ = self.project(cam, co)
        return (x.max() - x.min()) / 2 / (1 - 2 * SIDES / w), (y.max() - y.min()) * w / h / 2 / (1 - (TOP + BOTTOM) / h)

    def in_the_way(self, p, cam, keys=False, n=(64, 38)):
        """{piece: (how much of the rig it hides, how much of the picture it takes nearer than the rig)}, over 0.2 percent."""
        eye = Vector(cam["position"])
        f = (Vector(cam["target"]) - eye).normalized()
        rt = f.cross(Vector((0, 0, 1))).normalized()
        u = rt.cross(f)
        w, h = AREAS[DESIGN]
        k = 18.0 / cam["lensMm"]
        vs, fs = [], []
        for _, i, M in self.typical(p, keys) + [q for q in self.parts(p) if q[0] == "mic"]:
            v, t = self.mesh[i]
            b = len(vs)
            vs += [M @ c for c in v]
            fs += [[b + a for a in q] for q in t]
        rig = BVHTree.FromPolygons(vs, fs)
        far = (sum((Vector(M.translation) for _, _, M in self.typical(p, keys)), Vector()) / len(self.typical(p, keys)) - eye).length if p != "d1" else 2.1
        hid, near, whole = {}, {}, 0
        for i in range(n[0]):
            for j in range(n[1]):
                d = (f + rt * ((i + .5) / n[0] * 2 - 1) * k + u * ((j + .5) / n[1] * 2 - 1) * k * h / w).normalized()
                mine = rig.ray_cast(eye, d)[3]
                whole += mine is not None
                for name, t in self.pieces(p):
                    q = t.ray_cast(eye, d, 5.0)[3]
                    if q is None:
                        continue
                    if mine is not None and q < mine:
                        hid[name] = hid.get(name, 0) + 1
                    if q < far - 0.3:
                        near[name] = near.get(name, 0) + 1
        out = {m: (hid.get(m, 0) / max(1, whole), near.get(m, 0) / (n[0] * n[1])) for m in set(hid) | set(near)}
        return {m: (round(a, 3), round(b, 3)) for m, (a, b) in sorted(out.items(), key=lambda q: -max(q[1])) if max(a, b) > 0.002}

    # ------------------------------------------------------------------ the search
    def find(self, p, keys=False, zs=(1.45, 1.6), front=45.0):
        """The best camera: the rig large in the safe area, nothing of a neighbour in front of it and little beside it."""
        ext = np.concatenate([c for _, _, c in self.points(p, keys=keys)])
        g = np.random.default_rng(2)
        pts = ext[np.unique((ext @ g.normal(size=(900, 3)).T).argmax(0))]
        tight = min(AREAS.values(), key=lambda a: a[1] / a[0])
        if p == "d1":
            face, mid, zs, reach, front = np.array((0.0, 1.0)), np.array((0.0, 6.0)), (1.6, 1.7, 1.8), np.arange(1.9, 2.2, .05), 0
        else:
            s = self.SPOT[p + (".keys" if keys else ".stand")]
            a = radians(s.get("yaw", 0))
            face, mid, reach = np.array((math.sin(a), -math.cos(a))), np.array(s["pos"][:2]), np.arange(1.2, 4.0, .15)
        side = np.array((-face[1], face[0]))
        rows = []
        for z in zs:
            for L in reach:
                for off in np.arange(-front, front + .1, 7.5):
                    an = radians(off)
                    eye = np.array((*(mid + (face * math.cos(an) + side * math.sin(an)) * L), z))
                    if not (-3.6 <= eye[0] <= 3.6 and 0.3 <= eye[1] <= 8.2):      # inside the room, a hand off its walls
                        continue
                    if self.clearance(p, [float(c) for c in eye]) < 0.22:
                        continue
                    f = (pts - eye).mean(0)
                    cam = {"position": [float(c) for c in eye], "lensMm": 18.0}
                    for _ in range(8):                     # turn until the rig is in the middle of the safe area of the tightest window
                        f = f / np.linalg.norm(f)
                        cam["target"] = [float(c) for c in eye + f]
                        x, y, dz = self.project(cam, pts)
                        if dz.min() < 0.15:
                            break
                        r_ = np.cross(f, (0, 0, 1.0)); r_ /= np.linalg.norm(r_)
                        a_, b_ = 1 - 2 * TOP / tight[1], 1 - 2 * BOTTOM / tight[1]
                        f = f + r_ * (x.max() + x.min()) / 2 + np.cross(r_, f) * ((y.max() * b_ + y.min() * a_) / (a_ + b_))
                    if dz.min() < 0.15 or self.fit(cam, ext, tight)[0] < WIDEST:
                        continue
                    cam["lensMm"] = round(self.fit(cam, ext, AREAS[DESIGN])[0] - 0.05, 1)
                    w, h = self.size(p, cam, keys)
                    rows.append((h + 1.6 * w - abs(off) * .003, off, cam))
        rows.sort(key=lambda r: -r[0])
        best = None
        for score, off, cam in rows:
            if best and score < best[0]:
                break
            way = self.in_the_way(p, cam, keys, (30, 18))
            s = score - 12 * sum(a for a, _ in way.values()) - 8 * sum(b for m, (_, b) in way.items()) - (0 if keys or p == "d1" else self.overlap(p, cam))
            if best is None or s > best[0]:
                best = (s, off, cam)
        if best is None:
            self.log("VIEW %s: none found" % p, flush=True)
            return None
        cam = best[2]
        cam["target"] = [round(c, 4) for c in cam["target"]]
        cam["position"] = [round(c, 3) for c in cam["position"]]
        return cam

    def report(self, name, cam):
        keys, p = name.endswith("_keys"), name.replace("_keys", "")
        w, h = self.size(p, cam, keys)
        self.log("VIEW %s: at %s, %.1f mm; the rig without its mic takes %.0f%% of the safe width and %.0f%% of its height; %.2f m clear" % (
            name, cam["position"], cam["lensMm"], 100 * w, 100 * h, self.clearance(p, cam["position"])), flush=True)
        self.log("VIEW %s: lens by window %s%s" % (name, self.lenses(p, cam, keys), "" if keys or p == "d1" else "; a pedal is %.0f pt wide at 1440 x 900, %.0f at the smallest" % (
            self.pedal_points(p, cam, DESIGN), self.pedal_points(p, cam, "1240 x 660, settings 380"))), flush=True)
        way = self.in_the_way(p, cam, keys)
        self.log("VIEW %s: in the way (of the rig, of the picture): %s" % (name, ", ".join("%s %.1f%% %.1f%%" % (m, 100 * a, 100 * b) for m, (a, b) in way.items()) or "nothing"), flush=True)
        return way


def main(hook):
    scene = hook["scene"]
    out = os.path.abspath(os.environ["VIEWS_OUT"])
    os.makedirs(out, exist_ok=True)
    rigs = Rigs(hook)
    fixed = json.load(open(os.environ["VIEWS_FIXED"])) if os.environ.get("VIEWS_FIXED") else {}
    only = (os.environ.get("VIEWS_ONLY") or ",".join(rigs.places).replace("k1", "k1_keys")).split(",")
    cams = {}
    for p in only:
        keys = p.endswith("_keys")
        place = p.replace("_keys", "")
        cam = fixed.get(p) or rigs.find(place, keys)
        if cam:
            cams[p] = cam
            cam["inTheWay"] = rigs.report(p, cam)
            for f in rigs.check(place, cam, keys):
                print("VIEW FAILS " + f, flush=True)
    json.dump(cams, open(os.path.join(out, "views.json"), "w"), indent=1)
    width, samples = int(os.environ.get("VIEWS_WIDTH", "1440")), int(os.environ.get("VIEWS_SAMPLES", "24"))
    if not width:
        return
    for size in (DESIGN, "1240 x 660, settings 380"):
        for p, cam in cams.items():
            still(scene, cam, rigs.lenses(p.replace("_keys", ""), cam, p.endswith("_keys"))[size], AREAS[size], width if size == DESIGN else width * 3 // 4, samples,
                  os.path.join(out, "%s%s.png" % (p, "" if size == DESIGN else "_small")))
    h = rigs.R["views"]["home_a"]
    a = radians(h["pitch"])
    home = {"position": h["pos"], "target": [h["pos"][0], h["pos"][1] + math.cos(a), h["pos"][2] + math.sin(a)], "lensMm": h["lens"]}
    if "home" not in (os.environ.get("VIEWS_SKIP") or ""):
        still(scene, home, h["lens"], (1440, 682), width, samples, os.path.join(out, "home.png"))


def still(scene, cam, lens, area, width, samples, path):
    """A quick picture of a view at one room area, with the safe area drawn on it."""
    r, c, (w, h) = scene.render, scene.camera, area
    r.resolution_x, r.resolution_y, r.resolution_percentage = width, round(width * h / w), 100
    c.location = cam["position"]
    c.rotation_euler = (Vector(cam["target"]) - Vector(cam["position"])).to_track_quat("-Z", "Y").to_euler()
    c.data.lens, c.data.sensor_width, c.data.sensor_fit, c.data.clip_start = lens, 36.0, "HORIZONTAL", 0.02
    c.data.dof.use_dof = False
    scene.cycles.samples = samples
    r.image_settings.file_format, r.image_settings.color_mode = "PNG", "RGB"
    r.filepath = path
    bpy.ops.render.render(write_still=True)
    im = bpy.data.images.load(path, check_existing=False)
    W, H = im.size
    px = np.empty(W * H * 4, np.float32)
    im.pixels.foreach_get(px)
    px = px.reshape(H, W, 4)
    k = W / w
    x0, x1, y0, y1 = round(SIDES * k), round(W - SIDES * k) - 1, round(BOTTOM * k), round(H - TOP * k) - 1
    for a in (px[y0:y0 + 2, x0:x1], px[y1 - 1:y1 + 1, x0:x1], px[y0:y1, x0:x0 + 2], px[y0:y1, x1 - 1:x1 + 1]):
        a[:, :, :3] = (0.25, 0.95, 0.55)
    im.pixels.foreach_set(px.ravel())
    im.filepath_raw, im.file_format = path, "PNG"
    im.save()
    bpy.data.images.remove(im)
    print("STILL %s %.1f mm" % (os.path.basename(path), lens), flush=True)


if "HOOK" in globals():
    main(HOOK)                                            # noqa: F821 (given by stage_study.py)

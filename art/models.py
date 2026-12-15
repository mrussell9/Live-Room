"""Loads the downloaded 3D models (Assets/models) and normalises them for the stage renders.

Every model arrives with its own scale and orientation.  `load()` imports one, works out
which way it is facing, and returns it standing on the floor at real-world size with its
front towards the audience (-Y).

Models are from Sketchfab; see Assets/models/CREDITS.md for authors and licences.
"""
import bpy, os
import numpy as np
from mathutils import Matrix

MODEL_DIR = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "Assets", "models")

# kind "guitar": aligned automatically from its shape and scaled to `length` (overall, metres).
# kind "prop":   assumed upright; turned by `yaw` degrees and scaled so `axis` measures `size` metres.
LIBRARY = {
    "strat":       dict(file="Guitar/Stratocaster/stratocaster.glb", kind="guitar", length=0.99),
    "lespaul":     dict(file="Guitar/LesPaul/epiphone_les_paul_standard.glb", kind="guitar", length=1.0),
    "es335":       dict(file="Guitar/ES335/gibson_es-335_bigsby_cherry_electric_guitar.glb", kind="guitar", length=1.05),
    "acoustic":    dict(file="Guitar/Acoustic/acoustic_guitar.glb", kind="guitar", length=1.03,
                        remove=("Legs_", "Pading", "Joint_", "Bar_")),     # it comes on a wooden stand of its own
    "pjbass":      dict(file="Bass/PJBass/fender_pj_bass.glb", kind="guitar", length=1.17),
    "pbass":       dict(file="Bass/PBass/percussion_bass_guitar.glb", kind="guitar", length=1.17,
                        paint_out=[(336, 768, 66)]),     # the hand-drawn peace sign on the body (the owner, 2026-12-15: off)
    "ric4001":     dict(file="Bass/Rickenbacker4001/rickenbacker_4001.glb", kind="guitar", length=1.14),
    "drums_blue":  dict(file="Drums/drum_kit.glb", kind="prop", axis=0, size=2.2, drop_floor=True,
                        remove=("Circle.009",)),      # a spare cymbal left leaning against the floor tom
    "drums_black": dict(file="Drums/drum_set.glb", kind="prop", axis=0, size=2.1, yaw=180),
    "keys":        dict(file="Keys/yamaha_keyboard.glb", kind="prop", axis=0, size=1.32),
    "mic":         dict(file="Microphone/microphone.glb", kind="prop", axis=2, size=1.65),
}


def _world_points(o):
    n = len(o.data.vertices)
    co = np.empty(n * 3, dtype=np.float32)
    o.data.vertices.foreach_get("co", co)
    m = np.array(o.matrix_world, dtype=np.float64)
    return co.reshape(n, 3).astype(np.float64) @ m[:3, :3].T + m[:3, 3]


def _points(meshes, limit=400000):
    pts = np.concatenate([_world_points(o) for o in meshes if len(o.data.vertices)])
    step = max(1, len(pts) // limit)
    return pts[::step]


def _guitar_matrix(pts, length):
    """Stands a guitar upright: neck along +Z, body at the bottom, front facing -Y."""
    c = pts.mean(axis=0)
    w, v = np.linalg.eigh(np.cov((pts - c).T))
    order = np.argsort(w)[::-1]
    R = np.stack([v[:, order[1]], v[:, order[2]], v[:, order[0]]])      # rows: width, thickness, length
    if np.linalg.det(R) < 0:
        R[0] *= -1
    q = (pts - c) @ R.T

    def width(sel):
        x = q[sel, 0]
        return np.percentile(x, 97) - np.percentile(x, 3)

    z0, z1 = q[:, 2].min(), q[:, 2].max()
    span = z1 - z0
    if width(q[:, 2] > z1 - 0.3 * span) > width(q[:, 2] < z0 + 0.3 * span):   # body is at the top: turn it over
        R[0] *= -1
        R[2] *= -1
        q = (pts - c) @ R.T
        z0, z1 = q[:, 2].min(), q[:, 2].max()
    body = q[:, 2] < z0 + 0.3 * span
    neck = (q[:, 2] > z0 + 0.5 * span) & (q[:, 2] < z0 + 0.75 * span)
    if q[neck, 1].mean() > q[body, 1].mean():                               # the fretboard side is the front
        R[0] *= -1
        R[1] *= -1
        q = (pts - c) @ R.T
        body = q[:, 2] < z0 + 0.3 * span
        neck = (q[:, 2] > z0 + 0.5 * span) & (q[:, 2] < z0 + 0.75 * span)

    s = length / span
    y_body = (np.percentile(q[body, 1], 2) + np.percentile(q[body, 1], 60)) / 2
    offset = np.array([np.median(q[neck, 0]), y_body, z0])
    M = np.eye(4)
    M[:3, :3] = R * s
    M[:3, 3] = -(R @ c + offset) * s
    return Matrix(M.tolist())


def _prop_matrix(pts, spec):
    yaw, tilt = np.radians(spec.get("yaw", 0.0)), np.radians(spec.get("tilt", 0.0))
    R = np.array([[np.cos(yaw), -np.sin(yaw), 0], [np.sin(yaw), np.cos(yaw), 0], [0, 0, 1]]) \
        @ np.array([[1, 0, 0], [0, np.cos(tilt), -np.sin(tilt)], [0, np.sin(tilt), np.cos(tilt)]])
    q = pts @ R.T
    lo, hi = np.percentile(q, 0.05, axis=0), np.percentile(q, 99.95, axis=0)
    s = spec["size"] / (hi - lo)[spec["axis"]]
    centre = np.array([(lo[0] + hi[0]) / 2, (lo[1] + hi[1]) / 2, q[:, 2].min()])
    M = np.eye(4)
    M[:3, :3] = R * s
    M[:3, 3] = -centre * s
    return Matrix(M.tolist())


def _paint_out(images, spots):
    """Takes marks off a model's textures, in memory (the model file is not touched). spots: (x, y, r), pixels of the
    texture from its top left. The mark is what is neither the white body nor the black pickguard within r of (x, y)
    in the base colour (the image whitest round the spot), grown 2 px and kept a pixel off the black; every texture of
    the same size is filled there from its own surroundings (only from the white body's pixels), so the colour, the
    roughness and the metal lose the mark alike."""
    for cx, cy, r in spots:
        n = 2 * r + 24
        cut = {}
        for im in images:
            w, h = im.size
            if not w or im.channels < 3:
                continue
            a = np.empty(w * h * im.channels, np.float32)
            im.pixels.foreach_get(a)
            a = a.reshape(h, w, im.channels)[::-1]
            y0, x0 = max(0, cy - n // 2), max(0, cx - n // 2)
            cut[im.name] = (im, a, (slice(y0, y0 + n), slice(x0, x0 + n)), (cx - x0, cy - y0))
        if not cut:
            continue
        base = max(cut.values(), key=lambda t: float(t[1][t[2]][..., :3].mean()))
        L = base[1][base[2]][..., :3].mean(-1) * 255
        yy, xx = np.mgrid[0:L.shape[0], 0:L.shape[1]]
        near = (xx - base[3][0]) ** 2 + (yy - base[3][1]) ** 2 < r * r

        def grow(m, k):
            for _ in range(k):
                m = m | np.roll(m, 1, 0) | np.roll(m, -1, 0) | np.roll(m, 1, 1) | np.roll(m, -1, 1)
            return m
        mark = grow(near & (L < 215) & (L > 25), 2) & ~grow(near & (L <= 25), 1) & near
        src = (L > 150) & ~mark
        for im, a, sl, _ in cut.values():
            if a.shape[:2] != base[1].shape[:2]:
                continue
            reg = a[sl].copy()
            known = src.copy()
            for _ in range(600):
                if (known | ~mark).all():
                    break
                s_, c_ = np.zeros_like(reg), np.zeros(reg.shape[:2])
                for dy, dx in ((1, 0), (-1, 0), (0, 1), (0, -1)):
                    k = np.roll(known, (dy, dx), (0, 1))
                    s_ += np.roll(reg * known[..., None], (dy, dx), (0, 1)) * k[..., None]
                    c_ += k
                new = mark & ~known & (c_ > 0)
                reg[new] = s_[new] / c_[new][:, None]
                known |= new
            a[sl] = reg
            im.pixels.foreach_set(np.ascontiguousarray(a[::-1]).ravel())
            im.update()
        print("MODELS painted out %d pixels at %s in %d textures" % (int(mark.sum()), (cx, cy), len(cut)), flush=True)


def load(name, parent=None):
    spec = LIBRARY[name]
    before = set(bpy.data.objects)
    images_before = set(bpy.data.images)
    bpy.ops.import_scene.gltf(filepath=os.path.join(MODEL_DIR, spec["file"]))
    if spec.get("paint_out"):
        _paint_out([im for im in bpy.data.images if im not in images_before], spec["paint_out"])
    new = [o for o in bpy.data.objects if o not in before]
    bpy.context.view_layer.update()
    meshes = [o for o in new if o.type == "MESH"]

    for o in list(meshes):
        if o.name.startswith(spec.get("remove", ())) and spec.get("remove"):
            meshes.remove(o)
            new.remove(o)
            bpy.data.objects.remove(o)

    if spec.get("drop_floor"):      # some kits ship standing on a display plinth
        for o in list(meshes):
            p = _world_points(o)
            d = p.max(axis=0) - p.min(axis=0)
            if d[2] < 0.03 * max(d[0], d[1]) and max(d[0], d[1]) > 1.0:
                meshes.remove(o)
                new.remove(o)
                bpy.data.objects.remove(o)

    if "crop" in spec:              # delete unwanted geometry (given as a test on world-space points)
        import bmesh
        for o in meshes:
            doomed = spec["crop"](_world_points(o))
            if doomed.any():
                bm = bmesh.new()
                bm.from_mesh(o.data)
                bm.verts.ensure_lookup_table()
                bmesh.ops.delete(bm, geom=[bm.verts[i] for i in np.nonzero(doomed)[0]], context="VERTS")
                bm.to_mesh(o.data)
                bm.free()

    pts = _points(meshes)
    matrix = _guitar_matrix(pts, spec["length"]) if spec["kind"] == "guitar" else _prop_matrix(pts, spec)

    root = bpy.data.objects.new(name, None)
    bpy.context.scene.collection.objects.link(root)
    for o in new:
        if o.parent is None:
            o.parent = root
    if parent is not None:
        root.parent = parent
    root.matrix_basis = matrix
    return root

"""The player's pedals on the floor, one picture per pedal (docs/room-pedals-plan.md, step 1: the trial at one place a room).

    /Applications/Blender.app/Contents/MacOS/Blender -b --factory-startup -P art/floor_pedals.py -- \
        <out dir> <samples> <GPU|CPU> <master catalogue> <job> [<job> ...]
    (LIVEROOM_STAGE_ROOM=equipment for the equipment room, as art/stage_catalogue.py; =solo2 for the Solo room, whose
    trial catalogue is at FLOOR_PEDALS_SCALE=0.5)

The room, camera, plate and shadow method are art/stage_catalogue.py's own (it is run here as a library, its job "index"
only); <master catalogue> is the raw catalogue the room's pictures were rendered in (its plate16.png and bare16.png are
linked into <out dir>, so every new layer is measured against the same empty room). Jobs:

    probe:<place>        one body, its white paint render as EXR and as PNG: says whether Blender's EXR is premultiplied
    curves               the room's view (Filmic, the look, the exposure) as a table, raw and at the catalogue's lift
    bodies:<place>       the six spots <place>.pedal1-6: at each, the four bodies nam_pedal_1-4 (knobs, footswitch, jacks,
                         screws: <item>.png; the paint as linear light from a white and a black render: raw/<item>.npz),
                         one floor shadow body.shadow.png (the three-knob body) and one hit mask body.hit.png (half size,
                         the four bodies together)
    chains:<place>       nam_board_1-6 at <place>.board: the patch leads, the plugs and the amp lead to the meeting point,
                         with the pedals as cut-outs (they hide and shade the leads, but are not in the picture)
    lead:<place>         lead_nam_2x12 at <place>.lead again, with the six spots: to compare with the master's
    truth:<place>        six real painted pedals and chain 6 in the room (truth/<place>.exr), for floor_pedals_post.py
    boost:<place>        the Boost actually painted, alone at spot 1, beside the two-knob body (boost/<place>.*)
    fit                  geometry only, every place of the room: the six against the floor kept clear, the amp lead's
                         route, and what the camera sees in front of what (checks/fit.json)

Each body is rendered alone (no shadow of a neighbour on it). The paint layer holds the white reference's light (white
minus black render) and its sheen (the black render), both straight colour in linear light with the look's vignette, so
the app's tint (floor_pedals_post.py) is exact for every paint up to the light the paint itself bounces.
Imports bpy: a build tool in art/, never part of the app.
"""
import bpy, sys, os, json, time, math
import numpy as np
from math import radians, cos, sin
from mathutils import Vector

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
argv = sys.argv[sys.argv.index("--") + 1:]
OUT, SAMPLES, DEVICE, MASTER = os.path.abspath(argv[0]), argv[1], argv[2], os.path.abspath(argv[3])
JOBS = argv[4:]
os.makedirs(OUT, exist_ok=True)
for f in ("plate16.png", "bare16.png"):
    dst = os.path.join(OUT, f)
    if not os.path.exists(dst):
        os.symlink(os.path.join(MASTER, f), dst)

saved = sys.argv
sys.argv = [saved[0], "--", OUT, SAMPLES, os.environ.get("FLOOR_PEDALS_SCALE", "1.0"), DEVICE, "index"]   # (the catalogue's scale: a trial's 0.5)
C = {"__file__": os.path.join(HERE, "stage_catalogue.py"), "__name__": "stage_catalogue"}
exec(compile(open(C["__file__"]).read(), C["__file__"], "exec"), C)
sys.argv = saved

import nam_board, pedals, nam_amp, pngio
RS, SPOT, R, PLACES, scene, cam = C["RS"], C["SPOT"], C["R"], C["PLACES"], C["scene"], C["cam"]
P = nam_amp.page(RS)
r = scene.render
RAW = os.path.join(OUT, "raw")
for d in ("raw", "truth", "boost", "checks"):
    os.makedirs(os.path.join(OUT, d), exist_ok=True)
STARTED = time.time()
TIMES = C["TIMES"]


# ----------------------------------------------------------------------------- spots
def board_frame(place):
    return pedals.board_pose(SPOT[place + ".stand"], R.get("boards", {}).get(place))


def spot_world(place, k, lx=0.0, ly=0.0):
    (px, py), yaw = board_frame(place)
    x, y, a = nam_board.LIE[k]
    a = radians(a)
    x, y = x + cos(a) * lx - sin(a) * ly, y + sin(a) * lx + cos(a) * ly
    t = radians(yaw)
    return (px + cos(t) * x - sin(t) * y, py + sin(t) * x + cos(t) * y, 0.0)


def add_spots(place):
    """<place>.pedal1-6: drawn just before the place's chain (the board spot), far to near among themselves."""
    bo = C["ORDER"][place + ".board"]
    ks = sorted(range(6), key=lambda k: -C["depth"](spot_world(place, k)))
    for rank, k in enumerate(ks):
        sid = "%s.pedal%d" % (place, k + 1)
        C["SPOTS"][sid] = (place, "pedal", C["depth"](spot_world(place, k)))
        C["ORDER"][sid] = bo - 9 + rank


for p_ in PLACES:
    if p_ + ".board" in C["SPOTS"]:
        add_spots(p_)


def build_pedal(place, k, layout, paint):
    (px, py), yaw = board_frame(place)
    before = set(bpy.data.objects)
    with C["group"]("floorpedal_%s_%d" % (place, k), (px, py, 0.0), (0, 0, radians(yaw))):
        p = nam_board.pedal(RS, k, layout, paint)
    bpy.context.view_layer.update()
    p["new"] = [o for o in bpy.data.objects if o not in before]
    return p


def drop(objs):
    C["remove_item"](([], objs, []))


# ----------------------------------------------------------------------------- an EXR render (art/stage_catalogue.py render(), linear)
def render_exr(path, box, label):
    """As stage_catalogue.render(), transparent, but saved as 32-bit EXR: linear light after the look's vignette, before
    the view. Returns the pixels (h, w, 4), top row first, straight colour (Blender's EXR is premultiplied: undone)."""
    C["wait_for_quiet"]()
    if C["VIGNETTE"] is None:
        C["vignette"]()
    W, H = C["MASTER_W"], C["MASTER_H"]
    r.resolution_x, r.resolution_y = W, H
    r.film_transparent = True
    cam.data.dof.use_dof = False
    x, y, w, h = box
    r.use_border = r.use_crop_to_border = True
    r.border_min_x, r.border_max_x = (x + 0.25) / W, min(1.0, (x + w + 0.25) / W)
    r.border_min_y, r.border_max_y = (H - y - h + 0.25) / H, min(1.0, (H - y + 0.25) / H)
    vig = bpy.data.images.new("vignette", w, h, float_buffer=True)
    vig.colorspace_settings.name = "Non-Color"
    v = np.ones((h, w, 4), np.float32)
    v[..., :3] = C["VIGNETTE"][y:y + h, x:x + w, None]
    vig.pixels.foreach_set(v[::-1].ravel())
    vig.pack()
    scene.node_tree.nodes["vignette"].image = vig
    s = r.image_settings
    s.file_format, s.color_mode, s.color_depth = "OPEN_EXR", "RGBA", "32"
    t = time.time()
    bpy.ops.render.render()
    sec = time.time() - t
    bpy.data.images["Render Result"].save_render(path)
    scene.node_tree.nodes["vignette"].image = None
    bpy.data.images.remove(vig)
    a = C["load"](path)
    TIMES.append(dict(label=label, seconds=round(sec, 2), box=box, pixels=w * h, samples=int(SAMPLES)))
    print("RENDERED %-34s %7.2f s  %s" % (label, sec, box), flush=True)
    assert a.shape[:2] == (h, w), (a.shape, box)
    if PREMULT:
        al = a[..., 3:4]
        a[..., :3] = np.where(al > 1e-4, a[..., :3] / np.maximum(al, 1e-4), 0)
    return a


PREMULT = os.environ.get("FLOOR_PEDALS_PREMULT", "1") == "1"
PARTS_GREY = float(os.environ.get("FLOOR_PEDALS_PARTS_GREY", "0.15"))   # (about the twelve paints' mean albedo, lifted: the parts
                                                        # reflect their own body, and white made every cap too bright)
TMP = C["TMP"]


def holdout(objs, on):
    for o in objs:
        o.is_holdout = on


# ----------------------------------------------------------------------------- probe
def job_probe(place):
    ref = nam_board.paint_material(P, None)
    p = build_pedal(place, 0, 2, ref)
    geom = p["paint"] + p["parts"]
    box = C["box_of"](C["outline_points"](geom), 6)
    holdout(C["room_parts"], True)
    for o in p["parts"]:
        o.visible_camera = False
    global PREMULT
    PREMULT = False
    e = render_exr(os.path.join(TMP, "probe.exr"), box, "probe exr")
    png = C["load"](C["render"](os.path.join(TMP, "probe.png"), box, transparent=True, mode="RGBA", depth="16", label="probe png"))
    holdout(C["room_parts"], False)
    drop(p["new"])
    a = e[..., 3]
    edge = (a > .15) & (a < .85)
    curve = view_table(scene.view_settings.exposure)
    for name, rgb in (("premultiplied", e[..., :3] / np.maximum(a, 1e-4)[..., None]), ("straight", e[..., :3])):
        got = np.interp(rgb, *curve)
        d = np.abs(got - png[..., :3])[edge].mean() * 255
        print("PROBE if the EXR is %s: edge pixels differ from the PNG by %.2f / 255 (inner: %.2f)" % (
            name, d, (np.abs(got - png[..., :3])[a > .99].mean() * 255)), flush=True)
    print("PROBE alpha EXR vs PNG: %.4f" % np.abs(a - png[..., 3]).max(), flush=True)


# ----------------------------------------------------------------------------- the view as a table
def view_table(exposure, n=8192):
    """(x, y): displayed value (0-1) of a linear grey x, through the scene's view at `exposure` (as art/brighten.py)."""
    vs = scene.view_settings
    keep = vs.exposure
    x = np.concatenate([[0.0], 2.0 ** np.linspace(-18, 8, n - 1)])
    im = bpy.data.images.new("ramp", n, 1, float_buffer=True)
    px = np.ones((1, n, 4), np.float32)
    px[0, :, :3] = x[:, None]
    im.pixels.foreach_set(px.ravel())
    st = r.image_settings
    st.file_format, st.color_depth, st.color_mode = "PNG", "16", "RGB"
    vs.exposure = exposure
    path = os.path.join(TMP, "ramp.png")
    im.save_render(path, scene=scene)
    vs.exposure = keep
    got = bpy.data.images.load(path)
    got.colorspace_settings.name = "Non-Color"
    y = np.array(got.pixels[:], np.float32).reshape(1, n, 4)[0, :, 0]
    bpy.data.images.remove(got)
    bpy.data.images.remove(im)
    return x, y


def colour_error(exposure):
    """The per-channel table against Blender's own view on random colours (warm and saturated), worst in 1/255."""
    x, y = view_table(exposure)
    rng = np.random.default_rng(3)
    n = 4096
    cols = 2.0 ** rng.uniform(-9, 3, (n, 3)) * rng.uniform(.05, 1, (n, 3))
    im = bpy.data.images.new("cols", n, 1, float_buffer=True)
    px = np.ones((1, n, 4), np.float32)
    px[0, :, :3] = cols
    im.pixels.foreach_set(px.ravel())
    vs = scene.view_settings
    keep = vs.exposure
    vs.exposure = exposure
    path = os.path.join(TMP, "cols.png")
    im.save_render(path, scene=scene)
    vs.exposure = keep
    got = bpy.data.images.load(path)
    got.colorspace_settings.name = "Non-Color"
    g = np.array(got.pixels[:], np.float32).reshape(n, 4)[:, :3]
    bpy.data.images.remove(got)
    bpy.data.images.remove(im)
    return float(np.abs(np.interp(cols, x, y) - g).max() * 255)


def job_curves():
    e0 = scene.view_settings.exposure
    if "lift" in R.get("catalogue", {}):      # a new room's catalogue says its own (the Solo room's trial: none, as approved)
        lift = R["catalogue"]["lift"]
    else:
        lift = json.load(open(os.path.join(C["REPO"], "Assets", "stage", "equipment" if R["id"] == "equipment-room" else "catalogue", "stage.json"))).get("exposure", 0.0)
    out = dict(view=scene.view_settings.view_transform, look=scene.view_settings.look, exposure=e0, lift=lift)
    for name, e in (("raw", e0), ("bright", e0 + lift)):
        x, y = view_table(e)
        out[name] = dict(x=x.tolist(), y=y.tolist(), worstOnColours=round(colour_error(e), 3))
        print("CURVE %s at exposure %.2f: per channel against Blender on colours, worst %.3f / 255" % (name, e, out[name]["worstOnColours"]), flush=True)
    json.dump(out, open(os.path.join(OUT, "curves.json"), "w"))


# ----------------------------------------------------------------------------- the shadow (art/stage_catalogue.py job_layer's)
def shadow_layer(base, geom, kind="pedal"):
    """The item's shadow and floor reflection: as stage_catalogue.job_layer, for objects already built. Writes
    <base>.shadow.png, returns its box."""
    lo, hi = C["world_bounds"](geom)
    floor_z = 0.0
    tall = hi.z - floor_z
    reach, front = max(0.45, 0.6 * tall), max(0.6, 1.3 * tall)
    W, H = C["W"], C["H"]
    bare_ = C["bare_room"]()
    for o in geom:
        o.hide_render, o.visible_camera, o.visible_transmission = False, False, False
    for attempt in range(3):
        around = [(x_, y_, z_) for x_ in (lo.x - reach, hi.x + reach) for y_ in (max(C["CAM_POS"].y + 0.45, lo.y - front), hi.y + reach) for z_ in (floor_z, hi.z + reach * 0.5)]
        x, y, w, h = C["box_of"]([C["project"](c) for c in around], 4)
        x, y, w, h = search_box = [x // 2 * 2, y // 2 * 2, min(W - x // 2 * 2, (w + 3) // 2 * 2), min(H - y // 2 * 2, (h + 3) // 2 * 2)]
        hx, hy, hw, hh = [v // 2 for v in search_box]
        lit = C["load"](C["render"](os.path.join(TMP, "lit.png"), [hx, hy, hw, hh], mode="RGB", depth="16", label="%s shadow" % os.path.basename(os.path.dirname(base)), half=True))[..., :3]
        dark = 1.0 - C["lum"](lit) / np.maximum(C["lum"](bare_[hy:hy + hh, hx:hx + hw]), 1e-4)
        dark = C["twice"](dark)
        dark = np.clip(dark, 0.0, 1.0) * C["near_item"](search_box, lo, hi, reach, front)
        sides = [dark[0] if y > 0 else None, dark[-1] if y + h < H else None, dark[:, 0] if x > 0 else None, dark[:, -1] if x + w < W else None]
        edge = float(np.percentile(np.concatenate([s_ for s_ in sides if s_ is not None] + [np.zeros(4)]), 99))
        if edge <= C["SHADOW_FADE"][0] * 2 or attempt == 2:
            break
        reach, front = reach * 1.6, front * 1.6
    k = 12
    t = np.clip((C["box_blur"](dark, k) - C["SHADOW_FADE"][0]) / (C["SHADOW_FADE"][1] - C["SHADOW_FADE"][0]), 0.0, 1.0)
    dark = dark * t * t * (3 - 2 * t) * C["feather"](h, w, 2)
    ys, xs = np.nonzero(dark >= 0.5 / 255)
    tx0, ty0, tx1, ty1 = (max(0, xs.min() - 1), max(0, ys.min() - 1), min(w, xs.max() + 2), min(h, ys.max() + 2)) if len(xs) else (0, 0, 1, 1)
    pngio.write(base + ".shadow.png", C["u8"](dark[ty0:ty1, tx0:tx1]))
    for o in geom:
        o.visible_camera = o.visible_transmission = True
    return [x + int(tx0), y + int(ty0), int(tx1 - tx0), int(ty1 - ty0)]


# ----------------------------------------------------------------------------- the bodies
def body_render(place, k, layout, ref):
    """One body: its parts (RGBA, the room's view) and its paint (white and black, linear). Returns (box, parts u8,
    light rgb, sheen rgb, cover), all in box."""
    sid = "%s.pedal%d" % (place, k + 1)
    p = build_pedal(place, k, layout, ref)
    geom = p["paint"] + p["parts"]
    box = C["box_of"](C["outline_points"](geom), 6)
    holdout(C["room_parts"], True)
    holdout(p["paint"], True)
    nam_board.set_paint(ref, (PARTS_GREY,) * 3)         # what the knobs and jacks see of their own body: a middling paint
    parts = C["load"](C["render"](os.path.join(TMP, "parts.png"), box, transparent=True, mode="RGBA", label="%s nam_pedal_%s parts" % (sid, layout)))
    holdout(p["paint"], False)
    for o in p["parts"]:
        o.visible_camera = False
    nam_board.set_paint(ref, (1.0, 1.0, 1.0))
    wt = render_exr(os.path.join(TMP, "white.exr"), box, "%s nam_pedal_%s white" % (sid, layout))
    nam_board.set_paint(ref, (0.0, 0.0, 0.0))
    bk = render_exr(os.path.join(TMP, "black.exr"), box, "%s nam_pedal_%s black" % (sid, layout))
    nam_board.set_paint(ref, (1.0, 1.0, 1.0))
    for o in p["parts"]:
        o.visible_camera = True
    holdout(C["room_parts"], False)
    drop(p["new"])
    cover = np.clip(wt[..., 3], 0, 1)
    return box, C["u8"](parts), np.maximum(wt[..., :3] - bk[..., :3], 0), np.maximum(bk[..., :3], 0), cover


def half_hit(alpha):
    """As stage_catalogue.hit_mask, at half size (a pedal is 20 to 80 pixels wide)."""
    m = C["dilate"](alpha > 25, 4)
    h, w = m.shape
    h2, w2 = -(-h // 2), -(-w // 2)
    padded = np.zeros((h2 * 2, w2 * 2), dtype=bool)
    padded[:h, :w] = m
    return C["fill_holes"](padded.reshape(h2, 2, w2, 2).any(axis=(1, 3)))


def job_bodies(place):
    ref = nam_board.paint_material(P, None)
    L = C["LAYERS"]
    for k in range(6):
        sid = "%s.pedal%d" % (place, k + 1)
        folder = os.path.dirname(C["layer_path"](sid, "x"))
        t0 = time.time()
        if not os.path.exists(os.path.join(folder, "body.shadow.png")):
            p = build_pedal(place, k, 3, ref)
            sbox = shadow_layer(os.path.join(folder, "body"), p["paint"] + p["parts"])
            drop(p["new"])
            json.dump(dict(shadowBox=sbox, seconds=round(time.time() - t0, 1)), open(os.path.join(folder, "body.json"), "w"))
        sinfo = json.load(open(os.path.join(folder, "body.json")))
        got = {}
        for layout in (1, 2, 3, 4):
            item = "nam_pedal_%d" % layout
            t1 = time.time()
            box, parts, light, sheen, cover = body_render(place, k, layout, ref)
            a = np.maximum(parts[..., 3], C["u8"](cover))
            ys, xs = np.nonzero(a)
            x0, y0, x1, y1 = max(0, xs.min() - 1), max(0, ys.min() - 1), min(a.shape[1], xs.max() + 2), min(a.shape[0], ys.max() + 2)
            crop = (slice(y0, y1), slice(x0, x1))
            b = [box[0] + int(x0), box[1] + int(y0), int(x1 - x0), int(y1 - y0)]
            base = os.path.join(folder, item)
            pngio.write(base + ".png", parts[crop])
            np.savez_compressed(os.path.join(RAW, "%s.%s.npz" % (sid, item)), light=light[crop].astype(np.float32), sheen=sheen[crop].astype(np.float32), cover=cover[crop].astype(np.float32))
            got[item] = (b, a[crop])
            L.setdefault(sid, {})[item] = dict(box=b, paint=True, shadow="body.shadow.png", shadowBox=sinfo["shadowBox"], hit="body.hit.png", hitScale=2,
                                               seconds=round(time.time() - t1, 1), bytes=os.path.getsize(base + ".png"))
            print("BODY %s %s %s light max %.3f (99.9%% %.3f), sheen max %.3f, %.1f s" % (sid, item, b, light.max(), np.percentile(light[cover > .5], 99.9) if (cover > .5).any() else 0,
                                                                                    sheen.max(), time.time() - t1), flush=True)
        # one hit mask for the spot: the four bodies together, in their union box (every layer says its own box)
        ux0, uy0 = min(b[0] for b, _ in got.values()), min(b[1] for b, _ in got.values())
        ux1, uy1 = max(b[0] + b[2] for b, _ in got.values()), max(b[1] + b[3] for b, _ in got.values())
        U = np.zeros((uy1 - uy0, ux1 - ux0), np.uint8)
        for b, a in got.values():
            sl = (slice(b[1] - uy0, b[1] - uy0 + b[3]), slice(b[0] - ux0, b[0] - ux0 + b[2]))
            U[sl] = np.maximum(U[sl], a)
        pngio.write(os.path.join(folder, "body.hit.png"), half_hit(U).astype(np.uint8) * 255)
        for item in got:
            L[sid][item]["hitBox"] = [ux0, uy0, ux1 - ux0, uy1 - uy0]
        C["write_index"]()
        print("SPOT %s done in %.0f s" % (sid, time.time() - t0), flush=True)


# ----------------------------------------------------------------------------- the chains
_place_item = C["place_item"]


def under(o, prefix):
    while o is not None:
        if o.name.startswith(prefix):
            return True
        o = o.parent
    return False


def place_item_cut(spot, item, whole=False):
    """stage_catalogue.place_item, with the built-in amp's pedals as cut-outs of its chain picture (not in it)."""
    nam_board.BODY_PAINT[0] = nam_board.paint_material(P, None)
    seen, new, cutters = _place_item(spot, item, whole)
    if item.startswith("nam_board_"):
        bodies = [o for o in new if o.type in ("MESH", "CURVE") and under(o, "pedals_nam_") and not o.hide_render]
        seen = [o for o in seen if o not in bodies]
        cutters = cutters + bodies
    return seen, new, cutters


C["place_item"] = place_item_cut


def job_chains(place):
    for n in range(1, 7):
        item = "nam_board_%d" % n
        C["job_layer"](place + ".board", item)
        hit = C["layer_path"](place + ".board", item) + ".hit.png"
        if os.path.exists(hit):                          # a chain is nothing to point at
            os.remove(hit)
        C["LAYERS"][place + ".board"][item].pop("hitScale", None)
    C["write_index"]()


def job_lead(place):
    C["job_layer"](place + ".lead", "lead_nam_2x12")


# ----------------------------------------------------------------------------- the truth and the Boost
TRUTH = [(1, "slate", 2), (2, "orange", 3), (3, "black", 4), (4, "cream", 1), (5, "sky-blue", 2), (6, "olive", 4)]   # spot, paint, knobs


def paints():
    return {p["id"]: p for p in json.load(open(os.path.join(C["REPO"], "Assets", "amp", "page.json")))["board"]["paints"]}


def lin_hex(h):
    c = np.array([int(h[i:i + 2], 16) / 255 for i in (1, 3, 5)])
    return np.where(c <= .04045, c / 12.92, ((c + .055) / 1.055) ** 2.4)


LIFT = float(os.environ.get("FLOOR_PEDALS_LIFT", "2.0"))


def job_truth(place):
    """Six pedals in six paints (TRUTH) really in the room with chain 6 and their shadows, as one picture."""
    pt = paints()
    made = []
    amp = C["build_rig"](place + ".amp", "nam_plain_2x12")
    for o in amp.children_recursive:
        o.hide_render = True
    before = set(bpy.data.objects)
    nam_board.BODY_PAINT[0] = nam_board.paint_material(P, None)
    C["build_chain"](place, "nam:6", amp, "board")
    chain = [o for o in bpy.data.objects if o not in before]
    for o in chain:
        if under(o, "pedals_nam_"):
            o.hide_render = True
    boxes = []
    for k, pid, layout in TRUTH:
        m = nam_board.paint_material(P, tuple(np.minimum(1, LIFT * lin_hex(pt[pid]["hex"]))), name="nam_truth_" + pid)
        p = build_pedal(place, k - 1, layout, m)
        made += p["new"]
        L = C["LAYERS"]["%s.pedal%d" % (place, k)]["nam_pedal_%d" % layout]
        boxes += [L["box"], L["shadowBox"]]
    boxes.append(C["LAYERS"][place + ".board"]["nam_board_6"]["box"])
    x0, y0 = min(b[0] for b in boxes) - 8, min(b[1] for b in boxes) - 8
    x1, y1 = max(b[0] + b[2] for b in boxes) + 8, max(b[1] + b[3] for b in boxes) + 8
    box = [x0, y0, x1 - x0, y1 - y0]
    fstop = C["HOME"].pop("fstop", None)                # the gear sharp (the plate's far room may be out of focus)
    C["render"](os.path.join(OUT, "truth", place + ".png"), box, mode="RGB", depth="16", label="truth " + place)
    if fstop is not None:
        C["HOME"]["fstop"] = fstop
    json.dump(dict(box=box, pedals=TRUTH, lift=LIFT, dof=False), open(os.path.join(OUT, "truth", place + ".json"), "w"))
    drop(made + chain + [amp] + list(amp.children_recursive))


def job_boost(place):
    """The Boost really painted slate at spot 1, alone (as a body layer, the room a holdout): beside nam_pedal_2 tinted."""
    pt = paints()
    m = nam_board.paint_material(P, tuple(np.minimum(1, LIFT * lin_hex(pt["slate"]["hex"]))), name="nam_truth_slate")
    for layout, name in (("boost", "boost"), (2, "two")):
        p = build_pedal(place, 0, layout, m)
        L = C["LAYERS"][place + ".pedal1"]["nam_pedal_2"]
        holdout(C["room_parts"], True)
        C["render"](os.path.join(OUT, "boost", "%s.%s.png" % (place, name)), L["box"], transparent=True, mode="RGBA", label="boost " + name)
        holdout(C["room_parts"], False)
        drop(p["new"])
    json.dump(dict(box=C["LAYERS"][place + ".pedal1"]["nam_pedal_2"]["box"], lift=LIFT), open(os.path.join(OUT, "boost", place + ".json"), "w"))


# ----------------------------------------------------------------------------- the fit at every place of the room
def poly(k, grow=0.0, back=0.0):
    x, y, a = nam_board.LIE[k]
    a = radians(a)
    w, d = nam_board.PEDAL_W / 2 + grow, nam_board.PEDAL_D / 2 + grow
    return [(x + cos(a) * u - sin(a) * v, y + sin(a) * u + cos(a) * v) for u, v in ((-w, -d), (w, -d), (w, d + back), (-w, d + back))]


def seg_poly_dist(a, b, Pg):
    """Smallest distance from segment ab to polygon Pg (0 if they cross or ab is inside)."""
    A, B = np.array(a, float), np.array(b, float)
    Q = [np.array(q, float) for q in Pg]
    n = len(Q)

    def sd(p, q1, q2):
        d = q2 - q1
        t = np.clip(np.dot(p - q1, d) / max(np.dot(d, d), 1e-12), 0, 1)
        return float(np.linalg.norm(p - (q1 + t * d)))

    def cross(o, u, v):
        return (u[0] - o[0]) * (v[1] - o[1]) - (u[1] - o[1]) * (v[0] - o[0])
    if pedals.inside([tuple(A)], pedals.ccw([tuple(q) for q in Q])):
        return 0.0
    for i in range(n):
        q1, q2 = Q[i], Q[(i + 1) % n]
        if cross(A, B, q1) * cross(A, B, q2) < 0 and cross(q1, q2, A) * cross(q1, q2, B) < 0:
            return 0.0
    return min([sd(A, Q[i], Q[(i + 1) % n]) for i in range(n)] + [sd(B, Q[i], Q[(i + 1) % n]) for i in range(n)] + [sd(Q[i], A, B) for i in range(n)])


def job_fit():
    out = {}
    bw, bd, _ = nam_board.size()
    clear = [(-bw / 2, -bd / 2), (bw / 2, -bd / 2), (bw / 2, bd / 2), (-bw / 2, bd / 2)]
    feet = [poly(k) for k in range(6)]
    local = dict(inClear=all(pedals.inside(f, pedals.ccw(clear)) for f in feet),
                 gapsMM=[round(min(seg_poly_dist(feet[i][j], feet[i][(j + 1) % 4], feet[i + 1]) for j in range(4)) * 1000, 1) for i in range(5)],
                 extent=[round(min(p[0] for f in feet for p in f), 3), round(max(p[0] for f in feet for p in f), 3),
                         round(min(p[1] for f in feet for p in f), 3), round(max(p[1] for f in feet for p in f), 3)])
    out["local"] = local
    print("FIT the six in the board frame: %s" % local, flush=True)
    ref = nam_board.paint_material(P, None)
    GW, GH = C["MW"] // 4, C["MH"] // 4
    for place in PLACES:
        if place + ".stand" not in SPOT:
            continue
        res = {}
        (px, py), yaw = board_frame(place)
        t = radians(yaw)
        Mi = lambda X, Y: (cos(t) * (X - px) + sin(t) * (Y - py), -sin(t) * (X - px) + cos(t) * (Y - py))
        via = R.get("boards", {}).get(place, {}).get("ampVia")
        toward = Mi(*via[0]) if via else None
        # the amp lead from pedal n to the meeting point, against the pedals there (theirs and the n - 1 before)
        worst = []
        for n in range(1, 7):
            route = nam_board.amp_route(n, toward)
            segs = list(zip(route, route[1:]))[1:]        # (its first step leaves pedal n's own jack)
            for k in range(n):
                worst.append((min(seg_poly_dist(a, b, poly(k)) for a, b in segs) * 1000, n, k + 1))
        res["ampRouteClearMM"] = round(min(w[0] for w in worst), 1)
        res["ampRouteWorst"] = min(worst)[1:]
        q = nam_board.amp_route(6, toward)[-2:]
        res["meetingPoint"] = [[round(v, 3) for v in p_] for p_ in q]
        res["meetingClearMM"] = round(min(seg_poly_dist(q[0], q[1], poly(k)) for k in range(6)) * 1000, 1)
        # what the camera sees: the six bodies against what is drawn before them (the place's amp, lead, stand)
        maps, made = {}, []
        for k in range(6):
            p = build_pedal(place, k, 4, ref)
            maps[k] = pedals.depth_map(cam, p["paint"] + p["parts"], (GW, GH))
            made += p["new"]
        drop(made)
        before = {}
        for spot, item in ((place + ".amp", "nam_plain_4x12"), (place + ".lead", "lead_nam_4x12"), (place + ".stand", "pbass"), (place + ".stand", "lespaul")):
            if spot not in C["SPOTS"]:
                continue
            m = C["place_item"](spot, item)
            d = pedals.depth_map(cam, m[0], (GW, GH))
            if m[2]:
                a_ = pedals.depth_map(cam, m[2], (GW, GH))
                d[a_ < d] = np.inf
            before["%s %s" % (spot, item)] = d
            C["remove_item"](m)
        bad = {}
        for name, d in before.items():
            n_bad = sum(int(((d < maps[k] - 0.02) & np.isfinite(maps[k])).sum()) for k in range(6))
            if n_bad:
                bad[name] = n_bad
        res["inFrontOfPedals"] = bad                  # quarter pixels where something drawn before a pedal is nearer
        def wrong_of(order):
            wrong = 0
            for i, a in enumerate(order):
                for b in order[i + 1:]:               # a drawn before b: b must not be farther where they overlap
                    wrong += WR[a][b]
            return wrong
        WR = [[int(((maps[a] < maps[b] - 0.01) & np.isfinite(maps[b])).sum()) for b in range(6)] for a in range(6)]
        order = sorted(range(6), key=lambda k: C["ORDER"]["%s.pedal%d" % (place, k + 1)])
        res["pedalOrderWrongByCentre"] = wrong_of(order)
        # the six's own far-to-near order from where they really overlap (step 4): the order with the fewest wrong
        # pixels, the centres' order where it is a tie
        import itertools
        best = min(itertools.permutations(range(6)), key=lambda o: (wrong_of(o), sum(abs(o.index(k) - order.index(k)) for k in range(6))))
        if list(best) != order:
            bo = C["ORDER"][place + ".board"]
            for rank, k in enumerate(best):
                C["ORDER"]["%s.pedal%d" % (place, k + 1)] = bo - 9 + rank
            order = list(best)
        res["pedalOrder"] = [k + 1 for k in order]
        res["pedalOrderWrong"] = wrong_of(order)
        res["overlapPx"] = sum(int((np.isfinite(maps[a]) & np.isfinite(maps[b])).sum()) for i, a in enumerate(order) for b in order[i + 1:])
        res["widthPx"] = [int(np.isfinite(maps[k]).any(0).sum() * 4) for k in range(6)]
        out[place] = res
        print("FIT %-4s %s" % (place, res), flush=True)
    out["checkPlaces"] = pedals.check_places(R, SPOT, ["nam:6"]) if R.get("checkPlaces", True) else "not run"
    print("FIT check_places (the room's clear floor, nam:6): %s" % (out["checkPlaces"] or "nothing to report"), flush=True)
    import hashlib
    geo = dict(lie=nam_board.LIE, size=[nam_board.PEDAL_W, nam_board.PEDAL_D, nam_board.PEDAL_H], jacks=[nam_board.JACK_X, nam_board.JACK_Z],
               meeting={p_: out[p_]["meetingPoint"] for p_ in sorted(out) if isinstance(out[p_], dict) and "meetingPoint" in out[p_]},
               frames={p_: [[round(v, 4) for v in board_frame(p_)[0]], round(board_frame(p_)[1], 3)] for p_ in PLACES if p_ + ".stand" in SPOT})
    out["geometry"] = hashlib.sha1(json.dumps(geo, sort_keys=True).encode()).hexdigest()[:16]
    out["geometryOf"] = geo
    print("FIT geometry %s" % out["geometry"], flush=True)
    json.dump(out, open(os.path.join(OUT, "checks", "fit.json"), "w"), indent=1)


# ----------------------------------------------------------------------------- run
try:
    for j in JOBS:
        name, _, arg = j.partition(":")
        t = time.time()
        {"probe": job_probe, "curves": job_curves, "bodies": job_bodies, "chains": job_chains, "lead": job_lead,
         "truth": job_truth, "boost": job_boost, "fit": job_fit}[name](*([arg] if arg else []))
        print("JOB %s %.0f s" % (j, time.time() - t), flush=True)
finally:
    C["write_index"]()
    tj = os.path.join(OUT, "times.json")
    prev = json.load(open(tj)) if os.path.exists(tj) else []
    json.dump(prev + TIMES, open(tj, "w"), indent=1)
print("FLOOR PEDALS DONE in %.0f s" % (time.time() - STARTED), flush=True)

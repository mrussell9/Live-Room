"""Phase 2 of the photoreal Stage (docs/stage-photoreal-plan.md 2.4 to 2.7): the room plate and the per-spot catalogue.

    /Applications/Blender.app/Contents/MacOS/Blender -b --factory-startup -P art/stage_catalogue.py -- <out dir> [samples] [scale] [GPU|CPU] [jobs...]

The room comes from art/stage/room.json through art/build_room.py (colour look), the items from art/render.py's
builders and our own house items, their sources and licences from art/items.json. Jobs, in the order given:

    checks              the block-out checks (art/build_room.py, silhouettes), name tags included -> checks/
    plate               plate.png (8-bit) and plate.jpg: the empty room, no gear, no cue mixers
    layer:<spot>=<item>[,<spot>=<item>...]   item-in-spot layers (beauty, shadow, hit mask) -> layers/<spot>/<item>.*
    house               every house item in every spot that takes it (Design/03-stage.md P4)
    band:<name>         the layers of a standard band (see BANDS)
    truth:<name>        that band really in the room (full frame) and its composite from plate + layers, compared
    catalogue           every item in every spot (about 250 layers: hours on this Mac; ask first)
    index               stage.json and credits.json from what is in <out dir>

Writes stage.json (plan 2.5 shape) and credits.json after every run. Renders refuse to start while the band's
installed app is running. Everything that imports bpy stays in art/ (a build tool; never shipped with the app).
"""
import bpy, sys, os, json, math, time, subprocess, resource
import numpy as np
from math import radians, cos
from mathutils import Vector

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import pngio

argv = sys.argv[sys.argv.index("--") + 1:]
OUT = os.path.abspath(argv[0])
SAMPLES = int(argv[1]) if len(argv) > 1 else 64
SCALE = float(argv[2]) if len(argv) > 2 else 1.0
DEVICE = argv[3] if len(argv) > 3 else "GPU"
JOBS = argv[4:] or ["checks", "plate", "house", "band:four", "truth:four"]
for sub in ("layers", "checks", "truth", "tmp"):
    os.makedirs(os.path.join(OUT, sub), exist_ok=True)
TMP = os.path.join(OUT, "tmp")

# ----------------------------------------------------------------------------- the room (art/build_room.py, colour look)
os.environ["LIVEROOM_LOOK"] = "colour"
saved = sys.argv
sys.argv = [saved[0], "--", os.path.join(OUT, "checks"), "16", str(SCALE), DEVICE, "none"]
B = {"__file__": os.path.join(HERE, "build_room.py"), "__name__": "build_room"}
exec(compile(open(B["__file__"]).read(), B["__file__"], "exec"), B)
sys.argv = saved
scene, R, SPOT, SPOTS = B["scene"], B["R"], B["SPOT"], B["SPOTS"]
MW, MH, SAFE, W, H = B["MW"], B["MH"], B["SAFE"], B["W"], B["H"]
r = scene.render

# ----------------------------------------------------------------------------- item builders (art/render.py, without its scene reset)
src = open(os.path.join(HERE, "render.py")).read().split("# ----------------------------------------------------------------------------- render setup")[0]
src = src.replace("bpy.ops.wm.read_factory_settings(use_empty=True)", "")
sys.argv = [saved[0], "--", "room", "unused"]
RS = {"__file__": os.path.join(HERE, "render.py"), "__name__": "render_defs"}
exec(compile(src, RS["__file__"], "exec"), RS)
sys.argv = saved
group, tube, sphere, cyl, box, pbr = RS["group"], RS["tube"], RS["sphere"], RS["cyl"], RS["box"], RS["pbr"]

ITEMS = json.load(open(os.path.join(HERE, "items.json")))
ITEM = {i["id"]: i for i in ITEMS["items"]}


def licence_of(item_id):
    return ITEMS["sources"][ITEM[item_id]["source"]]["licence"]


# Build check (plan 2.7, 2.9): every item's licence is CC0, CC-BY or our own, and none uses a removed model
bad = [i["id"] for i in ITEMS["items"] if licence_of(i["id"]) not in ITEMS["allowed"]]
removed = {r_["file"] for r_ in ITEMS["removed"]}
bad += [i["id"] for i in ITEMS["items"] if ITEMS["sources"][i["source"]].get("file") in removed]
bad += [k for k, v in ITEMS["sources"].items() if v["licence"] == "CC-BY-4.0" and not all(v.get(f) for f in ("title", "author", "url", "what"))]
if bad:
    raise SystemExit("LICENCE: not allowed in the catalogue, or a credit is incomplete: %s" % bad)
print("LICENCE: %d items, all %s; no removed model used" % (len(ITEMS["items"]), "/".join(ITEMS["allowed"])))


def guitar_on_stand(model):
    """A downloaded guitar or bass on our tubular stand, its feet kept within the stand footprint (0.45 x 0.50)."""
    bm, foam = RS["mat_black_metal"](), RS["mat_rubber"]()
    length = RS["models"].LIBRARY[model]["length"]
    lean = radians(-9)
    with group("stand_" + model, (0, -0.085, 0)):
        with group("guitar", (0, -0.01, 0.2), (lean, 0, 0)) as holder:
            RS["models"].load(model, holder)
        hub = Vector((0, 0.1, 0.36))
        top_z = 0.2 + length * 0.66 * cos(lean)
        tube(hub + Vector((0, 0, -0.06)), (0, 0.1 + 0.16 * (top_z - 0.36), top_z), 0.011, bm)
        for foot in ((-0.20, -0.11, 0.012), (0.20, -0.11, 0.012), (0, 0.30, 0.012)):
            tube(hub, foot, 0.011, bm)
            sphere(0.016, foot, foam)
        tube((-0.11, 0.07, 0.25), (0.11, 0.07, 0.25), 0.01, bm)
        tube((0, 0.07, 0.25), hub, 0.01, bm)
        for sx in (-1, 1):
            tube((sx * 0.11, 0.07, 0.25), (sx * 0.11, -0.08, 0.185), 0.012, foam)
            tube((sx * 0.11, -0.08, 0.185), (sx * 0.11, -0.095, 0.225), 0.012, foam)
        ny = 0.1 + 0.16 * (top_z - 0.36)
        for sx in (-1, 1):
            tube((0, ny, top_z), (sx * 0.035, ny - 0.03, top_z), 0.009, foam)
            tube((sx * 0.035, ny - 0.03, top_z), (sx * 0.035, ny - 0.085, top_z + 0.01), 0.009, foam)


def throne(loc=(0, 0, 0)):
    x, y, z = loc
    seat = pbr("throne_seat", (0.015, 0.015, 0.015), rough=0.55)
    bm = RS["mat_black_metal"]()
    cyl(0.18, 0.08, (x, y, z + 0.52), m=seat, bev=0.02, seg=40)
    tube((x, y, z + 0.18), (x, y, z + 0.52), 0.016, bm)
    for a in range(3):
        ang = a * 2 * math.pi / 3 + math.pi / 2
        foot = (x + 0.24 * math.cos(ang), y + 0.24 * math.sin(ang), z + 0.012)
        tube((x, y, z + 0.22), foot, 0.012, bm)
        sphere(0.016, foot, RS["mat_rubber"]())


KIT_FINISH = {"blue": None, "black": ((0.012, 0.012, 0.013), 0.25), "natural": ((0.42, 0.24, 0.11), 0.35)}


def drum_kit(finish, with_throne=True):
    before = set(bpy.data.objects)
    with group("kit_centred", (0.115, 0.02, 0)):          # the model's cymbal stands reach further left than right
        RS["drum_kit"]("drums_blue")
    if KIT_FINISH[finish]:
        colour, rough = KIT_FINISH[finish]
        m = pbr("kit_shell_" + finish, colour, rough=rough, clearcoat=0.6)
        for o in bpy.data.objects:
            if o not in before and o.type == "MESH":
                for slot in o.material_slots:
                    if slot.material and slot.material.name.startswith("Main_Color"):
                        slot.material = m
    if with_throne:
        throne((0.0, 0.58, 0.0))


def house_combo():
    """The house amp (P4): a small, plain black combo, lower than any player's rig. No logo."""
    w, h, d = 0.52, 0.44, 0.25
    shell = RS["mat_covering"]("house_tolex", (0.012, 0.012, 0.012), 900, 0.35)
    cloth = RS["mat_grille"]("house_cloth", (0.01, 0.01, 0.01), (0.07, 0.07, 0.07), scale=160)
    panel = pbr("house_panel", (0.02, 0.02, 0.02), rough=0.35, metallic=0.6)
    with group("house_combo", (0, 0, 0.02)):
        box((w, d, h), (0, 0, h / 2), m=shell, bev=0.012)
        box((w - 0.05, 0.01, h - 0.13), (0, -d / 2 - 0.002, (h - 0.1) / 2 + 0.02), m=cloth)
        box((w - 0.05, 0.01, 0.06), (0, -d / 2 - 0.002, h - 0.05), m=panel, bev=0.002)
        for i in range(6):
            RS["round_knob"]((-0.16 + i * 0.05, -d / 2 - 0.008, h - 0.05), pbr("house_knob", (0.02, 0.02, 0.02), rough=0.35))
        box((0.16, 0.025, 0.01), (0, 0, h + 0.012), m=RS["mat_leather"](), bev=0.004)
        for sx in (-1, 1):
            for cy in (-d / 2 + 0.04, d / 2 - 0.04):
                cyl(0.016, 0.02, (sx * (w / 2 - 0.05), cy, -0.01), m=RS["mat_rubber"](), seg=20)


def house_keys():
    """An empty X stand and a stool (P4)."""
    bm = RS["mat_black_metal"]()
    for sx in (-0.42, 0.42):
        tube((sx, -0.18, 0.01), (sx, 0.18, 0.72), 0.014, bm)
        tube((sx, 0.18, 0.01), (sx, -0.18, 0.72), 0.014, bm)
        tube((sx - 0.03, -0.17, 0.73), (sx - 0.03, 0.17, 0.73), 0.012, bm)
        tube((sx + 0.03, -0.17, 0.73), (sx + 0.03, 0.17, 0.73), 0.012, bm)
    tube((-0.42, 0.0, 0.37), (0.42, 0.0, 0.37), 0.016, bm)
    seat = pbr("stool_seat", (0.015, 0.015, 0.015), rough=0.55)
    cyl(0.16, 0.06, (0, 0.12, 0.5), m=seat, bev=0.015, seg=36)
    for a in range(4):
        ang = a * math.pi / 2 + math.pi / 4
        tube((0, 0.12, 0.5), (0.16 * math.cos(ang), 0.12 + 0.16 * math.sin(ang), 0.01), 0.011, bm)


def nolly(head, cab):
    RS["nolly_cab"](cab)
    with group("head", (0, 0.01, 0.50)):
        RS["nolly_head"](head)


def darkglass(cab, pedal):
    RS["darkglass_cab"](cab)
    with group("pedal", (0, 0, {"8x10": 1.23, "2x10": 0.92}[cab])):
        RS["darkglass_pedal"](pedal)


def centred(dx, fn):
    with group("centred", (dx, 0, 0)):
        fn()


def builder(item_id):
    if item_id in ("strat", "lespaul", "es335", "acoustic", "pjbass", "pbass"):
        return lambda: guitar_on_stand(item_id)
    if item_id.startswith("toneking_"):
        return lambda: centred(0.08, lambda: RS["tone_king"](item_id.split("_")[1]))     # its cable lies out to the left
    if item_id.startswith("nolly_"):
        _, h, c = item_id.split("_")
        return lambda: centred(0.035, lambda: nolly(h, c))      # the head's cable lies out to the left; the cab is symmetric
    if item_id.startswith("darkglass_"):
        _, c, p = item_id.split("_")
        return lambda: darkglass(c, p)
    return {"drums_blue": lambda: drum_kit("blue"), "drums_black": lambda: drum_kit("black"), "house_kit": lambda: drum_kit("natural"),
            "keys": lambda: RS["models"].load("keys", RS["PARENTS"][-1]), "mic": lambda: RS["models"].load("mic", RS["PARENTS"][-1]), "house_throne": throne,
            "house_keys": house_keys, "house_combo": house_combo}[item_id]


CUES = {f["id"]: f for f in R["foreground"] if f["kind"] == "cueMixer"}     # cue mixers: their own spots, ids as in room.json


def cue_of(station):
    return "cue.v" if station in ("v1", "v2", "v3") else ("cue." + station if "cue." + station in CUES else None)


def items_for(spot):
    """Which items stand in a spot (plan 1.5, Design/03-stage.md P4)."""
    k = SPOT[spot]["kind"] if spot in SPOT else "cue"
    out = [i["id"] for i in ITEMS["items"] if i["kind"] == k and (not i.get("spots") or spot in i["spots"])]
    if spot == "d2.kit":
        out = [i for i in out if i != "house_kit"]
    if spot == "d1.kit":
        out = [i for i in out if i != "house_throne"]
    return out


# ----------------------------------------------------------------------------- scene state: nothing of the block-out is rendered
for o in list(B["OBJS"]["spot"].values()) + [p for ps in B["OBJS"]["shape"].values() for p in ps]:
    o.hide_render = True
B["show_cues"](set())
room_parts = [o for o in B["ROOM_COLL"].objects if o.type in ("MESH", "CURVE") and o.get("role") in ("room", "fg", "glass", "ctrl")]
r.resolution_x, r.resolution_y = W, H
r.use_compositing = False
B["VL_LAB"].use = False
scene.cycles.samples = SAMPLES
scene.cycles.seed = 0


def band_app_running():
    lines = subprocess.run(["ps", "-axo", "comm"], capture_output=True, text=True).stdout.splitlines()
    return [l for l in lines if l.strip().endswith("/Contents/MacOS/Live Room") and "/build-drums/" not in l]


TIMES = []


def machine_state():
    """Thermal and memory state, read without sudo: pmset's thermal notes and the kernel's pressure level (1 normal, 2 warn, 4 critical)."""
    therm = subprocess.run(["pmset", "-g", "therm"], capture_output=True, text=True).stdout
    therm = "; ".join(l.strip() for l in therm.splitlines() if l.strip() and "No " not in l) or "no thermal or performance warning"
    level = subprocess.run(["sysctl", "-n", "kern.memorystatus_vm_pressure_level"], capture_output=True, text=True).stdout.strip()
    return therm, int(level or 0)


def wait_for_band_app():
    """The band's installed app pauses the run (between renders, so nothing is cut off) until it has closed. Never touched."""
    running = band_app_running()
    if not running:
        return
    t = time.time()
    print("PAUSED %s: the band's app is running (%s); waiting for it to close" % (time.strftime("%H:%M:%S"), running[0]), flush=True)
    while band_app_running():
        time.sleep(30)
    print("RESUMED %s after %.0f s" % (time.strftime("%H:%M:%S"), time.time() - t), flush=True)
    PAUSES.append(dict(at=time.strftime("%Y-%m-%d %H:%M:%S"), seconds=round(time.time() - t)))


PAUSES = []


def render(path, box=None, transparent=False, mode="RGB", depth="8", label=""):
    wait_for_band_app()
    r.film_transparent = transparent
    if box is None:
        r.use_border = False
    else:
        x, y, w, h = box
        r.use_border = r.use_crop_to_border = True
        # Blender truncates border edges to pixels: a quarter-pixel bias keeps them exact (checked by the bordertest job)
        r.border_min_x, r.border_max_x = (x + 0.25) / W, min(1.0, (x + w + 0.25) / W)
        r.border_min_y, r.border_max_y = (H - y - h + 0.25) / H, min(1.0, (H - y + 0.25) / H)
    s = r.image_settings
    s.file_format, s.color_mode, s.color_depth, s.compression = "PNG", mode, depth, 15
    t = time.time()
    bpy.ops.render.render()
    sec = time.time() - t
    bpy.data.images["Render Result"].save_render(path)
    if box is not None:
        got = bpy.data.images.load(path)
        size = tuple(got.size)
        bpy.data.images.remove(got)
        assert size == (box[2], box[3]), "border render %s came out %s" % (box, size)
    TIMES.append(dict(label=label, seconds=round(sec, 2), box=box, pixels=(box[2] * box[3]) if box else W * H))
    print("RENDERED %-34s %7.2f s  %s" % (label, sec, box))
    return path


def load(path, remove=True):
    im = bpy.data.images.load(path)
    im.colorspace_settings.name = "Non-Color"
    w, h = im.size
    a = np.empty(w * h * im.channels, dtype=np.float32)
    im.pixels.foreach_get(a)
    c = im.channels
    bpy.data.images.remove(im)
    if remove:
        os.remove(path)
    return a.reshape(h, w, c)[::-1]


def u8(a):
    return np.clip(np.round(a * 255.0), 0, 255).astype(np.uint8)


def lum(a):
    return a[..., 0] * 0.2126 + a[..., 1] * 0.7152 + a[..., 2] * 0.0722


def project(p):
    x, y = B["project"](p)
    return x * SCALE, y * SCALE


def box_of(points, pad):
    xs, ys = zip(*points)
    x0, y0 = max(0, int(math.floor(min(xs) - pad))), max(0, int(math.floor(min(ys) - pad)))
    x1, y1 = min(W, int(math.ceil(max(xs) + pad))), min(H, int(math.ceil(max(ys) + pad)))
    return [x0, y0, x1 - x0, y1 - y0]


def dilate(m, radius):
    out = m.copy()
    for axis in (0, 1):
        src_, out = out, out.copy()
        for d in range(1, radius + 1):
            if axis == 0:
                out[d:] |= src_[:-d]
                out[:-d] |= src_[d:]
            else:
                out[:, d:] |= src_[:, :-d]
                out[:, :-d] |= src_[:, d:]
    return out


def fill_holes(m):
    h, w = m.shape
    outside = np.zeros_like(m)
    stack = [(y, x) for y in range(h) for x in (0, w - 1)] + [(y, x) for x in range(w) for y in (0, h - 1)]
    while stack:
        y, x = stack.pop()
        if 0 <= y < h and 0 <= x < w and not m[y, x] and not outside[y, x]:
            outside[y, x] = True
            stack += [(y + 1, x), (y - 1, x), (y, x + 1), (y, x - 1)]
    return ~outside


SHADOW_FADE = (0.01, 0.04)


def box_blur(a, k):
    c = np.cumsum(np.cumsum(np.pad(a, ((k + 1, k), (k + 1, k)), mode="edge"), 0), 1)
    n = 2 * k + 1
    return (c[n:, n:] - c[:-n, n:] - c[n:, :-n] + c[:-n, :-n]) / (n * n)


def feather(h, w, k):
    fy = np.clip(np.minimum(np.arange(h), np.arange(h)[::-1]) / k, 0, 1)
    fx = np.clip(np.minimum(np.arange(w), np.arange(w)[::-1]) / k, 0, 1)
    return np.outer(fy, fx)


def hit_mask(alpha):
    m = dilate(alpha > 25, max(1, round(6 * SCALE)))
    h, w = m.shape
    h4, w4 = -(-h // 4), -(-w // 4)
    padded = np.zeros((h4 * 4, w4 * 4), dtype=bool)
    padded[:h, :w] = m
    return fill_holes(padded.reshape(h4, 4, w4, 4).any(axis=(1, 3)))


# ----------------------------------------------------------------------------- placing an item in a spot
def spot_pose(spot):
    s = SPOT[spot]
    return tuple(s["pos"]), radians(s.get("yaw", 0))


def place_item(spot, item_id):
    """Builds the item at the spot; returns its geometry objects."""
    before = set(bpy.data.objects)
    if item_id == "cue":
        objs = B["OBJS"]["fg"][spot]
        for o in objs:
            o.hide_render = False
        return objs, []
    (x, y, z), yaw = spot_pose(spot)
    with group("%s_%s" % (spot, item_id), (x, y, z), (0, 0, yaw)):
        builder(item_id)()
    bpy.context.view_layer.update()
    new = [o for o in bpy.data.objects if o not in before]
    return [o for o in new if o.type in ("MESH", "CURVE")], new


def purge():
    """Drop what a removed item left behind (glTF textures, materials, meshes), so a long run does not grow."""
    try:
        bpy.data.orphans_purge(do_local_ids=True, do_linked_ids=True, do_recursive=True)
    except TypeError:
        bpy.ops.outliner.orphans_purge(do_recursive=True)


def remove_item(spot, item_id, made):
    if item_id == "cue":
        for o in made[0]:
            o.hide_render = True
            o.visible_camera = o.visible_glossy = o.visible_transmission = True
        return
    for o in made[1]:
        bpy.data.objects.remove(o, do_unlink=True)
    purge()


def world_bounds(geom):
    pts = [o.matrix_world @ Vector(c) for o in geom for c in o.bound_box]
    lo = Vector((min(p.x for p in pts), min(p.y for p in pts), min(p.z for p in pts)))
    hi = Vector((max(p.x for p in pts), max(p.y for p in pts), max(p.z for p in pts)))
    return lo, hi


def fits(spot, lo, hi):
    """Build check (plan 2.7): the item stands inside its spot's footprint (2 cm tolerance)."""
    if spot in CUES:
        return True, None
    s = SPOT[spot]
    x, y, z = s["pos"]
    w, d, h = s["fp"]
    over = dict(left=round((x - w / 2) - lo.x, 3), right=round(hi.x - (x + w / 2), 3), front=round((y - d / 2) - lo.y, 3),
                back=round(hi.y - (y + d / 2), 3), top=round(hi.z - (z + h), 3))
    worst = max(over.values())
    return worst <= 0.02, {k: v for k, v in over.items() if v > 0.02}


# ----------------------------------------------------------------------------- jobs
PLATE = None


def plate_pixels():
    global PLATE
    if PLATE is None:
        p16 = os.path.join(OUT, "plate16.png")
        PLATE = load(p16, remove=False)[..., :3]
    return PLATE


def job_plate():
    p16 = os.path.join(OUT, "plate16.png")
    if os.path.exists(p16):
        im = bpy.data.images.load(p16)
        size = tuple(im.size)
        bpy.data.images.remove(im)
        if size == (W, H):
            print("PLATE exists at %dx%d: kept" % size)
            return
    p16 = render(os.path.join(OUT, "plate16.png"), mode="RGB", depth="16", label="plate")
    res = bpy.data.images["Render Result"]
    s = r.image_settings
    s.file_format, s.quality, s.color_depth = "JPEG", 90, "8"
    res.save_render(os.path.join(OUT, "plate.jpg"))
    global PLATE
    PLATE = None
    pngio.write(os.path.join(OUT, "plate.png"), u8(plate_pixels()))


def layer_path(spot, item_id):
    folder = os.path.join(OUT, "layers", spot)
    os.makedirs(folder, exist_ok=True)
    return os.path.join(folder, item_id)


def near_floor(bx, lo, hi, z, reach, front, keep):
    """1 where a pixel's ray meets the floor within the item's reach (or lies in the item's own box), else 0: keeps
    a layer's darkening to the floor around the item, never on far walls, lamps or glass the item happens to change."""
    rot, cam, f = np.array(B["CAM_ROT"]), np.array(B["CAM_POS"]), B["FOCAL"] * SCALE
    x0, y0, w, h = bx
    px, py = np.meshgrid(np.arange(x0, x0 + w) + 0.5, np.arange(y0, y0 + h) + 0.5)
    d = np.stack([(px - W / 2) / f, -(py - H / 2) / f, -np.ones_like(px)], -1) @ rot.T
    t = np.where(d[..., 2] < -1e-6, (z - cam[2]) / np.minimum(d[..., 2], -1e-6), np.inf)
    fx, fy = cam[0] + t * d[..., 0], cam[1] + t * d[..., 1]
    ok = (fx > lo.x - reach) & (fx < hi.x + reach) & (fy > lo.y - front) & (fy < hi.y + reach)
    kx, ky, kw, kh = keep
    ok |= (px >= kx) & (px < kx + kw) & (py >= ky) & (py < ky + kh)
    return ok.astype(np.float32)


def job_layer(spot, item_id):
    """Beauty: the item alone, the room a holdout (fixed foreground cuts it). Shadow: the same crop of the room
    rendered with the item present but unseen by the camera, divided by the crop without it (same seed, so the noise
    cancels), on display values; it holds the item's shadow and its floor reflection; rolled off and trimmed to where
    it darkens. Hit mask from the beauty's alpha, dilated, at quarter scale."""
    layer_started = time.time()
    plate = plate_pixels()
    made = place_item(spot, item_id)
    geom = made[0]
    lo, hi = world_bounds(geom)
    ok_fit, over = fits(spot, lo, hi)
    corners = [(x, y, z) for x in (lo.x, hi.x) for y in (lo.y, hi.y) for z in (lo.z, hi.z)]
    beauty_box = box_of([project(c) for c in corners], 10 * SCALE)
    floor_z = CUES[spot]["pos"][2] if spot in CUES else SPOT[spot]["pos"][2]
    # Soft light: shadow and blurred floor reflection stay within ~0.6 x the item's height, except toward the camera,
    # where the lights at the back of the room (pendants, wall wash) throw longer, fainter shadows.
    reach = max(0.45, 0.6 * (hi.z - floor_z))
    front = max(0.6, 1.3 * (hi.z - floor_z))
    around = [(x, y, z) for x in (lo.x - reach, hi.x + reach) for y in (lo.y - front, hi.y + reach) for z in (floor_z, hi.z + reach)]
    search_box = box_of([project(c) for c in around], 4 * SCALE)
    base = layer_path(spot, item_id)

    for o in room_parts:
        o.is_holdout = o not in geom
    beauty = load(render(os.path.join(TMP, "beauty.png"), beauty_box, transparent=True, mode="RGBA", label="%s %s beauty" % (spot, item_id)))
    for o in room_parts:
        o.is_holdout = False
    b8 = u8(beauty)
    pngio.write(base + ".png", b8)
    pngio.write(base + ".hit.png", hit_mask(b8[..., 3]).astype(np.uint8) * 255)

    # Floor reflections: the item stays visible to glossy rays, so its (blurred, mostly darkening) reflection in the
    # satin floor lands in the shadow layer with its shadow. Reflections in the far glass fall outside the search box
    # (the proof's "window reflection in the shadow layer"). Brightening (a pale item's reflection) is not kept by a
    # multiply layer: it is measured as lostBrightening.
    for o in geom:
        o.visible_camera = False
        o.visible_transmission = False
    for attempt in range(3):          # grow the search box while the shadow still reaches its edge
        x, y, w, h = search_box
        lit = load(render(os.path.join(TMP, "lit.png"), search_box, mode="RGB", depth="16", label="%s %s shadow" % (spot, item_id)))[..., :3]
        for o in geom:
            o.hide_render = True
        bare = load(render(os.path.join(TMP, "bare.png"), search_box, mode="RGB", depth="16", label="%s %s bare" % (spot, item_id)))[..., :3]
        for o in geom:
            o.hide_render = False
        dark = 1.0 - lum(lit) / np.maximum(lum(bare), 1e-4)
        lost = float(np.percentile(np.clip(-dark, 0, 1), 99.9))
        dark = np.clip(dark, 0.0, 1.0) * near_floor(search_box, lo, hi, floor_z, reach, front, beauty_box)
        edge = float(np.percentile(np.concatenate([dark[0], dark[-1], dark[:, 0], dark[:, -1]]), 99))   # shadow cut by the search box
        if edge <= SHADOW_FADE[0] * 2 or attempt == 2:
            break
        reach, front = reach * 1.6, front * 1.6
        around = [(x_, y_, z_) for x_ in (lo.x - reach, hi.x + reach) for y_ in (lo.y - front, hi.y + reach) for z_ in (floor_z, hi.z + reach)]
        search_box = box_of([project(c) for c in around], 4 * SCALE)
    # Roll the faint tail off smoothly (by a blurred copy: 1% and under is dropped, 4% and over kept whole), so no
    # step shows where the layer ends; then trim the box to what is left (the proof's oversized shadow boxes).
    k = max(3, round(12 * SCALE))
    t = np.clip((box_blur(dark, k) - SHADOW_FADE[0]) / (SHADOW_FADE[1] - SHADOW_FADE[0]), 0.0, 1.0)
    dark = dark * t * t * (3 - 2 * t) * feather(h, w, 2)
    ys, xs = np.nonzero(dark >= 0.5 / 255)
    if len(xs):
        tx0, ty0 = max(0, xs.min() - 1), max(0, ys.min() - 1)
        tx1, ty1 = min(w, xs.max() + 2), min(h, ys.max() + 2)
    else:
        tx0 = ty0 = 0
        tx1, ty1 = 1, 1
    shadow = dark[ty0:ty1, tx0:tx1]
    shadow_box = [x + int(tx0), y + int(ty0), int(tx1 - tx0), int(ty1 - ty0)]
    pngio.write(base + ".shadow.png", u8(shadow))
    remove_item(spot, item_id, made)
    info = dict(box=beauty_box, shadowBox=shadow_box, searchBox=search_box, hitScale=4, fits=ok_fit, over=over,
                shadowAtSearchEdge=round(edge, 3), searchTries=attempt + 1, lostBrightening=round(lost, 3),
                bytes={k: os.path.getsize(base + e) for k, e in (("beauty", ".png"), ("shadow", ".shadow.png"), ("hit", ".hit.png"))})
    therm, pressure = machine_state()
    info["seconds"] = round(time.time() - layer_started, 1)
    info["machine"] = dict(thermal=therm, memoryPressure=pressure, rssMB=round(resource.getrusage(resource.RUSAGE_SELF).ru_maxrss / 1048576))
    LAYERS.setdefault(spot, {})[item_id] = info
    write_index()                     # after every layer: a restart skips what is done
    if pressure >= 4:
        raise SystemExit("STOPPED: memory pressure is critical; the run can be restarted and skips finished layers")
    print("LAYER %-10s %-22s fits %s %s  shadow %s of search %s" % (spot, item_id, ok_fit, over or "", shadow_box[2:], search_box[2:]))
    return info


BANDS = {
    # drums, guitar, bass, singer by the order of preference (bass takes Front right first)
    "four": {"d1.kit": "drums_blue", "s3.standA": "strat", "s3.amp": "toneking_cream", "cue.s3": "cue",
             "s4.standA": "pjbass", "s4.amp": "darkglass_8x10_b7k", "cue.s4": "cue", "v1.mic": "mic", "cue.v": "cue", "cue.d1": "cue"},
    # twelve players: every place but the second kit and the booth (one drummer, two keys, six guitars and basses, three singers)
    "twelve": {"d1.kit": "drums_black", "cue.d1": "cue", "k1.keys": "keys", "cue.k1": "cue", "k2.keys": "keys", "cue.k2": "cue",
               "s1.standA": "lespaul", "s1.amp": "nolly_crunch_crunch", "cue.s1": "cue", "s2.standA": "es335", "s2.amp": "nolly_clean_clean", "cue.s2": "cue",
               "s3.standA": "strat", "s3.amp": "toneking_cream", "cue.s3": "cue", "s4.standA": "pjbass", "s4.amp": "darkglass_8x10_b7k", "cue.s4": "cue",
               "s5.standA": "acoustic", "cue.s5": "cue", "s6.standA": "pbass", "s6.amp": "darkglass_2x10_vdu", "cue.s6": "cue",
               "v1.mic": "mic", "v2.mic": "mic", "v3.mic": "mic", "cue.v": "cue"},
}


def house_for(band):
    """The house items shown with a band: every kit, keys and amp spot the band does not fill (P4)."""
    out = {}
    for s in SPOTS:
        if s["id"] in band:
            continue
        h = [i for i in items_for(s["id"]) if ITEM[i].get("house")]
        if h:
            out[s["id"]] = h[0]
    return out


def job_house():
    for s in SPOTS:
        for i in items_for(s["id"]):
            if ITEM[i].get("house"):
                job_layer(s["id"], i)


def job_band(name):
    for spot, item in list(BANDS[name].items()) + list(house_for(BANDS[name]).items()):
        if not done(spot, item):
            job_layer(spot, item)


def order_of(spot):
    if spot in CUES:
        p = CUES[spot]["pos"]
    else:
        p = SPOT[spot]["pos"]
    return (Vector(p) - B["CAM_POS"]).dot(B["FORWARD"])


def composite(band):
    """Plate, then every shadow, then every beauty far to near (plan 2.5), as the app will draw it."""
    img = plate_pixels().copy()
    shown = dict(band)
    shown.update(house_for(band))
    for spot, item in shown.items():
        info = LAYERS[spot][item]
        x, y, w, h = info["shadowBox"]
        sh = pngio.read(layer_path(spot, item) + ".shadow.png").astype(np.float32) / 255
        if sh.ndim == 3:
            sh = sh[..., 0]
        img[y:y + h, x:x + w] *= (1 - sh)[..., None]
    for spot, item in sorted(shown.items(), key=lambda kv: -order_of(kv[0])):   # far (large depth) first
        info = LAYERS[spot][item]
        x, y, w, h = info["box"]
        be = pngio.read(layer_path(spot, item) + ".png").astype(np.float32) / 255
        a = be[..., 3:4]
        img[y:y + h, x:x + w] = be[..., :3] * a + img[y:y + h, x:x + w] * (1 - a)
    return img


def job_truth(name):
    band = dict(BANDS[name])
    band.update(house_for(BANDS[name]))
    made = [(s, i, place_item(s, i)) for s, i in band.items()]
    truth = load(render(os.path.join(TMP, "truth.png"), mode="RGB", depth="16", label="truth " + name))[..., :3]
    for s, i, m in made:
        remove_item(s, i, m)
    comp = composite(BANDS[name])
    pngio.write(os.path.join(OUT, "truth", name + ".png"), u8(truth))
    pngio.write(os.path.join(OUT, "truth", name + ".composite.png"), u8(comp))
    diff = np.abs(u8(truth).astype(int) - u8(comp).astype(int)).max(axis=2)
    sx, sy, sw, sh_ = [round(v * SCALE) for v in SAFE]
    d = diff[sy:sy + sh_, sx:sx + sw]
    stats = dict(mean=round(float(d.mean()), 2), p99=float(np.percentile(d, 99)), max=int(d.max()), over8=round(float((d > 8).mean() * 100), 2))
    vis = np.clip(diff * 4, 0, 255).astype(np.uint8)
    pngio.write(os.path.join(OUT, "truth", name + ".diff.png"), vis)
    TRUTH[name] = stats
    print("TRUTH %s: composite vs truth in the safe frame (0-255): %s" % (name, stats))


def done(spot, item):
    return item in LAYERS.get(spot, {}) and all(os.path.exists(layer_path(spot, item) + e) for e in (".png", ".shadow.png", ".hit.png"))


def job_catalogue():
    todo = [(s["id"], i) for s in SPOTS for i in items_for(s["id"])] + [(c, "cue") for c in CUES]
    left = [t for t in todo if not done(*t)]
    print("CATALOGUE %d layers, %d done, %d to render" % (len(todo), len(todo) - len(left), len(left)), flush=True)
    t0 = time.time()
    for n, (sp, it) in enumerate(left):
        job_layer(sp, it)
        el = time.time() - t0
        therm, pressure = machine_state()
        print("PROGRESS %d/%d %s %s  %.0f min so far, about %.0f min left; %s; memory pressure %d; RSS %.0f MB" % (
            n + 1, len(left), sp, it, el / 60, el / (n + 1) * (len(left) - n - 1) / 60, therm, pressure,
            resource.getrusage(resource.RUSAGE_SELF).ru_maxrss / 1048576), flush=True)


FLOOR_SOFT = 0.20      # metres over which a place's floor patch fades out beyond its spots' footprints


def job_floor():
    """The floor patch per place (plan 3.3, Design/03-stage.md P4): the floor under the place's spots, in the room's
    perspective, as one grey channel (255 inside, fading out over FLOOR_SOFT). Geometry only, no render: each pixel's
    ray meets the floor (the riser top for spots on it). The app draws it under the gear, with a 1 pt edge."""
    rot = np.array(B["CAM_ROT"])
    cam = np.array(B["CAM_POS"])
    f = B["FOCAL"] * SCALE
    os.makedirs(os.path.join(OUT, "floor"), exist_ok=True)
    for st in R["stations"]:
        rects = [(sp["pos"], R["kinds"][sp["kind"]]["footprint"] if "footprint" not in sp else sp["footprint"]) for sp in st["spots"]]
        pts = []
        for (x, y, z), (w, d, _) in rects:
            for dx in (-1, 1):
                for dy in (-1, 1):
                    pts.append(project((x + dx * (w / 2 + FLOOR_SOFT), y + dy * (d / 2 + FLOOR_SOFT), z)))
        bx = box_of(pts, 2)
        x0, y0, w_, h_ = bx
        px, py = np.meshgrid(np.arange(x0, x0 + w_) + 0.5, np.arange(y0, y0 + h_) + 0.5)
        dirs = np.stack([(px - W / 2) / f, -(py - H / 2) / f, -np.ones_like(px)], -1) @ rot.T
        val = np.zeros(px.shape)
        for (x, y, z), (w, d, _) in rects:
            t = (z - cam[2]) / dirs[..., 2]
            fx, fy = cam[0] + t * dirs[..., 0], cam[1] + t * dirs[..., 1]
            ex = np.maximum(np.abs(fx - x) - w / 2, 0)
            ey = np.maximum(np.abs(fy - y) - d / 2, 0)
            u = np.clip(1 - np.hypot(ex, ey) / FLOOR_SOFT, 0, 1)
            val = np.maximum(val, u * u * (3 - 2 * u))
        pngio.write(os.path.join(OUT, "floor", st["id"] + ".png"), u8(val))
        FLOOR[st["id"]] = dict(png="floor/%s.png" % st["id"], box=bx)
        print("FLOOR %-3s box %s" % (st["id"], bx))


def resize(img, w, h):
    im = bpy.data.images.new("rs", img.shape[1], img.shape[0], float_buffer=True)
    im.colorspace_settings.name = "Non-Color"
    im.pixels.foreach_set(np.dstack([img, np.ones(img.shape[:2])])[::-1].astype(np.float32).ravel())
    im.scale(w, h)
    a = np.empty(w * h * 4, dtype=np.float32)
    im.pixels.foreach_get(a)
    bpy.data.images.remove(im)
    return a.reshape(h, w, 4)[::-1, :, :3]


def job_sheet(name):
    """The band composited from plate + layers, cut at the app's window shapes by the crop rule (plan 3.5) at the
    room area's size in points (window minus chrome; minus Player settings where given)."""
    img = composite(BANDS[name])
    os.makedirs(os.path.join(OUT, "sheet"), exist_ok=True)
    for label, ww, wh, side in B["WINDOWS"] + [("1440x900_16x10", 1440, 900, 0), ("1920x1200_16x10", 1920, 1200, 0)]:
        aw, ah = ww - side, wh - B["CHROME"]
        x0, y0, cw, ch = [v * SCALE for v in B["crop_box"](aw / ah)]
        xa, ya = max(0, int(round(x0))), max(0, int(round(y0)))
        cut = img[ya:ya + int(round(ch)), xa:xa + int(round(cw))]
        pngio.write(os.path.join(OUT, "sheet", "%s.%s.png" % (name, label)), u8(resize(cut, aw, ah)))
        print("SHEET %s %s: room area %dx%d pt from master crop %s" % (name, label, aw, ah, [round(v / SCALE) for v in (x0, y0, cw, ch)]))


def job_checks():
    B["job_checks"](mode="shape")


# ----------------------------------------------------------------------------- the index (plan 2.5) and credits
STAGE_JSON = os.path.join(OUT, "stage.json")
old = json.load(open(STAGE_JSON)) if os.path.exists(STAGE_JSON) else {}
LAYERS = old.get("layers", {})
FLOOR = {s_["id"]: s_["floor"] for s_ in old.get("stations", []) if s_.get("floor")}
TRUTH = old.get("truth", {})
OLD_PAUSES = old.get("pauses", [])


def write_index():
    tags = {}
    cj = os.path.join(OUT, "checks", "checks_shape.json")
    if os.path.exists(cj):
        tags = json.load(open(cj)).get("tags") or {}
    s = SCALE
    stations = []
    for st in R["stations"]:
        t = tags.get(st["id"], {})
        stations.append(dict(id=st["id"], kind=st["kind"], name=st.get("name", st["id"]),
                             tagAnchor=[round(v * s) for v in t.get("anchor", [0, 0])], tagFloats=t.get("floating", False),
                             tagWidth=t.get("tagWidthPt"), cue=cue_of(st["id"]), floor=FLOOR.get(st["id"])))
    spots = []
    for sp in SPOTS:
        ax, ay = project(sp["pos"])
        spots.append(dict(id=sp["id"], station=sp["station"], kind=sp["kind"], anchor=[round(ax, 1), round(ay, 1)],
                          house=next((i for i in items_for(sp["id"]) if ITEM[i].get("house")), None)))
    by_depth = sorted([sp["id"] for sp in SPOTS] + list(CUES), key=lambda k: -order_of(k))   # far first: drawn first
    order = {k: (i + 1) * 10 for i, k in enumerate(by_depth)}
    for sp in spots:
        sp["order"] = order[sp["id"]]
    index = dict(room=R["id"], roomVersion=R["version"], blender=bpy.app.version_string, master=[round(MW * s), round(MH * s)],
                 safe=[round(v * s) for v in SAFE], scale=s, samples=SAMPLES, prefer=R["prefer"], stations=stations, spots=spots,
                 cues={k: dict(order=order[k], anchor=[round(v, 1) for v in project(CUES[k]["pos"])]) for k in CUES}, layers=LAYERS, truth=TRUTH,
                 plate={"png": "plate.png", "jpeg": "plate.jpg"}, pauses=OLD_PAUSES + PAUSES)
    json.dump(index, open(STAGE_JSON, "w"), indent=1)
    # credits.json (Design/03-stage.md P10): one row per CC-BY work the catalogue offers, grouped as the window shows them
    offered = {i["source"] for i in ITEMS["items"]}
    credits = {"note": "Written by art/stage_catalogue.py from art/items.json. Read by the Credits window (Design/03-stage.md P10).",
               "instruments": [], "room": []}
    for key, src_ in ITEMS["sources"].items():
        if key not in offered or src_["licence"] != "CC-BY-4.0":
            continue
        credits[src_.get("group", "room")].append(dict(what=src_["what"], title=src_["title"], author=src_["author"], licence="CC BY 4.0",
                                                       licenceUrl="https://creativecommons.org/licenses/by/4.0/", changed=src_.get("changed"), source=src_["url"]))
    json.dump(credits, open(os.path.join(OUT, "credits.json"), "w"), indent=1, ensure_ascii=False)


started = time.time()
try:
    for j in JOBS:
        if j == "checks":
            job_checks()
        elif j == "plate":
            job_plate()
        elif j.startswith("layer:"):
            for pair in j[6:].split(","):
                sp, it = pair.split("=")
                job_layer(sp, it)
        elif j.startswith("sheet:"):
            job_sheet(j[6:])
        elif j == "floor":
            job_floor()
        elif j == "house":
            job_house()
        elif j.startswith("band:"):
            job_band(j[5:])
        elif j.startswith("truth:"):
            job_truth(j[6:])
        elif j == "catalogue":
            job_catalogue()
        elif j == "bordertest":      # where Blender puts a border crop, against the full plate
            full = plate_pixels()
            for bx in ([397, 472, 169, 93], [829, 389, 204, 213], [101, 37, 333, 151], [640, 300, 77, 55]):
                c = load(render(os.path.join(TMP, "bt.png"), bx, mode="RGB", depth="16", label="bordertest"))[..., :3]
                best = None
                for dy in range(-2, 3):
                    for dx in range(-2, 3):
                        x, y = bx[0] + dx, bx[1] + dy
                        ref = full[y:y + c.shape[0], x:x + c.shape[1]]
                        if ref.shape == c.shape:
                            e = float(np.abs(ref - c).mean())
                            best = min(best or (9, 0, 0), (e, dx, dy))
                print("BORDER asked %s got %dx%d, best offset dx %d dy %d err %.4f" % (bx, c.shape[1], c.shape[0], best[1], best[2], best[0]))
        elif j == "index":
            pass
finally:
    write_index()
    tj = os.path.join(OUT, "times.json")
    prev = json.load(open(tj)) if os.path.exists(tj) else []
    json.dump(prev + TIMES, open(tj, "w"), indent=1)
    if os.path.isdir(TMP) and not os.listdir(TMP):
        os.rmdir(TMP)
print("DONE in %.1f s, peak RSS %.0f MB" % (time.time() - started, resource.getrusage(resource.RUSAGE_SELF).ru_maxrss / 1048576))

"""The photoreal Stage's proof step (docs/stage-photoreal-plan.md, section 5): gear rendered in place.

    /Applications/Blender.app/Contents/MacOS/Blender -b -P art/render_stage.py -- <out dir> [samples] [scale] [GPU|CPU] [beauty]

Uses today's room, camera and models (art/render.py's builders; nothing downloaded) and two proof spots,
each a Stratocaster on its stand with the cream Tone King about a metre behind it. Writes to <out dir>:

    plate.png / plate.jpg / plate_libpng.png       the empty room (today's camera, 5120 x 2560 at scale 1)
    layers/<spot>/<item>.png                       beauty: the item alone, exact straight alpha, cropped to its box
    layers/<spot>/<item>.shadow.png                one channel, darkening by the ratio method (display values)
    layers/<spot>/<item>.shadow_catcher.png        one channel, darkening from Cycles' shadow catcher
    layers/<spot>/<item>.hit.png                   one channel, quarter scale: alpha grown 6 px, holes filled
    truth/<spot>.png, truth/<spot>.empty.png       the spot's box with both items really in the room, and without
    stage.json, times.json

Then art/stage_composite.py composites the layers and compares them with the truth renders.
Everything that imports bpy stays in art/ (a build tool; never compiled into or shipped with the app).
Renders refuse to start while the band's installed app is running.
"""
import bpy, sys, os, time, json, math, subprocess, resource
import numpy as np
from mathutils import Vector
from bpy_extras.object_utils import world_to_camera_view

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import pngio

argv = sys.argv[sys.argv.index("--") + 1:]
OUT = os.path.abspath(argv[0])
SAMPLES = int(argv[1]) if len(argv) > 1 else 128
SCALE = float(argv[2]) if len(argv) > 2 else 1.0
DEVICE = argv[3] if len(argv) > 3 else "GPU"
BEAUTY_ONLY = len(argv) > 4 and argv[4] == "beauty"     # re-render only the beauties and hit masks into an existing proof

# ----------------------------------------------------------------------------- today's room, from art/render.py
RENDER_PY = os.path.join(HERE, "render.py")
source = open(RENDER_PY).read().split("# ----------------------------------------------------------------------------- render setup")[0]
saved_argv = sys.argv
sys.argv = [sys.argv[0], "--", "room", "unused"]     # (render.py reads its own arguments at the top)
R = {"__file__": RENDER_PY, "__name__": "render_defs"}
exec(compile(source, RENDER_PY, "exec"), R)
sys.argv = saved_argv

scene = R["scene"]
R["build_room"]()
room_parts = [o for o in bpy.data.objects if o.type in ("MESH", "CURVE")]
R["build_lights"](False)    # the plate's lights: every layer is lit exactly as the plate is

# ----------------------------------------------------------------------------- the two proof spots
# Proof positions only, not the room brief's. A: on the left rug (the shadow falls on its pattern).
# B: bare floor at the back right, near the wall (another angle to the camera, other light).
SPOTS = {"A": (-3.25, -1.7), "B": (3.7, 3.3)}
ITEMS = {"strat": lambda: R["guitar_on_stand"]("strat"), "toneking_cream": lambda: R["tone_king"]("cream")}
CAM_POS, CAM_AIM, CAM_LENS = R["CAM_POS"], R["CAM_AIM"], R["CAM_LENS"]

placed = {}   # spot id ("A.stand") -> dict(item, objects, floor, yaw)


def build(spot_id, item, floor, yaw):
    before = set(bpy.data.objects)
    with R["group"](spot_id + "_" + item, (floor[0], floor[1], 0.0), (0.0, 0.0, yaw)):
        ITEMS[item]()
    objects = [o for o in bpy.data.objects if o not in before]
    placed[spot_id] = dict(item=item, objects=objects, floor=floor, yaw=yaw)


for name, (x, y) in SPOTS.items():
    yaw = math.atan2(CAM_POS.x - x, y - CAM_POS.y)        # turned to face the camera
    facing = Vector((math.sin(yaw), -math.cos(yaw), 0.0))
    build(name + ".stand", "strat", (x, y), yaw)
    behind = Vector((x, y, 0.0)) - facing * 1.0               # the amp about a metre behind the stand
    build(name + ".amp", "toneking_cream", (behind.x, behind.y), yaw)

# ----------------------------------------------------------------------------- camera and render settings
cam_data = bpy.data.cameras.new("cam")
cam = bpy.data.objects.new("cam", cam_data)
scene.collection.objects.link(cam)
scene.camera = cam
cam_data.clip_end = 200
cam.location = CAM_POS
cam.rotation_euler = (CAM_AIM - CAM_POS).to_track_quat("-Z", "Y").to_euler()
cam_data.lens, cam_data.sensor_width = CAM_LENS, 36.0

W, H = round(5120 * SCALE), round(2560 * SCALE)
r = scene.render
r.engine = "CYCLES"
r.resolution_x, r.resolution_y, r.resolution_percentage = W, H, 100
scene.cycles.use_denoising = True
scene.cycles.denoiser = "OPENIMAGEDENOISE"
scene.cycles.max_bounces = 6
scene.cycles.caustics_reflective = scene.cycles.caustics_refractive = False
scene.cycles.seed = 0
scene.view_settings.view_transform = "Filmic"
scene.view_settings.look = "Medium High Contrast"
scene.view_settings.exposure = 0.0
world = bpy.data.worlds.new("world")
world.use_nodes = True
world.node_tree.nodes["Background"].inputs["Color"].default_value = (0.01, 0.011, 0.014, 1)
scene.world = world

if DEVICE == "GPU":
    prefs = bpy.context.preferences.addons["cycles"].preferences
    prefs.compute_device_type = "METAL"
    prefs.get_devices()
    for dev in prefs.devices:
        dev.use = dev.type == "METAL"
    scene.cycles.device = "GPU"

bpy.context.view_layer.update()


# ----------------------------------------------------------------------------- helpers
def band_app_running():
    """The band's installed app: any Live Room that is not a test copy from build-drums."""
    lines = subprocess.run(["ps", "-axo", "comm"], capture_output=True, text=True).stdout.splitlines()
    return [l for l in lines if l.strip().endswith("/Contents/MacOS/Live Room") and "/build-drums/" not in l]


TIMES = []


def render(path, box=None, transparent=False, mode="RGB", depth="8", samples=None, label=""):
    running = band_app_running()
    if running:
        print("STOPPED: the band's app is running (%s). Rendering paused." % running[0])
        raise SystemExit("STOPPED: the band's app is running (%s). Rendering paused." % running[0])
    r.film_transparent = transparent
    if box is None:
        r.use_border = False
    else:
        x, y, w, h = box
        r.use_border = r.use_crop_to_border = True
        r.border_min_x, r.border_max_x = x / W, (x + w) / W
        r.border_min_y, r.border_max_y = 1 - (y + h) / H, 1 - y / H
    s = r.image_settings
    s.file_format, s.color_mode, s.color_depth, s.compression = "PNG", mode, depth, 15
    scene.cycles.samples = samples or SAMPLES
    t = time.time()
    bpy.ops.render.render()
    seconds = time.time() - t
    bpy.data.images["Render Result"].save_render(path)
    TIMES.append(dict(label=label, seconds=round(seconds, 2), box=box, pixels=(box[2] * box[3]) if box else W * H))
    print("RENDERED %-36s %7.2f s  %s" % (label, seconds, box))
    return path


def load(path, remove=True):
    """Pixels as stored in the file (no colour conversion), float 0..1, top row first."""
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
    v = world_to_camera_view(scene, cam, Vector(p))
    return v.x * W, (1.0 - v.y) * H


def box_of(points, pad):
    xs, ys = zip(*points)
    x0, y0 = max(0, int(math.floor(min(xs) - pad))), max(0, int(math.floor(min(ys) - pad)))
    x1, y1 = min(W, int(math.ceil(max(xs) + pad))), min(H, int(math.ceil(max(ys) + pad)))
    return [x0, y0, x1 - x0, y1 - y0]


def union(a, b):
    x0, y0 = min(a[0], b[0]), min(a[1], b[1])
    x1, y1 = max(a[0] + a[2], b[0] + b[2]), max(a[1] + a[3], b[1] + b[3])
    return [x0, y0, x1 - x0, y1 - y0]


def geometry(spot_id):
    return [o for o in placed[spot_id]["objects"] if o.type in ("MESH", "CURVE")]


def boxes(spot_id):
    corners = [o.matrix_world @ Vector(c) for o in geometry(spot_id) for c in o.bound_box]
    beauty = box_of([project(c) for c in corners], 12 * SCALE)
    lo = Vector((min(c.x for c in corners) - 0.5, min(c.y for c in corners) - 0.5, 0.0))
    hi = Vector((max(c.x for c in corners) + 0.5, max(c.y for c in corners) + 0.5, max(c.z for c in corners)))
    around = [(x, y, z) for x in (lo.x, hi.x) for y in (lo.y, hi.y) for z in (0.0, hi.z)]
    return beauty, union(beauty, box_of([project(c) for c in around], 4 * SCALE))


def show_only(spot_ids):
    for sid, p in placed.items():
        for o in p["objects"]:
            o.hide_render = sid not in spot_ids


def dilate(m, radius):
    out = m.copy()
    for axis in (0, 1):
        src, out = out, out.copy()
        for d in range(1, radius + 1):
            if axis == 0:
                out[d:] |= src[:-d]
                out[:-d] |= src[d:]
            else:
                out[:, d:] |= src[:, :-d]
                out[:, :-d] |= src[:, d:]
    return out


def fill_holes(m):
    """Everything not reachable from the border through empty cells becomes solid."""
    h, w = m.shape
    outside = np.zeros_like(m)
    stack = [(y, x) for y in range(h) for x in (0, w - 1)] + [(y, x) for x in range(w) for y in (0, h - 1)]
    while stack:
        y, x = stack.pop()
        if 0 <= y < h and 0 <= x < w and not m[y, x] and not outside[y, x]:
            outside[y, x] = True
            stack += [(y + 1, x), (y - 1, x), (y, x + 1), (y, x - 1)]
    return ~outside


def hit_mask(alpha):
    m = dilate(alpha > 25, round(6 * SCALE))
    h, w = m.shape
    h4, w4 = -(-h // 4), -(-w // 4)
    padded = np.zeros((h4 * 4, w4 * 4), dtype=bool)
    padded[:h, :w] = m
    quarter = padded.reshape(h4, 4, w4, 4).any(axis=(1, 3))
    return fill_holes(quarter)


def size(path):
    return os.path.getsize(path)


# ----------------------------------------------------------------------------- 1. the plate
for sub in ("layers/A", "layers/B", "truth", "tmp"):
    os.makedirs(os.path.join(OUT, sub), exist_ok=True)
TMP = os.path.join(OUT, "tmp")
started = time.time()

if not BEAUTY_ONLY:
  show_only([])
  render(os.path.join(TMP, "plate16.png"), mode="RGB", depth="16", label="plate")
  result = bpy.data.images["Render Result"]
  s = r.image_settings
  s.color_depth = "8"
  result.save_render(os.path.join(OUT, "plate_libpng.png"))
  s.file_format, s.quality = "JPEG", 90
  result.save_render(os.path.join(OUT, "plate.jpg"))
  plate = load(os.path.join(TMP, "plate16.png"))[..., :3]
  pngio.write(os.path.join(OUT, "plate.png"), u8(plate))
  check = load(os.path.join(OUT, "plate_libpng.png"), remove=False)[..., :3]
  print("PLATE check: 16-bit read vs libpng 8-bit, max difference %.1f / 255" % (np.abs(u8(plate).astype(int) - u8(check).astype(int)).max()))

# ----------------------------------------------------------------------------- 2. every item in every spot
previous = json.load(open(os.path.join(OUT, "stage.json"))) if BEAUTY_ONLY else None
stage = {"room": "proof-today", "blender": bpy.app.version_string, "master": [W, H], "safe": [0, 0, W, H],
         "samples": SAMPLES, "scale": SCALE, "device": DEVICE, "spots": [], "layers": {}}
view = (CAM_AIM - CAM_POS).normalized()

for spot_id, p in placed.items():
    item, floor = p["item"], p["floor"]
    beauty_box, shadow_box = boxes(spot_id)
    folder = os.path.join(OUT, "layers", spot_id.split(".")[0])
    base = os.path.join(folder, spot_id.split(".")[1] + "." + item)
    depth = (Vector((floor[0], floor[1], 0.0)) - CAM_POS).dot(view)
    stage["spots"].append({"id": spot_id, "kind": "stand" if spot_id.endswith("stand") else "amp",
                           "order": int(round((30.0 - depth) * 10)), "anchor": [round(v, 1) for v in project((floor[0], floor[1], 0.0))],
                           "floor": [floor[0], floor[1]], "yaw": round(math.degrees(p["yaw"]), 2)})

    # beauty: the item alone, lit by the whole room, transparent film. The room is a holdout: unseen, but it cuts the
    # item's alpha wherever it is in front (a stand's feet and a cable dip into the rug and the floor boards)
    show_only([spot_id])
    for o in room_parts:
        o.is_holdout = True
    beauty = load(render(os.path.join(TMP, "beauty.png"), beauty_box, transparent=True, mode="RGBA", label=spot_id + " beauty"))
    for o in room_parts:
        o.is_holdout = False
    assert beauty.shape[:2] == (beauty_box[3], beauty_box[2]), (beauty.shape, beauty_box)
    beauty8 = u8(beauty)
    pngio.write(base + ".png", beauty8)

    # hit mask
    hit = hit_mask(beauty8[..., 3])
    pngio.write(base + ".hit.png", hit.astype(np.uint8) * 255)

    if BEAUTY_ONLY:
        stage["layers"].setdefault(spot_id, {})[item] = dict(previous["layers"][spot_id][item], box=beauty_box)
        stage["layers"][spot_id][item]["bytes"].update(beauty=size(base + ".png"), hit=size(base + ".hit.png"))
        continue

    # shadow, ratio method: the room with the item present but hidden from the camera, over the plate
    for o in geometry(spot_id):
        o.visible_camera = False
    x, y, w, h = shadow_box
    lit = load(render(os.path.join(TMP, "lit.png"), shadow_box, mode="RGB", depth="16", label=spot_id + " shadow (ratio)"))[..., :3]
    bare = plate[y:y + h, x:x + w]
    ratio = 1.0 - lum(lit) / np.maximum(lum(bare), 1e-4)
    ratio = np.where(ratio < 0.01, 0.0, np.clip(ratio, 0.0, 1.0))         # under 1%: noise, and brightening (the item's reflection) is lost
    pngio.write(base + ".shadow.png", u8(ratio))

    # shadow, catcher method: every room surface a shadow catcher; its alpha is a linear-light darkening
    for o in room_parts:
        o.is_shadow_catcher = True
    caught = load(render(os.path.join(TMP, "catch.png"), shadow_box, transparent=True, mode="RGBA", depth="16", label=spot_id + " shadow (catcher)"))
    for o in room_parts:
        o.is_shadow_catcher = False
    for o in geometry(spot_id):
        o.visible_camera = True
    linear = np.clip(caught[..., 3], 0.0, 1.0)
    display = 1.0 - (1.0 - linear) ** (1.0 / 2.2)          # approximate: the app darkens display values
    pngio.write(base + ".shadow_catcher.png", u8(np.where(display < 0.01, 0.0, display)))

    edge = np.concatenate([ratio[0], ratio[-1], ratio[:, 0], ratio[:, -1]])
    stage["layers"].setdefault(spot_id, {})[item] = {
        "box": beauty_box, "shadowBox": shadow_box, "hitScale": 4,
        "shadowAtBoxEdge": round(float(edge.max()), 4),
        "bytes": {k: size(base + ext) for k, ext in (("beauty", ".png"), ("shadow", ".shadow.png"), ("shadowCatcher", ".shadow_catcher.png"), ("hit", ".hit.png"))}}

# ----------------------------------------------------------------------------- 3. truth: both items really in the room
for name in ([] if BEAUTY_ONLY else SPOTS):
    ids = [name + ".stand", name + ".amp"]
    box = union(stage["layers"][ids[0]]["strat"]["shadowBox"], stage["layers"][ids[1]]["toneking_cream"]["shadowBox"])
    show_only(ids)
    truth = load(render(os.path.join(TMP, "truth.png"), box, mode="RGB", depth="16", label=name + " truth"))[..., :3]
    pngio.write(os.path.join(OUT, "truth", name + ".png"), u8(truth))
    show_only([])   # the same box with nothing in it: the noise floor between two renders of the same pixels
    empty = load(render(os.path.join(TMP, "empty.png"), box, mode="RGB", depth="16", label=name + " empty (noise floor)"))[..., :3]
    pngio.write(os.path.join(OUT, "truth", name + ".empty.png"), u8(empty))
    stage.setdefault("truth", {})[name] = {"box": box}

if BEAUTY_ONLY:
    stage["truth"], stage["plateBytes"] = previous["truth"], previous["plateBytes"]
else:
    stage["plateBytes"] = {"png": size(os.path.join(OUT, "plate.png")), "libpng": size(os.path.join(OUT, "plate_libpng.png")), "jpeg90": size(os.path.join(OUT, "plate.jpg"))}
json.dump(stage, open(os.path.join(OUT, "stage.json"), "w"), indent=1)
json.dump({"renders": TIMES, "total": round(time.time() - started, 1),
           "peakRSSMB": round(resource.getrusage(resource.RUSAGE_SELF).ru_maxrss / 1048576, 1)},
          open(os.path.join(OUT, "times_beauty.json" if BEAUTY_ONLY else "times.json"), "w"), indent=1)
os.rmdir(TMP) if not os.listdir(TMP) else None
print("DONE in %.1f s, peak RSS %.0f MB" % (time.time() - started, resource.getrusage(resource.RUSAGE_SELF).ru_maxrss / 1048576))

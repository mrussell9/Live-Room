"""Contact sheet of every plugin amp, rebuilt (art/amps.py), each alone on a neutral floor.

    /Applications/Blender.app/Contents/MacOS/Blender -b --factory-startup -P art/amp_sheet.py -- <out dir> <tex dir> [samples] [size] [old] [variant ...]

Writes <out dir>/<variant>.png for every Tone King colour, every Nolly head and cab pair and every Darkglass cab and
pedal pair, each with its plugin's pedalboard on the floor in front (art/pedals.py), and sheet.png (a grid in that order). "old" renders render.py's amps instead, for comparison.
Renders refuse to start while the band's installed app is running. Imports bpy: a build tool, never in the app.
"""
import bpy, sys, os, math, time, json, subprocess
import numpy as np
from mathutils import Vector

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
argv = sys.argv[sys.argv.index("--") + 1:]
OUT, TEX = os.path.abspath(argv[0]), os.path.abspath(argv[1])
SAMPLES = int(argv[2]) if len(argv) > 2 else 64
SIZE = int(argv[3]) if len(argv) > 3 else 640
OLD = "old" in argv[4:]
os.makedirs(OUT, exist_ok=True)

saved = sys.argv
src = open(os.path.join(HERE, "render.py")).read().split("# ----------------------------------------------------------------------------- render setup")[0]
sys.argv = [saved[0], "--", "room", "unused"]
RS = {"__file__": os.path.join(HERE, "render.py"), "__name__": "render_defs"}
exec(compile(src, RS["__file__"], "exec"), RS)
sys.argv = saved
if not OLD:
    import amps, pedals
    amps.install(RS, TEX)
    pedals.install(RS)
    RS["AMP_OWN_CABLE"] = False      # each amp's lead comes from its pedalboard
group = RS["group"]
scene = bpy.context.scene

# the set: a neutral grey floor and backdrop, a soft key, a fill, a rim, a dim grey world
floor_m = RS["pbr"]("sheet_floor", (0.16, 0.16, 0.16), rough=0.55)
bpy.ops.mesh.primitive_plane_add(size=12, location=(0, 0, 0))
bpy.context.object.data.materials.append(floor_m)
bpy.ops.mesh.primitive_plane_add(size=12, location=(0, 3.0, 6), rotation=(math.radians(90), 0, 0))
bpy.context.object.data.materials.append(floor_m)
SET = set(bpy.data.objects)


def area(loc, aim, watts, size, colour):
    d = bpy.data.lights.new("a", "AREA")
    d.energy, d.size, d.color = watts, size, colour
    o = bpy.data.objects.new("a", d)
    scene.collection.objects.link(o)
    o.location = loc
    o.rotation_euler = (Vector(aim) - Vector(loc)).to_track_quat("-Z", "Y").to_euler()


area((-1.6, -2.0, 2.2), (0, 0, 0.5), 420, 1.6, (1.0, 0.86, 0.72))
area((2.2, -1.2, 1.2), (0, 0, 0.5), 120, 2.0, (0.85, 0.9, 1.0))
area((0.8, 1.8, 2.4), (0, 0, 0.6), 220, 1.0, (1.0, 0.9, 0.8))
w = bpy.data.worlds.new("w")
w.use_nodes = True
w.node_tree.nodes["Background"].inputs["Color"].default_value = (0.05, 0.05, 0.05, 1)
scene.world = w
SET |= set(bpy.data.objects)

cd = bpy.data.cameras.new("c")
cam = bpy.data.objects.new("c", cd)
scene.collection.objects.link(cam)
scene.camera = cam
cd.lens = 50
r = scene.render
r.engine = "CYCLES"
r.resolution_x = r.resolution_y = SIZE
scene.cycles.samples = SAMPLES
scene.cycles.use_denoising = True
scene.cycles.denoiser = "OPENIMAGEDENOISE"
scene.view_settings.view_transform, scene.view_settings.look = "Filmic", "Medium High Contrast"
scene.view_settings.exposure = -0.3
prefs = bpy.context.preferences.addons["cycles"].preferences
prefs.compute_device_type = "METAL"
prefs.get_devices()
for dev in prefs.devices:
    dev.use = dev.type == "METAL"
scene.cycles.device = "GPU"


def board(plugin, amp):
    """The plugin's pedalboard on the floor in front of its amp (rebuilt amps only), its lead to the amp's input jack."""
    if OLD:
        return
    bpy.context.view_layer.update()
    pedals.place_board(RS, plugin, (0.0, -0.62, 0.0), 0.0, amp=amp)
    fails = pedals.check_cables()
    if fails:
        raise SystemExit("CABLE CHECK FAILED (%s):\n  " % plugin + "\n  ".join(fails))


def nolly(h, c):
    with group("amp") as amp:
        RS["nolly_cab"](c)
        with group("head", (0, 0.01, RS.get("cab_top", lambda: 0.50)())):
            RS["nolly_head"](h)
    board("nolly", amp)


def darkglass(c, p):
    with group("amp") as amp:
        RS["darkglass_cab"](c)
        if OLD:
            with group("pedal", (0, 0, {"8x10": 1.23, "2x10": 0.92}[c])):
                RS["darkglass_pedal"](p)
    board("darkglass:" + p, amp)    # the preamp pedal on the floor, its lead to the jack plate on the cab's side


def toneking(c):
    with group("amp") as amp:
        RS["tone_king"](c)
    board("toneking", amp)


VARIANTS = [("toneking_" + c, lambda c=c: toneking(c)) for c in ("turquoise", "red", "brown", "cream") + (("black",) if "black" in RS["TONE_KING"] else ())]
VARIANTS += [("nolly_%s_%s" % (h, c), lambda h=h, c=c: nolly(h, c)) for h in ("clean", "crunch", "rhythm", "lead") for c in ("clean", "crunch", "rhythm", "lead")]
VARIANTS += [("darkglass_%s_%s" % (c, p), lambda c=c, p=p: darkglass(c, p)) for c in ("2x10", "8x10") for p in ("b7k", "vdu")]


def band_app_running():
    lines = subprocess.run(["ps", "-axo", "comm"], capture_output=True, text=True).stdout.splitlines()
    return [l for l in lines if l.strip().endswith("/Contents/MacOS/Live Room") and "/build-drums/" not in l]


ONLY = [a for a in argv[4:] if a != "old"]          # names (or name prefixes) to render, for checking a few
ZOOM = float(os.environ.get("SHEET_ZOOM", "1"))      # under 1: closer, to check detail
if ONLY:
    VARIANTS = [v for v in VARIANTS if any(v[0].startswith(o) for o in ONLY)]
times, tiles = {}, []
for name, build in VARIANTS:
    if band_app_running():
        raise SystemExit("STOPPED before %s: the band's app is running." % name)
    build()
    bpy.context.view_layer.update()
    made = [o for o in bpy.data.objects if o not in SET and o is not cam]
    pts = [o.matrix_world @ Vector(c) for o in made if o.type in ("MESH", "CURVE") for c in o.bound_box]
    lo = Vector((min(p.x for p in pts), min(p.y for p in pts), min(p.z for p in pts)))
    hi = Vector((max(p.x for p in pts), max(p.y for p in pts), max(p.z for p in pts)))
    c = (lo + hi) / 2
    c.z = lo.z + (hi.z - lo.z) * 0.4
    size = max(hi.x - lo.x, hi.z - lo.z, (hi.y - lo.y) * 0.9)
    dist = size * 1.5 / (36 / 50) * 0.95 * ZOOM
    direction = Vector((-0.42, -1.0, 0.28)).normalized()
    cam.location = c + direction * dist
    cam.rotation_euler = (c - cam.location).to_track_quat("-Z", "Y").to_euler()
    t = time.time()
    bpy.ops.render.render()
    times[name] = round(time.time() - t, 1)
    path = os.path.join(OUT, name + ".png")
    bpy.data.images["Render Result"].save_render(path)
    tiles.append(path)
    print("RENDERED %-26s %5.1f s" % (name, times[name]), flush=True)
    for o in made:
        bpy.data.objects.remove(o, do_unlink=True)

cols = 6
rows = -(-len(tiles) // cols)
sheet = np.zeros((rows * SIZE, cols * SIZE, 4), np.float32)
for i, p in enumerate(tiles):
    im = bpy.data.images.load(p)
    a = np.array(im.pixels[:], np.float32).reshape(SIZE, SIZE, 4)
    rr, cc = divmod(i, cols)
    sheet[(rows - 1 - rr) * SIZE:(rows - rr) * SIZE, cc * SIZE:(cc + 1) * SIZE] = a
o = bpy.data.images.new("sheet", cols * SIZE, rows * SIZE)
o.pixels[:] = sheet.ravel()
o.filepath_raw, o.file_format = os.path.join(OUT, "sheet.png"), "PNG"
o.save()
json.dump(times, open(os.path.join(OUT, "times.json"), "w"), indent=1)
print("SHEET %d variants, %.0f s" % (len(tiles), sum(times.values())))

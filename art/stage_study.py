"""Camera study for the photoreal Stage (2026-12-09): whole frames of the cleaned room with a band of six, from eye height.

    /Applications/Blender.app/Contents/MacOS/Blender -b --factory-startup -P art/stage_study.py -- <out dir> [samples] [width] [GPU|CPU] [views...]

The room is art/build_room.py on art/stage/study.json (room.json cleaned: no gobos, floor lamp, clip lamp, stage boxes or
cue-mixer stand-ins; treatment in a regular pattern; oak boards; warm fixtures). The gear is today's models, built by the
item builders of art/stage_catalogue.py. Views are named in study.json ("views"); default: all of them.
Not a catalogue: no layers, masks or plates. Outputs go to <out dir> (use build-art/study, git-ignored).
Renders refuse to start while the band's installed app is running.
"""
import bpy, sys, os, json, math, time, subprocess

HERE = os.path.dirname(os.path.abspath(__file__))
argv = sys.argv[sys.argv.index("--") + 1:]
OUT = os.path.abspath(argv[0])
SAMPLES = int(argv[1]) if len(argv) > 1 else 32
WIDTH = int(argv[2]) if len(argv) > 2 else 3000
DEVICE = argv[3] if len(argv) > 3 else "GPU"
VIEWS = argv[4:]
os.makedirs(OUT, exist_ok=True)

# the room: art/build_room.py on study.json, colour look, no job
os.environ["LIVEROOM_LOOK"] = "colour"
os.environ["LIVEROOM_ROOM_JSON"] = os.path.join(HERE, "stage", "study.json")
saved = sys.argv
sys.argv = [saved[0], "--", os.path.join(OUT, "tmp"), "16", "0.5", DEVICE, "none"]
B = {"__file__": os.path.join(HERE, "build_room.py"), "__name__": "build_room"}
exec(compile(open(B["__file__"]).read(), B["__file__"], "exec"), B)
sys.argv = saved
scene, R = B["scene"], B["R"]

# the item builders of art/stage_catalogue.py (its licence check included), without its jobs
cat = open(os.path.join(HERE, "stage_catalogue.py")).read()
start = cat.index("# ----------------------------------------------------------------------------- item builders")
end = cat.index("CUES = {")
src = open(os.path.join(HERE, "render.py")).read().split("# ----------------------------------------------------------------------------- render setup")[0]
src = src.replace("bpy.ops.wm.read_factory_settings(use_empty=True)", "")
G = dict(B)
G.update({"radians": math.radians, "cos": math.cos, "Vector": B["Vector"], "np": __import__("numpy"), "math": math, "json": json, "os": os})
G.update({"__file__": os.path.join(HERE, "stage_catalogue.py"), "__name__": "stage_items", "HERE": HERE, "saved": saved})
exec(compile(cat[start:end], G["__file__"], "exec"), G)
builder, group = G["builder"], G["group"]

for o in list(B["OBJS"]["spot"].values()) + [p for ps in B["OBJS"].get("shape", {}).values() for p in ps]:
    o.hide_render = True

for spot, item in R["band"].items():
    s = B["SPOT"][spot]
    with group("%s_%s" % (spot, item), tuple(s["pos"]), (0, 0, math.radians(s.get("yaw", 0)))):
        builder(item)()
bpy.context.view_layer.update()

r = scene.render
r.resolution_x, r.resolution_y = WIDTH, round(WIDTH * 0.6)
r.use_compositing = False
B["VL_LAB"].use = False
scene.cycles.samples = SAMPLES
scene.cycles.seed = 0
r.image_settings.file_format, r.image_settings.color_mode, r.image_settings.color_depth = "PNG", "RGB", "8"
cam = scene.camera


def band_app_running():
    lines = subprocess.run(["ps", "-axo", "comm"], capture_output=True, text=True).stdout.splitlines()
    return [l for l in lines if l.strip().endswith("/Contents/MacOS/Live Room") and "/build-drums/" not in l]


times = {}
for name in VIEWS or [k for k in R["views"] if k != "note"]:
    v = R["views"][name]
    if band_app_running():
        raise SystemExit("STOPPED before %s: the band's app is running. Rendering paused." % name)
    cam.location = v["pos"]
    cam.rotation_euler = (math.radians(90 + v["pitch"]), 0, math.radians(v["heading"]))
    cam.data.lens, cam.data.sensor_width, cam.data.sensor_fit = v["lens"], 36.0, "HORIZONTAL"
    cam.data.clip_start = 0.05
    t = time.time()
    bpy.ops.render.render()
    sec = time.time() - t
    bpy.data.images["Render Result"].save_render(os.path.join(OUT, name + ".png"))
    times[name] = round(sec, 1)
    print("RENDERED %-14s %6.1f s  %dx%d, %d samples" % (name, sec, r.resolution_x, r.resolution_y, SAMPLES), flush=True)
json.dump(times, open(os.path.join(OUT, "times.json"), "w"), indent=1)

"""Camera study for the photoreal Stage (2026-12-09): whole frames of the cleaned room with a band of six, from eye height.

    /Applications/Blender.app/Contents/MacOS/Blender -b --factory-startup -P art/stage_study.py -- <out dir> [samples] [width] [GPU|CPU] [views...]

The room is art/build_room.py on art/stage/study.json (room.json cleaned: no gobos, floor lamp, clip lamp, stage boxes or
cue-mixer stand-ins; treatment in a regular pattern; oak boards; warm fixtures). The gear is today's models, built by the
builders of art/stage_items.py. Views are named in study.json ("views"); default: all of them.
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
os.environ["LIVEROOM_ROOM_JSON"] = os.path.join(HERE, "stage", os.environ.get("LIVEROOM_STAGE_ROOM", "study") + ".json")     # or "equipment"
saved = sys.argv
sys.argv = [saved[0], "--", os.path.join(OUT, "tmp"), "16", "0.5", DEVICE, "none"]
B = {"__file__": os.path.join(HERE, "build_room.py"), "__name__": "build_room"}
exec(compile(open(B["__file__"]).read(), B["__file__"], "exec"), B)
sys.argv = saved
scene, R = B["scene"], B["R"]
if os.environ.get("LIVEROOM_VIEWS_JSON"):    # extra views for a check, from a scratch file (not committed)
    R["views"].update(json.load(open(os.environ["LIVEROOM_VIEWS_JSON"])))
if os.environ.get("LIVEROOM_BAND"):           # another band from study.json "bands" (e.g. eight); default: the approved six
    R["band"] = R["bands"][os.environ["LIVEROOM_BAND"]]

# the item builders, with their licence check
src = open(os.path.join(HERE, "render.py")).read().split("# ----------------------------------------------------------------------------- render setup")[0]
src = src.replace("bpy.ops.wm.read_factory_settings(use_empty=True)", "")
G = dict(B)
G.update({"radians": math.radians, "cos": math.cos, "Vector": B["Vector"], "np": __import__("numpy"), "math": math, "json": json, "os": os})
G.update({"__file__": os.path.join(HERE, "stage_items.py"), "__name__": "stage_items", "HERE": HERE, "saved": saved})
exec(compile(open(G["__file__"]).read(), G["__file__"], "exec"), G)
builder, group = G["builder"], G["group"]
if os.environ.get("LIVEROOM_AMPS"):
    sys.path.insert(0, HERE)          # the look test's rebuilt amps (art/amps.py), with the Poly Haven maps in that folder
    import amps, pedals
    amps.install(G["RS"], os.environ["LIVEROOM_AMPS"])
    pedals.install(G["RS"])                      # each plugin's pedals on the floor in front of its player
    G["RS"]["AMP_OWN_CABLE"] = False             # the board's lead runs to the amp's input instead
    G["RS"]["darkglass_pedal"] = lambda kind: None   # the bass preamp pedal is on the floor now, not on the cab

for o in list(B["OBJS"]["spot"].values()) + [p for ps in B["OBJS"].get("shape", {}).values() for p in ps]:
    o.hide_render = True

def spot_turns():
    """Degrees each spot's gear stands off square, as people leave it: fixed per spot, whatever the band. The band of
    eight's are those of the pictures the owner approved (2026-12-10)."""
    Random = __import__("random").Random
    rng, out = Random(11), {}
    for k in R["bands"]["eight"]:
        out[k] = rng.uniform(-1.0, 1.0) if k.startswith("d1.") else rng.uniform(-3.5, 3.5)
    for k in B["SPOT"]:
        out.setdefault(k, Random("spot " + k).uniform(-3.5, 3.5))
    return out


TURNS = spot_turns()
for spot, item in R["band"].items():
    s = B["SPOT"][spot]
    off = 0.0
    if os.environ.get("LIVEROOM_LOOKDEV"):      # the look test: gear a few degrees off square, as people leave it
        off = TURNS[spot]
    with group("%s_%s" % (spot, item), tuple(s["pos"]), (0, 0, math.radians(s.get("yaw", 0) + off))):
        builder(item)()
bpy.context.view_layer.update()

VARIANTS = ["nolly", "toneking", "darkglass:b7k", "darkglass:vdu"]
if os.environ.get("LIVEROOM_AMPS"):
    # before any board is built: every place's board, for every plugin, clear of the riser, the walls, every spot and
    # every other board, and wholly on one rug or off them all; every spot wholly on one rug or off them all
    fails = pedals.check_places(R, B["SPOT"], VARIANTS, R["rugs"]) if R.get("checkPlaces", True) else []
    if fails:
        raise SystemExit("PLACE CHECK FAILED:\n  " + "\n  ".join(fails))
    print("PLACE CHECK: %d floor places at their fullest x %d board variants, %d spots: clear" % (
        sum(1 for st in R["stations"] if any(s["kind"] == "stand" for s in st["spots"])), len(VARIANTS), len(B["SPOT"])), flush=True)

    # each amp's plugin board on the floor in front of the player's stand, one chain from the instrument to the amp
    tops = {o.name: o for o in bpy.data.objects if o.parent is None}
    for spot, item in R["band"].items():
        plugin = item.split("_")[0] if item.split("_")[0] in ("toneking", "nolly", "darkglass") else None
        if not plugin:
            continue
        st = spot.split(".")[0]
        stand = B["SPOT"].get(st + ".stand")
        if not stand:
            continue
        if plugin == "darkglass":
            plugin = "darkglass:" + item.split("_")[2]
        amp = tops["%s_%s" % (spot, item)]
        model = R["band"].get(st + ".stand")
        gj = pedals.guitar_jack(G["RS"], tops["%s_%s" % (st + ".stand", model)], model) if model else None
        pos, yaw = pedals.board_pose(stand, R.get("boards", {}).get(st))
        pedals.place_board(G["RS"], plugin, pos, yaw, amp=amp, guitar=gj, stand=stand, seed=len(st),
                           amp_via=R.get("boards", {}).get(st, {}).get("ampVia"))
        for o in bpy.data.objects:
            if o.parent is None and o.name.startswith("board_") and "station" not in o:
                o["station"] = st
    bpy.context.view_layer.update()


def bronze_cymbals(objs=None):
    """The kit model shares one flat grey "Metal" between its cymbals and its hardware, which renders chalk white:
    the cymbals (its "Circle" discs of Metal, 0.3 m across or more) become brushed bronze, the hardware darker chrome."""
    bronze = G["pbr"]("study_bronze", (0.62, 0.40, 0.15), rough=0.32, metallic=1.0, aniso=0.5)
    chrome = G["pbr"]("study_chrome", (0.55, 0.55, 0.57), rough=0.22, metallic=1.0)
    n = 0
    for o in objs or bpy.data.objects:
        if o.type != "MESH" or not o.name.startswith(("Circle", "Cylinder", "Cube")):
            continue
        for slot in o.material_slots:
            if slot.material and slot.material.name.split(".")[0] in ("Metal", "Material", "Cylinder"):   # some cymbals use other plain greys
                sc = o.matrix_world.to_scale()
                lo, hi = [min(c[i] for c in o.bound_box) for i in range(3)], [max(c[i] for c in o.bound_box) for i in range(3)]
                d = sorted(abs((hi[i] - lo[i]) * sc[i]) for i in range(3))
                if o.name.startswith("Circle") and d[0] <= 0.1 and d[1] >= 0.3:   # the model's cymbals are its "Circle" discs
                    slot.material = bronze
                    n += 1
                elif slot.material.name.split(".")[0] == "Metal":
                    slot.material = chrome
    print("CYMBALS: %d discs made bronze" % n)


if R.get("cymbals"):
    bronze_cymbals()

r = scene.render
r.use_compositing = False
B["VL_LAB"].use = False
scene.cycles.samples = SAMPLES
scene.cycles.seed = 0
r.image_settings.file_format, r.image_settings.color_mode, r.image_settings.color_depth = "PNG", "RGB", "8"
cam = scene.camera
LOOK = None
if os.environ.get("LIVEROOM_LOOKDEV"):     # the look test (art/lookdev.py) on the Poly Haven maps in that folder
    sys.path.insert(0, HERE)
    import lookdev as LOOK
    LOOK.apply(B, G, scene, os.environ["LIVEROOM_LOOKDEV"])
    if R.get("furnish"):                   # the equipment room's furniture
        import equipment
        equipment.furnish(B, G, scene)

if os.environ.get("LIVEROOM_AMPS"):
    # every lead: ends on jacks, unbroken, never into the floor, never crossing itself or looping, never through gear
    # or a wall; and every piece of gear and every board wholly on one rug or off them all
    import pedals
    tops = {o.name: o for o in bpy.data.objects if o.parent is None}
    gear = {}
    for spot, item in R["band"].items():
        o = tops.get("%s_%s" % (spot, item))
        if o is not None and not spot.startswith("d1."):
            gear[spot] = [c for c in o.children_recursive if c.type == "MESH" and not c.hide_render]
    for o in tops.values():
        if o.name.startswith(("board_", "stagebox", "wallbox")):
            gear[o.name] = [c for c in o.children_recursive if c.type == "MESH"]
    obstacles = [(k, pedals.floor_hull(v)) for k, v in gear.items()]
    rz = R["riser"]
    obstacles.append(("the riser", pedals.ccw(pedals.rect(rz["centre"][0], rz["centre"][1], rz["size"][0] - 0.02, rz["size"][1] - 0.02, 0))))
    uf = R["room"]["usableFloor"]
    bounds = pedals.ccw([(uf["x"][0] - 0.12, uf["y"][0] - 0.1), (uf["x"][1] + 0.12, uf["y"][0] - 0.1), (uf["x"][1] + 0.12, uf["y"][1] + 0.12), (uf["x"][0] - 0.12, uf["y"][1] + 0.12)])
    t0 = time.time()
    fails = pedals.check_cables(obstacles, bounds, stands={k: pedals.solid(v) for k, v in gear.items() if k.endswith(".stand")}) + pedals.check_rugs_built(gear, R["rugs"])
    # in the home view(s), no place's gear may hide another's (leads excepted)
    places = {}
    SIDS = {st["id"] for st in R["stations"]}
    for o in tops.values():
        st = o.get("station") or (o.name.split(".")[0] if o.name.split(".")[0] in SIDS and o.name[len(o.name.split(".")[0]):].startswith(".") else None)
        if o.name.startswith("oh.d1"):
            st = "d1"
        if st:
            places.setdefault(st, []).extend([o] + list(o.children_recursive))
    for vname in R.get("silhouetteViews", ["home_a"]):
        v = R["views"][vname]
        cam = scene.camera
        cam.location = v["pos"]
        cam.rotation_euler = (math.radians(90 + v["pitch"]), 0, math.radians(v["heading"]))
        cam.data.lens, cam.data.sensor_width, cam.data.sensor_fit = v["lens"], 36.0, "HORIZONTAL"
        vf, hidden = pedals.check_view(scene, cam, places)
        if os.environ.get("LIVEROOM_BAND", "").startswith("fullest"):
            # the room at its fullest: front middle gear must cover something behind it; accepted (2026-12-09: in the
            # live room picking takes the front-most object), so reported, not failed
            for f in vf:
                print("VIEW REPORT %s (fullest, accepted): %s" % (vname, f), flush=True)
        else:
            fails += ["in %s: %s" % (vname, f) for f in vf]
        worst = sorted(hidden.items(), key=lambda kv: -kv[1])[:4]
        print("VIEW CHECK %s: worst %s" % (vname, ", ".join("%s over %s %.1f%%" % (a, b, f * 100) for (a, b), f in worst)), flush=True)
    n = sum(1 for o in bpy.data.objects if o.get("lead"))
    if fails and os.environ.get("LIVEROOM_CHECK_SOFT"):       # for looking into a failure: report, go on
        print("CABLE/RUG CHECK FAILED:\n  " + "\n  ".join(fails), flush=True)
    elif fails:
        raise SystemExit("CABLE/RUG CHECK FAILED:\n  " + "\n  ".join(fails))
    print("CABLE CHECK: %d leads clear; RUG CHECK: %d pieces of gear clear (%.1f s)" % (n, len(gear), time.time() - t0), flush=True)


def band_app_running():
    lines = subprocess.run(["ps", "-axo", "comm"], capture_output=True, text=True).stdout.splitlines()
    return [l for l in lines if l.strip().endswith("/Contents/MacOS/Live Room") and "/build-drums/" not in l]


def frames():
    """(file name, view) for each picture asked for: a named view, or every frame of a named move ("move:<name>")."""
    names = VIEWS or [k for k in R["views"] if k != "note"]
    for name in names:
        if not name.startswith("move:"):
            yield name, R["views"][name]
            continue
        m = R["moves"][name[5:]]
        a, b = R["views"][m["from"]], R["views"][m["to"]]
        n = m["inbetween"] + 1
        fov = lambda v: 2 * math.atan(18.0 / v["lens"])
        for i in range(n + 1):
            s = i / n
            e = s * s * (3 - 2 * s)            # eased in and out
            mix = lambda p, q: p + (q - p) * e
            f = fov(a) + (fov(b) - fov(a)) * e  # the field of view moves evenly, not the focal length
            yield "%s_%02d" % (name[5:], i), dict(pos=[mix(p, q) for p, q in zip(a["pos"], b["pos"])],
                                                  heading=mix(a["heading"], b["heading"]), pitch=mix(a["pitch"], b["pitch"]),
                                                  lens=18.0 / math.tan(f / 2), width=m.get("width"))


if os.environ.get("LIVEROOM_STUDY_HOOK"):      # a script of our own run on the built scene (art/live_export.py, checks)
    HOOK = {"scene": scene, "R": R, "B": B, "G": G, "HERE": HERE, "LOOK": LOOK}
    sys.path.insert(0, HERE)
    exec(compile(open(os.environ["LIVEROOM_STUDY_HOOK"]).read(), os.environ["LIVEROOM_STUDY_HOOK"], "exec"), {"HOOK": HOOK, "__name__": "hook"})

if os.environ.get("LIVEROOM_EXPORT_TEST"):    # what exporting to a live engine takes (art/export_probe.py): stats, one amp, one pedal
    sys.path.insert(0, HERE)
    import export_probe
    tops = {o.name: o for o in bpy.data.objects if o.parent is None}
    amp_top = next(n for n in tops if n.startswith("g2.amp_"))
    board_top = next(n for n in tops if n.startswith("board_") and tops[n].get("station") == "g2")
    export_probe.run(scene, os.path.abspath(os.environ["LIVEROOM_EXPORT_TEST"]), amp_top, board_top)

EEVEE = bool(os.environ.get("LIVEROOM_EEVEE"))
if EEVEE and not os.environ.get("LIVEROOM_STUDY_BUILD_ONLY"):   # the real-time look test (art/eevee.py): Eevee, baked light
    sys.path.insert(0, HERE)
    import eevee
    print("EEVEE: light bake %.1f s" % eevee.setup(scene, R, samples=SAMPLES), flush=True)

times = {}
for name, v in ([] if os.environ.get("LIVEROOM_STUDY_BUILD_ONLY") else frames()):
    if band_app_running():
        raise SystemExit("STOPPED before %s: the band's app is running. Rendering paused." % name)
    w = v.get("width") or WIDTH
    r.resolution_x, r.resolution_y = w, round(w * 0.6)
    cam.location = v["pos"]
    cam.rotation_euler = (math.radians(90 + v["pitch"]), 0, math.radians(v["heading"]))
    cam.data.lens, cam.data.sensor_width, cam.data.sensor_fit = v["lens"], 36.0, "HORIZONTAL"
    cam.data.clip_start = 0.05
    if LOOK:
        LOOK.per_view(scene, cam, v)
    t = time.time()
    bpy.ops.render.render()
    sec = time.time() - t
    bpy.data.images["Render Result"].save_render(os.path.join(OUT, name + ("_eevee" if EEVEE else "") + ".png"))
    times[name] = round(sec, 1)
    print("RENDERED %-16s %6.1f s  %dx%d, %d samples%s" % (name, sec, r.resolution_x, r.resolution_y, SAMPLES, " (Eevee)" if EEVEE else ""), flush=True)
if times:
    json.dump(times, open(os.path.join(OUT, "times.json"), "w"), indent=1)

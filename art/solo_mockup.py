"""MOCK-UP renders of the solo room for the owner (2026-12-15; not a catalogue, not committed).

    /Applications/Blender.app/Contents/MacOS/Blender -b --factory-startup -P art/solo_mockup.py -- <out dir> <band> [samples] [width] [GPU|CPU] [views...]

SOLO_ROOM=small|solo2|study picks the room file (study: the Big room, its own walls kept, for the storage check of A1);
SOLO_STORED='{"rack": [...], "keys": 1, "cases": true}' puts that in storage in place of the room file's "stored".

The room is art/build_room.py on art/stage/solo.json with art/lookdev.py's look (as art/stage_study.py builds the live
room), furnished by art/solo_room.py. band: one of solo.json's "bands" (drummer, guitarist, ...): the one place filled
that way, the whole picture rendered as one (no layers). Refuses to render while the band's installed app is running.
"""
import bpy, sys, os, time, json, subprocess

HERE = os.path.dirname(os.path.abspath(__file__))
REPO = os.path.dirname(HERE)
sys.path.insert(0, HERE)
argv = sys.argv[sys.argv.index("--") + 1:]
OUT = os.path.abspath(argv[0])
BAND = argv[1]
SAMPLES = int(argv[2]) if len(argv) > 2 else 64
WIDTH = int(argv[3]) if len(argv) > 3 else 1500
DEVICE = argv[4] if len(argv) > 4 else "GPU"
VIEWS = argv[5:] or ["home_a"]
os.makedirs(OUT, exist_ok=True)


def band_app_running():
    lines = subprocess.run(["ps", "-axo", "comm"], capture_output=True, text=True).stdout.splitlines()
    return [l for l in lines if l.strip().endswith("/Contents/MacOS/Live Room") and "/build-drums/" not in l]


if band_app_running():
    raise SystemExit("STOPPED: the band's app is running. Not rendering.")

MAPS = os.path.join(REPO, "build-art", "lookdev", "polyhaven")
os.environ.update(LIVEROOM_STAGE_ROOM=os.environ.get("SOLO_ROOM", "solo"), LIVEROOM_AMPS=MAPS, LIVEROOM_LOOKDEV=MAPS, LIVEROOM_BAND=BAND,
                  LIVEROOM_STUDY_BUILD_ONLY="1", LIVEROOM_CHECK_SOFT="1")
saved = sys.argv
sys.argv = [saved[0], "--", os.path.join(OUT, "tmp"), str(SAMPLES), str(WIDTH), DEVICE]
STUDY = {"__file__": os.path.join(HERE, "stage_study.py"), "__name__": "stage_study"}
exec(compile(open(STUDY["__file__"]).read(), STUDY["__file__"], "exec"), STUDY)
sys.argv = saved
scene, R, B, G = STUDY["scene"], STUDY["R"], STUDY["B"], STUDY["G"]
import lookdev, solo_room

STORED = json.loads(os.environ["SOLO_STORED"]) if os.environ.get("SOLO_STORED") else R.get("stored", {}).get(BAND, {})
solo_room.furnish(B, G, scene, STORED)           # the stools too, at the live guitar and bass places
parts = lookdev.apply.parts
OWN = bool(R.get("mockup"))                      # a room of solo_room's own (not the Big room, SOLO_ROOM=study)
for o in parts["dressing"] if OWN else []:       # the drummer's glass on the riser's corner: no riser here
    o.hide_render = True
if OWN and not any(s.endswith(".kit") for s in R["band"]):
    for o in parts["overheads"]:                 # the overheads stand with the kit
        o.hide_render = True
for o in bpy.data.objects if OWN else []:        # the overheads' leads ran to the live room's stage box: off
    if o.name.startswith("lead_overhead"):
        o.hide_render = True
bpy.context.view_layer.update()

if os.environ.get("SOLO_LIST"):             # look-into aid: every object that renders, with its materials, and the lights
    for o in sorted(bpy.data.objects, key=lambda o: o.name):
        if not o.hide_render:
            ms = ",".join(sorted({s.material.name for s in o.material_slots if s.material})) if o.type == "MESH" else ""
            e = (" %.0fW" % o.data.energy) if o.type == "LIGHT" else ""
            print("OBJ %s %s %s%s" % (o.type, o.name, ms, e), flush=True)
    raise SystemExit(0)
if os.environ.get("SOLO_SAVE_BLEND"):
    bpy.ops.wm.save_as_mainfile(filepath=os.path.join(OUT, "solo_%s.blend" % BAND))

r = scene.render
cam = scene.camera
if os.environ.get("SOLO_DUMP"):             # look-into aid: save the colour picture of these materials
    for m in bpy.data.materials:
        if m.name.split(".")[0] in os.environ["SOLO_DUMP"].split(",") and m.node_tree:
            for n in m.node_tree.nodes:
                if n.type == "TEX_IMAGE" and n.image is not None:
                    path = os.path.join(OUT, "dump_%s_%s.png" % (m.name, n.image.name.replace("/", "_")))
                    n.image.save_render(path)
                    print("DUMPED", path, n.image.size[:], flush=True)
    raise SystemExit(0)
if os.environ.get("SOLO_PROBE"):            # look-into aid: what each listed pixel of a view's 3000 x 1800 picture sees
    import math
    from mathutils import Vector, interpolate
    v = R["views"][VIEWS[0]]
    cam.location = v["pos"]
    cam.rotation_euler = (math.radians(90 + v["pitch"]), 0, math.radians(v["heading"]))
    bpy.context.view_layer.update()
    dg = bpy.context.evaluated_depsgraph_get()
    Wp, Hp = 3000, 1800
    for item in os.environ["SOLO_PROBE"].split(";"):
        px, py = (float(t) for t in item.split(","))
        d = Vector(((px / Wp - 0.5) * 36.0, (0.5 - py / Hp) * 36.0 * Hp / Wp, -v["lens"]))
        d = (cam.matrix_world.to_3x3() @ d).normalized()
        origin = cam.matrix_world.translation.copy()
        for _ in range(50):                          # past what the render does not see
            hit, loc, nor, idx, obj, M = scene.ray_cast(dg, origin, d)
            if not hit or (not obj.hide_render and obj.visible_camera):
                break
            origin = loc + d * 1e-4
        out = "PROBE %s: %s" % (item, obj.name if hit else "nothing")
        if hit:
            out += " at (%.3f, %.3f, %.3f) normal (%.2f, %.2f, %.2f)" % (*loc, *nor)
            ev = obj.evaluated_get(dg)
            me = ev.to_mesh()
            poly = me.polygons[idx]
            lp = M.inverted() @ loc
            co = [me.vertices[me.loops[li].vertex_index].co for li in poly.loop_indices]
            w = interpolate.poly_3d_calc(co, lp)
            if me.uv_layers.active:
                uv = sum((me.uv_layers.active.data[li].uv * wi for li, wi in zip(poly.loop_indices, w)), Vector((0, 0)))
                mat = obj.material_slots[poly.material_index].material if obj.material_slots else None
                out += " uv (%.4f, %.4f) material %s" % (uv.x, uv.y, mat.name if mat else None)
            ev.to_mesh_clear()
        print(out, flush=True)
    raise SystemExit(0)

r.image_settings.file_format, r.image_settings.color_mode, r.image_settings.color_depth = "PNG", "RGB", "8"
scene.cycles.samples = SAMPLES
scene.cycles.use_denoising = True
if os.environ.get("SOLO_HIDE"):             # look-into aid: hide what starts with these names
    for o in bpy.data.objects:
        if o.name.startswith(tuple(os.environ["SOLO_HIDE"].split(","))):
            o.hide_render = True
if os.environ.get("SOLO_RUGMOD"):           # look-into aid: take these modifiers off the rug
    for o in bpy.data.objects:
        if o.name.startswith("rug."):
            for k in os.environ["SOLO_RUGMOD"].split(","):
                if k in o.modifiers:
                    o.modifiers.remove(o.modifiers[k])
if os.environ.get("SOLO_BORDER"):           # look-into aid: render only this box of the picture (x0,y0,x1,y1 in pixels)
    x0, y0, x1, y1 = (float(t) for t in os.environ["SOLO_BORDER"].split(","))
    Hh = round(WIDTH * 0.6)
    r.use_border, r.use_crop_to_border = True, True
    r.border_min_x, r.border_max_x, r.border_min_y, r.border_max_y = x0 / WIDTH, x1 / WIDTH, 1 - y1 / Hh, 1 - y0 / Hh
times = {}
for name in VIEWS:
    if band_app_running():
        raise SystemExit("STOPPED before %s: the band's app is running. Rendering paused." % name)
    v = R["views"][name]
    r.resolution_x, r.resolution_y, r.resolution_percentage = WIDTH, round(WIDTH * 0.6), 100
    cam.location = v["pos"]
    import math
    cam.rotation_euler = (math.radians(90 + v["pitch"]), 0, math.radians(v["heading"]))
    cam.data.lens, cam.data.sensor_width, cam.data.sensor_fit = v["lens"], 36.0, "HORIZONTAL"
    cam.data.clip_start = v.get("clip", 0.45 if name == "top" else 0.05)
    lookdev.per_view(scene, cam, v)
    for o in bpy.data.objects:              # the check from above: no ceiling, no cloud, no track rails between
        if o.name.startswith(("ceiling", "cloud", "track", "downlight", "plank", "beam")) and o.type != "LIGHT":
            o.hide_render = getattr(o, "_solo_hid", o.hide_render) if name != "top" else True
    t = time.time()
    bpy.ops.render.render()
    sec = time.time() - t
    path = os.path.join(OUT, "%s_%s.png" % (BAND, name))
    bpy.data.images["Render Result"].save_render(path)
    times[name] = round(sec, 1)
    print("RENDERED %s %s %.1f s  %dx%d, %d samples" % (BAND, name, sec, r.resolution_x, r.resolution_y, SAMPLES), flush=True)
json.dump(times, open(os.path.join(OUT, "times_%s.json" % BAND), "w"), indent=1)

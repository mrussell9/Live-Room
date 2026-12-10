"""Pictures of a player's rig for a flat screen: each pedal straight from above without its knobs, the knobs turned through
their travel, the switches' positions, the lamps lit and unlit, the amps from the front. All with a clear background.

    LIVEROOM_NEW_AMPS=1 Blender -b -P art/rig_pictures.py -- <outdir> <what> [...]
    what: toneking | nolly | darkglass:b7k | darkglass:vdu (a board's pedals, its knob, switches, lamp, and <board>.json)
          amp:toneking_cream | amp:nolly_crunch_crunch | amp:darkglass_2x10 ...

From above there is no perspective, so one picture of a knob serves every knob of a plugin: 10 pixels a millimetre
throughout. A knob's and a switch's picture carries its own soft shadow on the plate in its alpha; a pedal's and an amp's
shadow on the ground is a picture of its own (<name>_shadow.png, black, the darkness in its alpha), same size, laid under.
Imports bpy: a build tool in art/."""
import bpy, json, math, os, sys, time
import numpy as np
from math import radians
from mathutils import Vector

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
sys.dont_write_bytecode = True
ARGS = sys.argv[sys.argv.index("--") + 1:]
OUT, WHAT = os.path.abspath(ARGS[0]), ARGS[1:]
PX = 10                                   # pixels a millimetre, the pedals
SAMPLES = int(os.environ.get("RIG_SAMPLES", "128"))
ONLY = bool(os.environ.get("RIG_ONLY_PEDALS"))       # the pedals' own pictures again and nothing else
STEPS = int(os.environ.get("RIG_STEPS", "64"))
MARGIN = 30                               # mm round a pedal, for its shadow
os.makedirs(OUT, exist_ok=True)

bpy.ops.wm.read_factory_settings(use_empty=True)
src = open(os.path.join(HERE, "render.py")).read().split("# ----------------------------------------------------------------------------- render setup")[0].replace("bpy.ops.wm.read_factory_settings(use_empty=True)", "")
saved, sys.argv = sys.argv, sys.argv[:sys.argv.index("--") + 1] + ["x", OUT, "16", "1.0", "GPU"]
RS = {"__file__": os.path.join(HERE, "render.py"), "__name__": "rs"}
exec(compile(src, "render.py", "exec"), RS)
sys.argv = saved
import amps, pedals, pedal_shapes as PS
amps.install(RS, os.path.join(HERE, "..", "build-art", "lookdev", "polyhaven"))
pedals.install(RS)
RS["AMP_OWN_CABLE"] = False


class Quiet(PS.Shapes):
    """The pedals' shapes as they are; silent: no words at the knobs and switches (signs, scales and the big name stay)."""
    silent = False

    def text(self, s, *a, **kw):
        if not (self.silent and self.of.startswith(("knob", "toggle", "footswitch"))):
            super().text(s, *a, **kw)


S = Quiet(RS)
SC = bpy.context.scene

lines = open(os.path.join(HERE, "live_export.py")).read()           # which control is which parameter of the plugin
TABLE = {"degrees": math.degrees}
exec(lines[lines.index('PCT = {"low"'):lines.index("def name_controls")], TABLE)

SC.render.engine, SC.cycles.device = "CYCLES", "GPU"
pr = bpy.context.preferences.addons["cycles"].preferences
pr.compute_device_type = "METAL"
pr.get_devices()
for d in pr.devices:
    d.use = d.type == "METAL"
SC.cycles.use_denoising, SC.cycles.samples = True, SAMPLES
SC.cycles.max_bounces, SC.cycles.transparent_max_bounces = 8, 24
SC.render.film_transparent = True
SC.render.image_settings.file_format, SC.render.image_settings.color_mode, SC.render.image_settings.compression = "PNG", "RGBA", 60
SC.view_settings.view_transform = "Standard"
SC.render.use_persistent_data = False             # (kept data went black when a scene was emptied and filled again)
W = bpy.data.worlds.new("w")
SC.world, W.use_nodes = W, True
CAM = bpy.data.objects.new("c", bpy.data.cameras.new("c"))
SC.collection.objects.link(CAM)
SC.camera = CAM


def world(v):
    W.node_tree.nodes["Background"].inputs[0].default_value = (v, v, v * 1.01, 1)
    W.node_tree.nodes["Background"].inputs[1].default_value = 1.0


def area(loc, aim, size, watts, colour=(1, 1, 1), wide=None):
    l = bpy.data.lights.new("a", "AREA")
    l.size, l.energy, l.color = size, watts, colour
    if wide:
        l.shape, l.size_y = "RECTANGLE", wide
    o = bpy.data.objects.new("a", l)
    SC.collection.objects.link(o)
    o.location = loc
    o.rotation_euler = (Vector(aim) - Vector(loc)).to_track_quat("-Z", "Y").to_euler()
    return o


def ground(z, size=4):
    me = bpy.data.meshes.new("ground")
    me.from_pydata([(-size, -size, z), (size, -size, z), (size, size, z), (-size, size, z)], [], [(0, 1, 2, 3)])
    o = bpy.data.objects.new("ground", me)
    SC.collection.objects.link(o)
    me.materials.append(RS["pbr"]("ground", (.5, .5, .5), rough=.9))
    o.is_shadow_catcher = True
    return o


def clear():
    for o in [o for o in SC.objects if o.type in ("MESH", "EMPTY", "CURVE", "FONT")]:
        bpy.data.objects.remove(o)


def meshes():
    return [o for o in SC.objects if o.type in ("MESH", "CURVE") and o.name != "ground"]


def quiet():
    """Waits while a Live Room (the band's or a test copy) is running: no picture is started beside it."""
    while os.popen('ps -axo comm | grep "Live Room.app/Contents/MacOS/Live Room$"').read().strip():
        time.sleep(10)


def shoot(name, w, h):
    quiet()
    t = time.time()
    SC.render.resolution_x, SC.render.resolution_y, SC.render.resolution_percentage = w, h, 100
    SC.render.filepath = os.path.join(OUT, name + ".png")
    bpy.ops.render.render(write_still=True)
    if time.time() - t > 4:
        print("RIG %s %dx%d %.0f s" % (name, w, h, time.time() - t), flush=True)


def fade_in(name, edge=None, rings=None):
    """Lets a picture's soft shadow run out before the picture ends, so no straight edge shows: over `edge` pixels at the
    sides (a shadow of its own, also made a little lighter and black only), or between two circles round the middle."""
    a = read(name)
    h, w = a.shape[:2]
    y, x = np.mgrid[0:h, 0:w].astype(np.float32)
    if edge:
        f = np.clip(np.minimum(np.minimum(x, w - 1 - x), np.minimum(y, h - 1 - y)) / edge, 0, 1)
        a[..., :3] = 0
        a[..., 3] = np.clip((a[..., 3] - .05) / .95, 0, 1) * .82
    else:
        f = np.clip((rings[1] - np.hypot(x - (w - 1) / 2, y - (h - 1) / 2)) / (rings[1] - rings[0]), 0, 1)
    a[..., 3] *= f * f * (3 - 2 * f)
    write(name, a)


def shadow(name, w, h, z, edge):
    """The ground's shadow alone: the things cast it but are not seen."""
    g = ground(z)
    was = [(o, o.visible_camera) for o in meshes()]
    for o, _ in was:
        o.visible_camera = False
    shoot(name + "_shadow", w, h)
    fade_in(name + "_shadow", edge)
    for o, v in was:
        o.visible_camera = v
    bpy.data.objects.remove(g)


def read(name):
    im = bpy.data.images.load(os.path.join(OUT, name + ".png"), check_existing=False)
    im.colorspace_settings.name = "Non-Color"
    a = np.empty(im.size[0] * im.size[1] * 4, np.float32)
    im.pixels.foreach_get(a)
    a = a.reshape(im.size[1], im.size[0], 4)
    bpy.data.images.remove(im)
    return a


def write(name, a):
    im = bpy.data.images.new("out", a.shape[1], a.shape[0], alpha=True)
    im.colorspace_settings.name = "Non-Color"
    im.alpha_mode = "STRAIGHT"
    im.pixels.foreach_set(np.ascontiguousarray(a, np.float32).ravel())
    im.filepath_raw, im.file_format = os.path.join(OUT, name + ".png"), "PNG"
    im.save()
    bpy.data.images.remove(im)


# ----------------------------------------------------------------------------- the pedals
def from_above(w_mm, d_mm, cx=0.0, cy=0.0):
    """The camera straight over a w x d mm piece round (cx, cy); returns its picture's size."""
    CAM.data.type, CAM.data.ortho_scale = "ORTHO", max(w_mm, d_mm) / 1000
    CAM.location, CAM.rotation_euler = (cx, cy, 2.0), (0, 0, 0)
    return int(round(w_mm * PX)), int(round(d_mm * PX))


def pedal_light():
    """One large soft lamp from the upper left, a wide dim one overhead for the metals, a weak fill: shadows fall down and right."""
    return [area((-1.25, 1.5, 1.8), (0, 0, 0), 1.0, 56, (1, .985, .96)), area((.25, .5, 2.6), (0, 0, 0), 2.4, 22), area((1.6, -1.2, 1.3), (0, 0, 0), 1.2, 9, (.94, .97, 1))]


def board(plugin):
    name, _, model = plugin.partition(":")
    spec = PS.BOARDS[name]
    short, table, section, lamp_on = TABLE["FACES"][name]
    key = plugin.replace(":", "_")
    style = spec["style"]
    world(.42)
    lights = pedal_light()
    doc = {"plugin": key, "pxPerMm": PX, "note": "Pixels are from a picture's own top left corner. Lay each pedal's shadow, then the pedal, then a frame of the knob at every knob's centre, a position at "
           "every switch, and the lit lamp over a lamp that is on (the pedal's own picture has every lamp dark). The shadow of a knob or a switch is in its picture. Every word is printed on the pedals. "
           "x0Mm is where a pedal's left side stands along the board.", "pedals": []}
    specs = ([None] if spec.get("wah") else []) + spec["pre"] + spec["post"]
    x = 0.0
    for i, (sp, row) in enumerate(zip(specs, table)):
        pid, knobs, toggles, switches = row
        w, d = sp["mm"] if sp else (101.0, 246.0)
        with RS["group"]("p", (0, 0, 0)):
            if sp is None:
                S.wah(0)
            else:
                # the board numbers a plugin's pedals from its first row on, as the room's boards do
                S.pedal(style, sp, i, model or None)
        bare()
        side = MARGIN + (6 if style == "nolly" else 0)
        W_, H_ = from_above(w + 2 * side, d + 2 * MARGIN)
        file = "%s_%s" % (key, pid)
        shoot(file, W_, H_)
        if not ONLY:
            shadow(file, W_, H_, 0.0, 160)
        words = S.printed.get(sp["id"], []) if sp else []
        if words:                                                              # again without the knobs' and the switches' words
            clear()
            S.silent = True
            with RS["group"]("p", (0, 0, 0)):
                S.pedal(style, sp, i, model or None)
            S.silent = False
            bare()
            from_above(w + 2 * side, d + 2 * MARGIN)
            shoot(file + "_nowords", W_, H_)
        ox, oy = side + w / 2, MARGIN                                         # (a pedal's layout: x from its middle, y from its far edge)
        at = lambda a, b: [round((a + ox) * PX, 1), round((b + oy) * PX, 1)]
        rec = {"id": pid, "name": "WAH" if sp is None else sp["name"], "row": "post" if sp in spec["post"] else "pre", "picture": file + ".png", "pictureNoWords": (file + "_nowords.png") if words else file + ".png", "shadow": file + "_shadow.png",
               "picturePx": [W_, H_], "sizeMm": [w, d], "boxPx": [side * PX, MARGIN * PX, round(w * PX), round(d * PX)], "x0Mm": round(x, 1), "controls": []}
        x += w + (spec["gap"] * 1000)
        if sp is None:
            rec["controls"].append({"kind": "treadle", "name": "POSITION", "parameter": "Wah Position", "centrePx": at(0, d / 2), "sizePx": [round(w * PX), round(d * PX)], "note": "drawn at rest; no turned pictures"})
        else:
            signs = {"/lo": "LOW CUT", "/hi": "HIGH CUT"}
            reach = {"nolly": 8.6, "toneking": 11.1, "darkglass": 8.4}[style]
            for kn, (nm, par, ex) in zip(sp["knobs"], knobs):
                rec["controls"].append({"kind": "knob", "id": nm, "name": signs.get(kn["name"], kn["name"]), "parameter": par, "low": ex["low"], "high": ex["high"], "centrePx": at(kn["x"], kn["y"]), "sizePx": [round(2 * reach * PX)] * 2})
                if "alsoParameter" in ex:
                    rec["controls"][-1].update(alsoParameter=ex["alsoParameter"], note=ex["note"])
            for tg, (nm, par, ex) in zip(sp.get("toggles", []), toggles):
                rec["controls"].append({"kind": "toggle", "id": nm, "name": nm.replace("_", " ").upper(), "parameter": par, "centrePx": at(tg[0], tg[1]), "sizePx": [125, 140],
                                        "steps": [{"value": v, "word": wd, "picture": "%s_toggle_%s%+d.png" % (key, ex["axis"] if dg else "x", dg)} for (v, wd), dg in zip(ex["steps"], ex["deg"])], "lean": ex["lean"]})
            foot = {"nolly": 97.0, "toneking": 94.5, "darkglass": 84.0}[style]
            span = {"nolly": 43.5, "toneking": 54.0, "darkglass": 47.0}[style]
            if "double" in sp:
                feet = [(-span, sp["foot"]), (span, sp["foot"])]
                lamps = [(sx * span, sp["foot"] - 19) if sp.get("preamp") else (sx * (span - 12.5), sp["foot"]) for sx in (-1, 1)]
            else:
                feet, lamps = [(0, foot)], [{"nolly": (0, 61.5), "toneking": (14.5, foot), "darkglass": (-14.5, foot)}[style]]
            for (fx, fy), (lx, ly), (nm, par) in zip(feet, lamps, switches):
                rec["controls"].append({"kind": "footswitch", "id": nm, "name": "TAP TEMPO" if par is None else "ON", "parameter": par, "centrePx": at(fx, fy), "sizePx": [180, 180]})
                rec["controls"].append({"kind": "lamp", "id": nm, "name": nm, "centrePx": at(lx, ly), "sizePx": [42, 42], "lit": [par, section[pid]] if par else None})
            if "screen" in sp:
                a, b, c, e = sp["screen"]
                rec["screen"] = {"centrePx": at(a, b), "sizePx": [round(c * PX), round(e * PX)], "note": "the glass is drawn blank: the read-out is live text"}
            # every word printed on it: its middle, its box and its capitals' height; left out of the second picture unless "stays"
            rec["words"] = [{"word": q["word"], "of": q["of"], "centrePx": at(q["x"], q["y"]), "sizePx": [round(q["w"] * PX, 1), round(q["h"] * PX, 1)], "capPx": round(q["cap"] * PX, 1), "stays": q["of"] == "pedal" or q["word"].startswith("(")} for q in words]
        doc["pedals"].append(rec)
        clear()
    if ONLY:
        for l in lights:
            bpy.data.objects.remove(l)
        return
    # one knob over its travel, on a plate that only takes its shadow
    size, round_ = {"nolly": (36, 11.5), "toneking": (44, 14.5), "darkglass": (36, 11.5)}[style]
    with RS["group"]("k", (0, 0, 0)) as k:
        {"nolly": S.fluted, "toneking": S.chicken_head, "darkglass": S.barred}[style](0, 0, 0, 0.0)
    node = next(o for o in SC.objects if o.name.startswith("pedal_knob"))
    plate = ground(0.0)
    n = int(round(size * PX))
    from_above(size, size)
    cols = 8
    rows = math.ceil(STEPS / cols)
    grid = np.zeros((rows * n, cols * n, 4), np.float32)
    t = time.time()
    for s in range(STEPS):
        node.rotation_euler.z = radians(150 - 300 * s / (STEPS - 1))
        shoot("_step", n, n)
        fade_in("_step", rings=(round_ * PX, n / 2 - 4))
        r, c = s // cols, s % cols
        grid[(rows - 1 - r) * n:(rows - r) * n, c * n:(c + 1) * n] = read("_step")
    write(key + "_knob", grid)
    print("RIG %s knob, %d turns, %.0f s" % (key, STEPS, time.time() - t), flush=True)
    doc["knob"] = {"picture": key + "_knob.png", "framePx": [n, n], "columns": cols, "rows": rows, "frames": STEPS, "order": "left to right, then down; frame 0 is the lowest setting (7 o'clock), the last the highest (5 o'clock)",
                   "centrePx": [n / 2, n / 2], "frameOf": "round(value * %d), value 0 to 1" % (STEPS - 1)}
    clear()
    # a switch's lever in each place it can lean
    world(.42)
    n = 240
    for axis, dg in (("x", 0), ("x", 20), ("x", -20), ("y", 20), ("y", -20)):
        with RS["group"]("t", (0, 0, 0)):
            S.toggle(0, 0, 0)
        for o in meshes():
            if any(p.name.startswith("toggle_fixed") for p in ups(o)):
                o.hide_render = True
        b = next(o for o in SC.objects if o.name.startswith("pedal_toggle"))
        b.rotation_euler = (radians(dg) if axis == "x" else 0, radians(dg) if axis == "y" else 0, 0)
        ground(0.003)
        from_above(24, 24)
        shoot("%s_toggle_%s%+d" % (key, axis, dg), n, n)
        fade_in("%s_toggle_%s%+d" % (key, axis, dg), rings=(75, 116))
        clear()
    doc["toggle"] = {"framePx": [n, n], "centrePx": [n / 2, n / 2]}
    # the lamp dark and lit: the lens alone, and its glow
    for lit in (False, True):
        with RS["group"]("l", (0, 0, 0)):
            S.lamp(0, 0, 0, tuple(lamp_on))
        if lit:
            for o in meshes():
                if o.name.startswith("lens"):
                    m = RS["pbr"]("lamp_lit_" + key, tuple(lamp_on), rough=.2, emission=tuple(.35 + .65 * c for c in lamp_on), strength=1.6)
                    o.data.materials.clear()
                    o.data.materials.append(m)
        from_above(24, 24)
        shoot("%s_lamp_%s" % (key, "on" if lit else "off"), 240, 240)
        clear()
    a = read(key + "_lamp_on")
    y, x_ = np.mgrid[0:240, 0:240] - 119.5
    r = np.hypot(x_, y)
    glow = .62 * np.exp(-(r / 34.0) ** 2) + .20 * np.exp(-(r / 62.0) ** 2)
    glow *= np.clip((119 - r) / 30, 0, 1)
    al = a[..., 3:]
    g = glow[..., None] * (1 - al)
    col = np.array(lamp_on, np.float32) ** (1 / 2.2)
    out = al + g
    a[..., :3] = np.where(out > 1e-4, (a[..., :3] * al + col * g) / np.maximum(out, 1e-4), 0)
    a[..., 3:] = out
    write(key + "_lamp_on", a)
    doc["lamp"] = {"off": key + "_lamp_off.png", "on": key + "_lamp_on.png", "framePx": [240, 240], "centrePx": [120, 120]}
    doc["boardMm"] = round(x - spec["gap"] * 1000, 1)
    with open(os.path.join(OUT, key + ".json"), "w") as f:
        json.dump(doc, f, indent=1)
    for l in lights:
        bpy.data.objects.remove(l)
    if os.path.exists(os.path.join(OUT, "_step.png")):
        os.remove(os.path.join(OUT, "_step.png"))
    print("RIG board done", key, flush=True)


def bare():
    """Hides the knobs and the switches' levers: they are pictures of their own."""
    bpy.context.view_layer.update()
    for o in meshes():
        if any(p.name.startswith(("pedal_knob", "pedal_toggle")) for p in ups(o)):
            o.hide_render = True


def ups(o):
    while o:
        yield o
        o = o.parent


# ----------------------------------------------------------------------------- the amps
def amp(item):
    """From the front at the middle of its height, from far enough that it does not lean: 1600 pixels of amp."""
    a = item.split("_")
    with RS["group"]("amp", (0, 0, 0)):
        if a[0] == "toneking":
            RS["tone_king"](a[1])
        elif a[0] == "nolly":
            RS["nolly_cab"](a[2])
            with RS["group"]("head", (0, .01, RS["cab_top"]())):
                RS["nolly_head"](a[1])
        else:
            RS["darkglass_cab"](a[1])
    for m in bpy.data.materials:                                             # a pilot lamp that still shows its own shape
        if ("lamp_pearl" in m.name or "rocker_red" in m.name) and m.use_nodes:
            m.node_tree.nodes["Principled BSDF"].inputs["Emission Strength"].default_value = .25
    bpy.context.view_layer.update()
    co = np.array([o.matrix_world @ Vector(c) for o in meshes() for c in o.bound_box])
    lo, hi = co.min(0), co.max(0)
    h, w = hi[2] - lo[2], hi[0] - lo[0]
    k = 1600 / h
    mw, mt, mb = .26 * h, .05 * h, .10 * h                                  # room for the shadow at the sides and below
    W_, H_ = int((w + 2 * mw) * k), int((h + mt + mb) * k)
    dist = 7 * h
    CAM.data.type, CAM.data.sensor_fit, CAM.data.sensor_width = "PERSP", "HORIZONTAL", 36
    cz = (lo[2] + hi[2]) / 2
    mid = (hi[2] + mt + lo[2] - mb) / 2
    CAM.data.lens = 36 * (dist + lo[1]) / (w + 2 * mw)
    up = .10 * h                                                           # a little above the middle, kept upright by the lens
    CAM.location, CAM.rotation_euler = ((lo[0] + hi[0]) / 2, -dist, cz + up), (radians(90), 0, 0)
    CAM.data.shift_y = (mid - cz - up) / (w + 2 * mw)
    world(.22)
    s = h / .56
    L = [area((-1.3 * s, -2.0 * s, 1.75 * s), (0, 0, .5 * h), 1.1 * s, 95 * s * s, (1, .97, .92)),
         area((1.7 * s, -1.5 * s, .9 * s), (0, 0, .5 * h), 1.3 * s, 22 * s * s, (.93, .96, 1)),
         area((0, -.9 * s, 2.2 * s), (0, 0, .5 * h), 1.4 * s, 26 * s * s)]
    tri = sum(sum(len(p.vertices) - 2 for p in o.data.polygons) for o in meshes() if o.type == "MESH")
    print("RIG amp", item, "%d triangles with its words" % tri, flush=True)
    shoot("amp_" + item, W_, H_)
    shadow("amp_" + item, W_, H_, 0.0, 260)
    rec = {"picture": "amp_%s.png" % item, "shadow": "amp_%s_shadow.png" % item, "picturePx": [W_, H_], "sizeMm": [round(1000 * w), round(1000 * (hi[1] - lo[1])), round(1000 * h)], "pxPerMm": round(k / 1000, 4),
           "floorPx": round((hi[2] + mt - lo[2]) * k), "centrePx": round(W_ / 2)}
    p = os.path.join(OUT, "amps.json")
    doc = json.load(open(p)) if os.path.exists(p) else {}
    doc[item] = rec
    json.dump(doc, open(p, "w"), indent=1)
    for l in L:
        bpy.data.objects.remove(l)
    clear()


for what in WHAT:
    amp(what[4:]) if what.startswith("amp:") else board(what)
print("RIG finished", flush=True)

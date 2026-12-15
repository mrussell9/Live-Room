"""The built-in amp's page pictures in the equipment room (the owner, 2026-12-14): the same gear, framing and size as
art/amp_page.py's plates, but standing on the equipment room's rug with the room behind, "as if it's in the room, like if
you walked up to the amp", the room lightly out of focus.

    /Applications/Blender.app/Contents/MacOS/Blender -b --factory-startup -P art/amp_page_room.py -- <out dir> <job> [<job> ...]

Jobs are art/amp_page.py's (amp:<head>:<cab>, cab:<cab>, knobs:<style>, pack:<ship dir>, ...). What is different:
  - the room is art/stage/equipment.json's, built as art/stage_catalogue.py builds it (art/stage_study.py, art/lookdev.py),
    with its own lights and look; the page's stage, flat wall, wash and wall pool are not made. The page's key, fill and
    rims still light the gear (lights()), the room seen behind it from a render without them (render()), as bright against the room's exposure as against the page's, times PAGE_GEAR_LIGHT (.8; the cab plates PAGE_GEAR_LIGHT_CAB, .5)
  - the room is moved so the gear's place, PAGE_ROOM_AT (x, y on the rug; default -0.40, 4.90: the guitar rack behind
    the head), is the page's origin, so every position art/amp_page.py measures is unchanged; and lowered by the rug's
    height there (about 1 cm, measured), so the gear stands on the rug's pile (PAGE_ON_RUG=0: in it, as before)
  - the room's own objects named mic* are renamed room_mic* (job_cab removes everything named mic* after each crop)
  - a render waits while the band's installed app is running, rather than stopping
  - the camera is the page's (7 m off, the same lens and frame); what lies nearer it than PAGE_CLIP metres (the room's
    front wall) is not seen. A light depth of field, f/PAGE_FSTOP (default 2.8; the cab plates f/PAGE_FSTOP_CAB, 1.4), focused on the gear's front
  - the look is the room's as shipped: its Filmic view and exposure plus the 0.5 stop the shipped room was brightened
    by (art/brighten.py, stage.json "exposure"); no vignette (the compositor is the page's)
PAGE_SAMPLES (art/amp_page.py) as for the page; 128 is the room's own. Imports bpy: a build tool in art/, never in the app.
"""
import bpy, sys, os, json
import numpy as np
from mathutils import Vector, Matrix

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
argv = sys.argv[sys.argv.index("--") + 1:]
OUT = os.path.abspath(argv[0])
os.makedirs(OUT, exist_ok=True)

# ----------------------------------------------------------------------------- the equipment room (as art/stage_catalogue.py builds it)
MAPS = os.path.join(os.path.dirname(HERE), "build-art", "lookdev", "polyhaven")
os.environ.setdefault("LIVEROOM_AMPS", MAPS)
os.environ.setdefault("LIVEROOM_LOOKDEV", MAPS)
os.environ.update(LIVEROOM_BAND="empty", LIVEROOM_STUDY_BUILD_ONLY="1", LIVEROOM_STAGE_ROOM="equipment")
saved = sys.argv
sys.argv = [saved[0], "--", os.path.join(OUT, "tmp"), "128", "3000", "GPU"]
STUDY = {"__file__": os.path.join(HERE, "stage_study.py"), "__name__": "stage_study"}
exec(compile(open(STUDY["__file__"]).read(), STUDY["__file__"], "exec"), STUDY)
sys.argv = saved
import lookdev
PARTS = lookdev.apply.parts
for o in PARTS["overheads"] + PARTS["dressing"]:
    o.hide_render = True
sc = bpy.context.scene
VIEW = dict(transform=sc.view_settings.view_transform, look=sc.view_settings.look, exposure=sc.view_settings.exposure + 0.5,
            gamma=sc.view_settings.gamma)
for o in list(sc.objects):                   # the room's own camera is not the page's
    if o.type == "CAMERA":
        bpy.data.objects.remove(o, do_unlink=True)
AT = [float(v) for v in os.environ.get("PAGE_ROOM_AT", "-0.40,4.90").split(",")]
bpy.context.view_layer.update()
dg = bpy.context.evaluated_depsgraph_get()
tops = sorted(sc.ray_cast(dg, Vector((AT[0] + x, AT[1] + y, 1.0)), Vector((0, 0, -1)))[1].z
              for x in (-.40, -.20, 0, .20, .40) for y in (-.20, -.05, .10, .25))
RUG_TOP = tops[len(tops) // 2] if os.environ.get("PAGE_ON_RUG", "1") != "0" else 0.0
# the gear stands on the rug's pile, not in it (the rug is about 1 cm thick: the mic stand's foot and the cab's lower
# edge sank into it); the median of the rug's height under the gear's footprint
shift = Matrix.Translation((-AT[0], -AT[1], -RUG_TOP))
print("ROOM: the rug's top under the gear %.4f m (%.4f to %.4f); the room lowered by it" % (RUG_TOP, tops[0], tops[-1]), flush=True)
for o in sc.objects:
    if o.parent is None:
        o.matrix_world = shift @ o.matrix_world
for o in sc.objects:             # the room's own mics and stands: amp_page.job_cab takes everything named mic* for its mic
    if o.name.startswith("mic"):  # and removes it after each crop
        o.name = "room_" + o.name
print("ROOM: %d objects named mic* renamed room_mic*" % sum(o.name.startswith("room_mic") for o in sc.objects), flush=True)
bpy.context.view_layer.update()
ROOM = set(bpy.data.objects)
print("ROOM built: %d objects, moved so (%.2f, %.2f) is the origin; view %s / %s, exposure %.2f" % (len(ROOM), AT[0], AT[1], VIEW["transform"], VIEW["look"], VIEW["exposure"]), flush=True)

# ----------------------------------------------------------------------------- art/amp_page.py, its scene calls turned to the room
src = open(os.path.join(HERE, "amp_page.py")).read()
MARK = "started = time.time()\nfor j in JOBS:"
assert src.count(MARK) == 1
head, tail = src[:src.index(MARK)], src[src.index(MARK):]
head = head.replace('src = open(os.path.join(HERE, "render.py")).read().split("# ----------------------------------------------------------------------------- render setup")[0]',
                    'src = open(os.path.join(HERE, "render.py")).read().split("# ----------------------------------------------------------------------------- render setup")[0].replace("bpy.ops.wm.read_factory_settings(use_empty=True)", "")', 1)
assert "read_factory_settings(use_empty=True)\", \"\")" in head, "art/amp_page.py's render.py line moved"
P = {"__file__": os.path.join(HERE, "amp_page.py"), "__name__": "amp_page"}
exec(compile(head, P["__file__"], "exec"), P)

FSTOP = float(os.environ.get("PAGE_FSTOP", "2.8"))
FSTOP_CAB = float(os.environ.get("PAGE_FSTOP_CAB", "1.4"))          # (the cab plate's lens is half as long: the same blur behind)
CLIP = float(os.environ.get("PAGE_CLIP", "5.0"))
FOCUS = [7.0]


def clear():
    """Everything the page made goes; the room stays."""
    for o in list(bpy.data.objects):
        if o not in ROOM:
            bpy.data.objects.remove(o, do_unlink=True)
    PAGE_LIGHTS.clear()


def area(name, loc, aim, watts, size, kelvin, spread=None):
    """The page's extra lights are not made in the room: a light that gives none, so the job can still set its shape."""
    o = keep_area(name, loc, aim, watts, size, kelvin, spread)
    o.hide_render = True
    return o


def camera(loc, aim, width_m, centre=None):
    cam = keep_camera(loc, aim, width_m, centre)
    d = Vector(loc) - Vector(aim)
    # (looking straight down, the Pedals floor: from 1.2 m above the rug, below the room's ceiling and lamps)
    cam.data.clip_start = max(.1, d.length - 1.2) if abs(d.z) > abs(d.y) else CLIP
    FOCUS[0] = (Vector(aim) - Vector(loc)).y if centre is not None else (Vector(aim) - Vector(loc)).length
    return cam


def lights(target, size, **kw):
    """The page's key, fill and rims on the gear (in the room's light alone it was a dark brown shape: the panel read
    brown, the knobs lost), as a photographer brings them up to it; not its warm pool on the wall (the room's wall is
    the room's). Made as bright, against the room's exposure, as they are against the page's."""
    before = set(bpy.data.objects)
    kw["pool"] = 0.0
    keep_lights(target, size, **kw)
    k = 2.0 ** (P["EXPOSURE"][0] - VIEW["exposure"]) * (GEAR_LIGHT_CAB if is_cab() else GEAR_LIGHT)
    for o in bpy.data.objects:
        if o not in before and o.type == "LIGHT":
            o.hide_render = o.name.startswith("pool")         # (area() here makes every light dark: these are wanted)
            o.data.energy *= k
            if not o.hide_render:
                PAGE_LIGHTS.append(o)


PAGE_LIGHTS = []
MASK_SAMPLES = 16


def render(path, border=None, bloom=False, soft=False):
    """The gear in the page's light over the room in the room's own. The gear's key also lit the room behind it (Blender
    3.6 has no light linking), so three renders are put together: the whole scene with the gear's lights, the same with
    them off (the room as shipped), and the gear's own outline (the room a holdout, the gear in focus, so its edge is
    sharp); the gear (with a mic and its stand) from the first, everything else from the second. A lit lamp's crop and
    a transparent render (the knob strips) are rendered as they are."""
    sc_ = P["scene"]
    if PASS:
        return one_pass(path, border, bloom)
    if bloom or sc_.render.film_transparent:
        return keep_render(path, border, bloom, soft)
    base, ext = os.path.splitext(path)
    lights_ = list(PAGE_LIGHTS)
    t = keep_render(base + ".gear" + ext, border, False, False)
    for o in lights_:
        o.hide_render = True
    t += keep_render(base + ".room" + ext, border, False, False)
    for o in lights_:
        o.hide_render = False
    geo = [o for o in ROOM if o.type in ("MESH", "CURVE")]
    keep_samples, keep_dn = sc_.cycles.samples, sc_.cycles.use_denoising
    for o in geo:
        o.is_holdout = True
    sc_.render.film_transparent, sc_.cycles.samples, sc_.cycles.use_denoising = True, MASK_SAMPLES, False
    try:
        t += keep_render(base + ".mask" + ext, border, False, False)
    finally:
        for o in geo:
            o.is_holdout = False
        sc_.render.film_transparent, sc_.cycles.samples, sc_.cycles.use_denoising = False, keep_samples, keep_dn
    g, r_, m = (read(base + x + ext) for x in (".gear", ".room", ".mask"))
    a = m[..., 3:4]
    out = np.empty_like(g)
    out[..., :3] = g[..., :3] * a + r_[..., :3] * (1 - a)
    out[..., 3] = 1.0
    import pngio
    pngio.write(path, np.clip(np.round(out * 255), 0, 255).astype(np.uint8))
    if not os.environ.get("PAGE_KEEP_PASSES"):
        for x in (".gear", ".room", ".mask"):
            os.remove(base + x + ext)
    if soft:
        P["soften"](path)
    return round(t, 1)


# PAGE_PASS (the owner, 2026-12-14: one room behind every amp plate): only one pass of each plate.png, nothing else rendered
# (run it into a folder of its own, a copy of page.json in it). "room": the room alone, the gear hidden, without the
# gear's lights -> plate.shared_room.png (run on amp:plain:2x12: the amp plates' one background, art/amp_page_bg.py; the plain
# head's on the 2 x 12); "mask": the gear's outline of every picture that has a room behind it (plates, cards, thumbs,
# mic crops; not lit lamps or knob strips) -> <name>.mask.png, beside where the picture would go (art/amp_page_grade.py)
PASS = os.environ.get("PAGE_PASS", "")


def one_pass(path, border, bloom):
    sc_ = P["scene"]
    if bloom or sc_.render.film_transparent or (PASS == "room" and not path.endswith("plate.png")):
        return 0.0
    base, ext = os.path.splitext(path)
    if PASS == "mask" and os.path.exists(base + ".mask" + ext):
        return 0.0
    if PASS == "room":
        gear = [o for o in bpy.data.objects if o not in ROOM and o.type in ("MESH", "CURVE") and not o.hide_render]
        lights_ = list(PAGE_LIGHTS)
        for o in gear + lights_:
            o.hide_render = True
        try:
            return keep_render(base + ".shared_room" + ext, border, False, False)
        finally:
            for o in gear + lights_:
                o.hide_render = False
    geo = [o for o in ROOM if o.type in ("MESH", "CURVE")]
    keep_samples, keep_dn = sc_.cycles.samples, sc_.cycles.use_denoising
    for o in geo:
        o.is_holdout = True
    sc_.render.film_transparent, sc_.cycles.samples, sc_.cycles.use_denoising = True, MASK_SAMPLES, False
    try:
        return keep_render(base + ".mask" + ext, border, False, False)
    finally:
        for o in geo:
            o.is_holdout = False
        sc_.render.film_transparent, sc_.cycles.samples, sc_.cycles.use_denoising = False, keep_samples, keep_dn


def read(path):
    im = bpy.data.images.load(path)
    im.colorspace_settings.name = "Non-Color"
    w, h = im.size
    a = np.array(im.pixels[:], np.float32).reshape(h, w, im.channels)[::-1]
    bpy.data.images.remove(im)
    if a.shape[2] == 3:
        a = np.dstack([a, np.ones(a.shape[:2], np.float32)])
    return a


GEAR_LIGHT = float(os.environ.get("PAGE_GEAR_LIGHT", "0.8"))
GEAR_LIGHT_CAB = float(os.environ.get("PAGE_GEAR_LIGHT_CAB", "0.5"))       # (the cab page's exposure was 1.0 against the amp's .35)


def is_cab():
    return P["W"] != 2240                              # (job_cab's wide plate)


def setup_render():
    keep_setup()
    v = P["scene"].view_settings
    v.view_transform, v.look, v.exposure, v.gamma = VIEW["transform"], VIEW["look"], VIEW["exposure"], VIEW["gamma"]
    cam = P["scene"].camera
    if cam is not None:
        f = FSTOP_CAB if is_cab() else FSTOP
        cam.data.dof.use_dof = f > 0
        cam.data.dof.aperture_fstop = f or 8.0
        cam.data.dof.focus_distance = FOCUS[0]


def save_table():
    """Every amp and cab plate made here is marked "room": true (the page draws it edge to edge, no ground, no fade)."""
    for name, rec in P["TABLE"]["plates"].items():
        if name.startswith(("amp_", "cab_")):
            rec["room"] = True
    keep_save()


keep_area, keep_camera, keep_setup, keep_save, keep_lights, page_render = P["area"], P["camera"], P["setup_render"], P["save_table"], P["lights"], P["render"]


def room_stage(*a, **k):
    """The page's stage made (the Pedals scene moves its floor and changes its planks) but not seen: the room's rug is the
    floor (the owner, 2026-12-14: the Pedals floor is the equipment room's blue rug); the room's own world kept."""
    w = sc.world
    keep_stage(*a, **k)
    sc.world = w
    for n in ("stage_floor", "stage_back", "reflection_card"):
        o = bpy.data.objects.get(n)
        if o:
            o.hide_render = True


keep_stage = P["stage"]


def keep_render(*a):
    """amp_page.render, but it waits (rather than stops) while the band's installed app is running."""
    import time as _t
    if P["band_app_running"]():
        print("PAUSED: the band's app is running", flush=True)
        while P["band_app_running"]():
            _t.sleep(30)
        print("RESUMED", flush=True)
    return page_render(*a)


P.update(render=render, save_table=save_table, clear=clear, area=area, camera=camera, setup_render=setup_render, scene=sc,
         stage=room_stage, lights=lights, flat_wall=lambda *a, **k: None)
exec(compile(tail, P["__file__"], "exec"), P)

"""The still room's pictures (docs/stage-photoreal-plan.md section 10): the empty room, and every piece of gear in every
place, each lit by the room and with its own shadow, for the app to put together (Source/StageArt).

    /Applications/Blender.app/Contents/MacOS/Blender -b --factory-startup -P art/stage_catalogue.py -- <out dir> [samples] [scale] [GPU|CPU] [jobs...]

The room is the look study's (art/stage_study.py with no band: art/build_room.py on art/stage/study.json, then
art/lookdev.py), so what the owner approved is what is rendered; the home view is study.json's views.home_a. The gear
comes from art/stage_items.py's builders, its sources and licences from art/items.json. Jobs, in the order given:

    order               geometry only, no render: the draw order by depth, every lead's hidden end, the safe frame, and the
                        name tags' points -> checks/
    plate               plate.png (6000 x 3600), plate@75.png, plate.jpg: the empty room
    floor               the floor patch of each place (geometry only) -> floor/
    layer:<spot>=<item>[,<spot>=<item>...]   one item in one spot (beauty, shadow, hit mask) -> layers/<spot>/<item>.*
    pilot               what the bands five, eight and fullest need, and the plain amps
    place:<id>          everything that can stand at one place
    catalogue           everything in every place (about 295 pictures: a night on this Mac; ask first)
    truth:<band>        a band of study.json really in the room, beside the same band put together from plate and layers
    composite:<band>    only the second of the two
                        (LIVEROOM_STAGE_ROOM=equipment: the equipment room, art/stage/equipment.json, the same jobs)
    cutouts             the sidebar's small pictures of every kind of gear, 480 x 360 with alpha -> cutouts/ (run it alone)
    cutouts:nam         the same of the built-in amp's sixteen stacks (art/nam_amp.py)
    index               stage.json and credits.json from what is in <out dir>

Finished layers are skipped by pilot, place and catalogue, so a run can be stopped and started again. stage.json and
credits.json are written after every layer. Between pictures the run waits while the band's installed app is
running, or while someone who is measuring asks for quiet with a file (in_the_way). Everything that imports bpy stays in art/ (a build tool; never shipped with the app).
"""
import bpy, sys, os, json, math, re, time, subprocess, resource
import numpy as np
from math import radians, cos
from mathutils import Vector

HERE = os.path.dirname(os.path.abspath(__file__))
REPO = os.path.dirname(HERE)
sys.path.insert(0, HERE)
import pngio

argv = sys.argv[sys.argv.index("--") + 1:]
OUT = os.path.abspath(argv[0])
SAMPLES = int(argv[1]) if len(argv) > 1 else 96
SCALE = float(argv[2]) if len(argv) > 2 else 1.0
DEVICE = argv[3] if len(argv) > 3 else "GPU"
JOBS = argv[4:] or ["index"]
for sub in ("layers", "checks", "truth", "tmp", "floor"):
    os.makedirs(os.path.join(OUT, sub), exist_ok=True)
TMP = os.path.join(OUT, "tmp")

# ----------------------------------------------------------------------------- the room (art/stage_study.py, no band)
MAPS = os.path.join(REPO, "build-art", "lookdev", "polyhaven")
os.environ.setdefault("LIVEROOM_AMPS", MAPS)
os.environ.setdefault("LIVEROOM_LOOKDEV", MAPS)
os.environ.update(LIVEROOM_BAND="empty", LIVEROOM_STUDY_BUILD_ONLY="1")
saved = sys.argv
sys.argv = [saved[0], "--", TMP, str(SAMPLES), "3000", DEVICE]
STUDY = {"__file__": os.path.join(HERE, "stage_study.py"), "__name__": "stage_study"}
exec(compile(open(STUDY["__file__"]).read(), STUDY["__file__"], "exec"), STUDY)
sys.argv = saved
import lookdev, pedals
scene, R, B, G, TURNS = STUDY["scene"], STUDY["R"], STUDY["B"], STUDY["G"], STUDY["TURNS"]
RS, SPOT, builder, group, ITEMS, ITEM = G["RS"], B["SPOT"], G["builder"], G["group"], G["ITEMS"], G["ITEM"]
PARTS = lookdev.apply.parts

# The Solo and Small rooms (docs/rooms-plan.md 3.5, step A2): a room file with "places" is furnished by art/solo_room.py
# (its walls, light, and the builders of its storage area and stools), as art/solo_mockup.py does for the approved
# mock-ups; its "catalogue" block names the view and the safe frame of the catalogue (and whether the plate has depth of
# field: not, so the plate and the layers agree). Its pieces: every place's own as in the Big room, plus the stool at a
# guitar or bass place and the storage spots (rooms-plan 12.1): store.rack (the frame), store.rack1..n, store.wall1..k,
# store.cases.
NEW_ROOM = bool(R.get("places"))
# A3 (2026-12-16): the Big room's storage area and stools, as new layers over the plate that is there: a room file with
# "storage" is furnished by art/solo_room.py too (its own walls and light kept: no "mockup" block), and its "stools"
# block (the Big room has no "places") names the stool spots.
STORE = bool(R.get("storage"))
STOOLS = {k: v for k, v in ((R.get("places") or {}).get("stools") or R.get("stools") or {}).items() if k != "note"}
CAT = R.get("catalogue", {})
FURNISHED = None
if NEW_ROOM or STORE:
    import solo_room
    FURNISHED = solo_room.furnish(B, G, scene, {})
    for o in bpy.data.objects if NEW_ROOM else []:    # the overheads' leads ran to the live room's stage box: off
        if o.name.startswith("lead_overhead"):
            o.hide_render = True


# ----------------------------------------------------------------------------- the camera and the master
# The approved view is views.home_a. The master keeps its position, direction and scale and adds a margin all round, so
# the lens is 17 mm x 3840 / 6000. SAFE is what every window shows whole: the approved width, and the height of it that
# a 1440 x 900 window shows, so there the room is exactly the approved picture.
HOME = R["views"][CAT.get("view", "home_a")]
MW, MH = R["master"]
SAFE = CAT.get("safe", R["safe"])
DOF = bool(HOME.get("fstop")) and CAT.get("dof", True)
VIEW_W, VIEW_H = SAFE[2], SAFE[2] * 0.6                       # the approved frame, in master pixels
W, H = MASTER_W, MASTER_H = round(MW * SCALE), round(MH * SCALE)
r = scene.render
cam = scene.camera
cam.location = HOME["pos"]
cam.rotation_euler = (radians(90 + HOME["pitch"]), 0, radians(HOME["heading"]))
cam.data.lens, cam.data.sensor_width, cam.data.sensor_fit = HOME["lens"] * VIEW_W / MW, 36.0, "HORIZONTAL"
cam.data.clip_start = HOME.get("clip", 0.05)                  # (the Solo room's view is from behind the front wall: cut away)
cam.data.dof.use_dof = False                                  # (at 17 mm and this distance it was under a pixel)
if DOF:                                         # the equipment room behind the gear is out of focus (render(): not the gear itself)
    lookdev.per_view(scene, cam, HOME)
bpy.context.view_layer.update()
CAM_POS, CAM_ROT = Vector(HOME["pos"]), cam.rotation_euler.to_matrix()
FOCAL = cam.data.lens / 36.0 * MW * SCALE                     # pixels
FORWARD = (CAM_ROT @ Vector((0, 0, -1))).normalized()
scene.cycles.samples = SAMPLES
scene.cycles.seed = 0

# the kit's overheads stand with the kit, the drummer's glass nowhere: both out of the empty room
for o in PARTS["overheads"] + PARTS["dressing"]:
    o.hide_render = True
OVERHEADS = [o for o in PARTS["overheads"] if o.type in ("MESH", "CURVE")]
room_parts = [o for o in scene.objects if o.type in ("MESH", "CURVE") and not o.hide_render]
FLOOR_SPOTS = ("stand", "amp", "board", "mic", "keys")
PLACES = {st["id"]: st for st in R["stations"]}


def project(p):
    c = CAM_ROT.transposed() @ (Vector(p) - CAM_POS)
    return W / 2 + FOCAL * c.x / -c.z, H / 2 - FOCAL * c.y / -c.z


def depth(p):
    return (Vector(p) - CAM_POS).dot(FORWARD)


# ----------------------------------------------------------------------------- the app's places (Source/StagePlaces.cpp)
def app_places():
    """The app's table of places for this room, read from its source, so the index cannot say something else."""
    if R["id"] == "equipment-room":       # not the app's places: the player's own, nobody is seated in them (equipment.json)
        return [(st["id"], st["name"], st["id"]) for st in R["stations"]], {}
    src_ = open(os.path.join(REPO, "Source", "StagePlaces.cpp")).read()
    want = (R.get("places") or {}).get("room", "woodroom-b")
    body = next(b for b in re.split(r"\nPlan make\w+\(\)", src_) if 'p.roomId = "%s"' % want in b)
    body = body[:body.index("return p;")]
    rows = re.findall(r'\{ "(\w+)",\s*"([^"]+)",\s*(?:\{[^}]*\}|\w+),\s*"(\w+)",\s*(?:"[^"]*"|\{\})\s*\}', body)
    prefer = {}
    for stmt in body.split(";"):                  # (p.drums = p.guitar = ... = StringArray { "solo" } names several at once)
        for key in re.findall(r"p\.(drums|guitar|bass|keys|vocals)\s*=", stmt):
            prefer[key] = re.findall(r'"(\w+)"', stmt[stmt.rindex("="):])
    assert len(rows) == len(PLACES) and {a for _, _, a in rows} == set(PLACES) and len(prefer) == 5, (rows, prefer)
    if R.get("places"):                           # and the room file's own table, which the code was copied from
        assert sorted((i, n) for i, n, _ in rows) == sorted((st["id"], st["name"]) for st in R["places"]["stations"]), rows   # (the code's rows may be listed in another order)
        assert prefer == R["places"]["prefer"], prefer
    return rows, prefer


APP_PLACES, PREFER = app_places()
APP_ID = {art: app for app, _, art in APP_PLACES}
APP_ID["store"] = "store"                     # the storage area: not a place, its spots' station (rooms-plan 12.1)


# ----------------------------------------------------------------------------- spots, items and what goes with what
def lead_for(amp):
    """The lead picture that belongs to an amp picture (stage.json "leads"): the amps' input sockets differ."""
    a = amp.split("_")
    if a[0] == "nam" and len(a) == 3:      # the built-in amp's stacks: the bass head is deeper, so its input stands further forward
        return "lead_nam_" + ("bass_" if a[1] == "bass" else "") + a[2]
    return {"toneking": "lead_toneking", "nolly": "lead_nolly_" + a[1], "darkglass": "lead_darkglass_" + a[1]}.get(a[0])


def spots():
    """Every spot, the study's and the boards' and leads': id -> (place, kind, depth)."""
    out = {}
    for k, s in SPOT.items():
        out[k] = (s["station"], s["kind"], depth(s["pos"]))
    for p, st in PLACES.items():
        if p + ".stand" not in SPOT:
            continue
        pos, _ = pedals.board_pose(SPOT[p + ".stand"], R.get("boards", {}).get(p))
        out[p + ".board"] = (p, "board", depth((*pos, 0.0)))
        out[p + ".lead"] = (p, "lead", (out[p + ".amp"][2] + out[p + ".stand"][2]) / 2)
    for p, s in STOOLS.items():
        out[p + ".stool"] = (p, "stool", depth((*s["pos"], 0.0)))
    if STORE:
        ri = STORE_RACK
        for k, pos in enumerate(ri["slots"]):
            out["store.rack%d" % (k + 1)] = ("store", "rack", depth(pos))
        # the frame under every instrument on it (where it is in front of one, the instrument's picture is cut by it)
        out["store.rack"] = ("store", "rackframe", max(depth(pos) for pos in ri["slots"]) + 0.01)
        for k, ((x, y), _) in enumerate(FURNISHED["walls"]):
            out["store.wall%d" % (k + 1)] = ("store", "wall", depth((x, y, 0.5)))
        if R.get("storage", {}).get("cases"):
            out["store.cases"] = ("store", "cases", depth((*R["storage"]["cases"]["pos"], 0.4)))
    return out


def under(o, prefix):
    while o is not None:
        if o.name.startswith(prefix):
            return True
        o = o.parent
    return False


STORE_RACK = None
if STORE:         # the rack once, empty: where its slots are; and every instrument's model loaded (kept hidden, solo_source_*)
    _before = set(bpy.data.objects)
    FURNISHED["rack"]([None] * FURNISHED["slots"])
    for o in [o for o in bpy.data.objects if o not in _before and not under(o, "solo_source_")]:
        bpy.data.objects.remove(o, do_unlink=True)
    FURNISHED["forget"]()
    STORE_RACK = dict(FURNISHED["rack_info"])
    print("STORAGE rack %.2f m, %d slots %.3f apart" % (STORE_RACK["length"], len(STORE_RACK["slots"]), STORE_RACK["pitch"]), flush=True)


SPOTS = spots()
ORDER = {k: (i + 1) * 10 for i, k in enumerate(sorted(SPOTS, key=lambda k: -SPOTS[k][2]))}      # far first: drawn first
# A3: the draw order the order job chose from where the shapes really overlap (checks/order.json), when it has every spot
_solved = os.path.join(OUT, "checks", "order.json")
if os.path.exists(_solved) and os.environ.get("LIVEROOM_DEPTH_ORDER") != "1":
    _o = json.load(open(_solved))["order"]
    if set(SPOTS) <= set(_o):
        ORDER = {k: _o[k] for k in SPOTS}
        print("ORDER from checks/order.json", flush=True)
for p in PLACES:
    if p + ".lead" in ORDER:
        assert ORDER[p + ".amp"] < ORDER[p + ".lead"] < ORDER[p + ".stand"] < ORDER[p + ".board"], p


STORE_ITEMS = {"rackframe": ["rack"], "rack": ["strat", "lespaul", "es335", "acoustic", "pbass", "pjbass"], "wall": ["keys"],
               "cases": ["drum_cases"], "stool": ["stool"]}


def items_for(spot):
    kind = SPOTS[spot][1]
    if kind in STORE_ITEMS:
        return STORE_ITEMS[kind]
    out = [i["id"] for i in ITEMS["items"] if i["kind"] == kind]
    keep = CAT.get("items", {}).get(kind)            # a room's catalogue may offer fewer (the new rooms: the generic gear first)
    return [i for i in out if i.startswith(tuple(keep))] if keep else out


def band_items(name):
    """A band of study.json as spot -> item, with each amp's board and leads, under the catalogue's names."""
    out = {}
    for spot, item in R["bands"][name].items():
        if item.startswith("darkglass_"):
            out[spot.split(".")[0] + ".board"] = "board_darkglass_" + item.split("_")[2]
            item = "_".join(item.split("_")[:2])
        elif spot.endswith(".amp"):
            out[spot.split(".")[0] + ".board"] = "board_" + item.split("_")[0]
        out[spot] = item
        if spot.endswith(".amp"):
            out[spot.split(".")[0] + ".lead"] = lead_for(item)
    return out


# ----------------------------------------------------------------------------- building an item at a spot
_load = RS["models"].load
LOADED = set()                                                # materials and pictures that came with a model


def load_counted(name, parent=None):
    before = {d for c in (bpy.data.materials, bpy.data.images) for d in c}
    out = _load(name, parent)
    LOADED.update(d.name for c in (bpy.data.materials, bpy.data.images) for d in c if d not in before)
    return out


RS["models"].load = load_counted


def build_rig(spot, item):
    """The item itself, at its spot and turned as people leave it (the same few degrees in every picture)."""
    s = SPOT[spot]
    with group("%s_%s" % (spot, item), tuple(s["pos"]), (0, 0, radians(s.get("yaw", 0) + TURNS[spot]))) as top:
        builder(item)()
    bpy.context.view_layer.update()
    return top


def build_chain(place, plugin, amp_top, keep):
    """The place's board and the leads instrument -> board -> amp. keep: "board" (the board with the leads' last
    stretch on it), "lead" (the rest of the leads) or None (all of it, for the truth pictures)."""
    s = SPOT[place + ".stand"]
    with group("jack_" + place, tuple(s["pos"]), (0, 0, radians(s.get("yaw", 0) + TURNS[place + ".stand"]))) as stand:
        with group("stand_jack", (0, -0.085, 0)):
            with group("guitar", (0, -0.01, 0.2), (radians(-9), 0, 0)):     # (guitar_on_stand's holder)
                pass
    bpy.context.view_layer.update()
    jack = pedals.guitar_jack(RS, stand, "any")
    pos, yaw = pedals.board_pose(s, R.get("boards", {}).get(place))
    before = set(bpy.data.objects)
    chain, leads = pedals.place_board(RS, plugin, pos, yaw, amp=amp_top, guitar=jack, stand=s, seed=len(place),
                                      amp_via=R.get("boards", {}).get(place, {}).get("ampVia"))
    if keep is None:
        return
    first, last = pedals.jack_of(chain[0][0])[0], pedals.jack_of(chain[-1][1])[0]
    amp_lead = next(o for o in leads if o.name.startswith("lead_amp"))
    in_lead = next(o for o in leads if o.name.startswith("lead_in"))
    plugs = [o for o in bpy.data.objects if o not in before and o.name.startswith("plug") and o.parent is None]
    near = lambda o, j: (sum((o.matrix_world @ Vector(c) for c in o.bound_box), Vector()) / 8 - j).length < 0.06
    far_end = [o for o in plugs if not near(o, first) and not near(o, last)
               and min((sum((o.matrix_world @ Vector(c) for c in o.bound_box), Vector()) / 8 - Vector(e)).length
                       for e in (jack.matrix_world.translation, pedals.jack_of([x for x in amp_top.children_recursive if x.name.startswith("amp_input")][0])[0])) < 0.06]
    pedals.split_lead(amp_lead, last, keep)
    pedals.split_lead(in_lead, first, keep)
    for o in set(bpy.data.objects) - before:
        mine = o in (amp_lead, in_lead) or o in far_end
        if o.type in ("MESH", "CURVE") and ((keep == "lead" and not mine) or (keep == "board" and o in far_end)):
            o.hide_render = True
    bpy.context.view_layer.update()


def place_item(spot, item, whole=False):
    """Builds an item at its spot. Returns (what is seen, everything made, what only cuts it). whole: leads unsplit."""
    before = set(bpy.data.objects)
    place, kind, _ = SPOTS[spot]
    cutters = []
    if kind in STORE_ITEMS:
        return place_stored(spot, kind, item, before)
    if kind in ("board", "lead"):
        amp = {"board_toneking": "toneking_cream", "board_nolly": "nolly_crunch_crunch", "lead_toneking": "toneking_cream"}.get(item)
        if item.startswith(("nam_board_", "lead_nam_")):        # the built-in amp's loose pedals: one lead whatever the count (art/nam_board.py)
            amp = "nam_plain_2x12" if kind == "board" else "nam_%s_%s" % ("bass" if "_bass_" in item else "plain", item.split("_")[-1])
            plugin = "nam:" + (item.split("_")[-1] if kind == "board" else "4")
        else:
            if amp is None:
                amp = "nolly_%s_crunch" % item.split("_")[2] if item.startswith("lead_nolly") else "darkglass_" + (item.split("_")[2] if kind == "lead" else "2x10")
            plugin = amp.split("_")[0]
            if plugin == "darkglass":
                plugin += ":" + (item.split("_")[2] if kind == "board" else "b7k")
        amp_top = build_rig(place + ".amp", amp)
        amp_parts = [o for o in amp_top.children_recursive if o.type in ("MESH", "CURVE")]
        build_chain(place, plugin, amp_top, kind)
        if kind == "lead":
            cutters = [o for o in amp_parts if not o.hide_render]
        else:
            for o in amp_parts:
                o.hide_render = True
    else:
        top = build_rig(spot, item)
        if kind == "kit":
            STUDY["bronze_cymbals"]([o for o in bpy.data.objects if o not in before])
        elif spot in ("v1.mic", "v2.mic"):
            PARTS["mic_leads"](place, top)
        elif spot == "k1.keys":
            PARTS["keys_lead"](top)
    lookdev.strip_logos()
    bpy.context.view_layer.update()
    new = [o for o in bpy.data.objects if o not in before]
    seen = [o for o in new if o.type in ("MESH", "CURVE") and not o.hide_render and o not in cutters]
    if kind == "kit":
        for o in OVERHEADS:
            o.hide_render = False
        seen += OVERHEADS
    return seen, new, cutters


def place_stored(spot, kind, item, before):
    """A storage piece or a stool (art/solo_room.py's builders). A rack slot's instrument is cut by the frame where the
    frame is in front of it (the frame is drawn under it, as its own picture); the frame's yokes stand where an empty
    slot's would."""
    if kind == "rackframe":
        FURNISHED["rack"]([None] * FURNISHED["slots"])
    elif kind == "rack":
        models = [None] * FURNISHED["slots"]
        models[int(spot[len("store.rack"):]) - 1] = item
        FURNISHED["rack"](models)
    elif kind == "wall":
        FURNISHED["keys"](int(spot[len("store.wall"):]) - 1)
    elif kind == "cases":
        FURNISHED["cases"]()
    elif kind == "stool":
        st = PLACES[spot.split(".")[0]]
        # checked against everything that can stand at its place with a guitar on the stand (A3; A2 held it against the
        # stand alone): the stand, the amp and the microphone; not the keyboard or the kit, which are another oneOf
        assert FURNISHED["stool"](st, {x["id"] for x in st["spots"] if x["kind"] in ("stand", "amp", "mic")}), spot
    FURNISHED["forget"]()
    lookdev.strip_logos()
    bpy.context.view_layer.update()
    new = [o for o in bpy.data.objects if o not in before and not under(o, "solo_source_")]
    cutters = [o for o in new if o.type in ("MESH", "CURVE") and not o.hide_render and not under(o, "solo_rack_slot")] if kind == "rack" else []
    seen = [o for o in new if o.type in ("MESH", "CURVE") and not o.hide_render and o not in cutters]
    return seen, new, cutters


def remove_item(made):
    for o in made[0]:
        if o in OVERHEADS:
            o.hide_render = True
            o.visible_camera = o.visible_transmission = True
    for o in made[1]:
        bpy.data.objects.remove(o, do_unlink=True)
    # what a model brought with it goes; what our own builders made stays (they keep hold of it)
    for c in (bpy.data.materials, bpy.data.images, bpy.data.node_groups, bpy.data.textures, bpy.data.fonts):
        for d in c:
            d.use_fake_user = d.name not in LOADED
    bpy.data.orphans_purge(do_local_ids=True, do_linked_ids=True, do_recursive=True)


# ----------------------------------------------------------------------------- the machine
QUIET = [os.path.join(OUT, "PAUSE")] + [f for f in [os.environ.get("LIVEROOM_QUIET_FILE")] if f]


def in_the_way():
    """Why a render must wait: the band's installed app is running, or someone who is measuring sound, speed or memory
    asks for quiet with a file (LIVEROOM_QUIET_FILE, or <out>/PAUSE). Test copies (build-drums) may run beside a render."""
    lines = subprocess.run(["ps", "-axo", "comm"], capture_output=True, text=True).stdout.splitlines()
    return [l for l in lines if l.strip().endswith("/Contents/MacOS/Live Room") and "/build-drums/" not in l] + [f for f in QUIET if os.path.exists(f)]


TIMES, PAUSES = [], []


def machine_state():
    """Thermal and memory state, read without sudo: pmset's thermal notes and the kernel's pressure level (1 normal, 2 warn, 4 critical)."""
    therm = subprocess.run(["pmset", "-g", "therm"], capture_output=True, text=True).stdout
    therm = "; ".join(l.strip() for l in therm.splitlines() if l.strip() and "No " not in l) or "no thermal or performance warning"
    level = subprocess.run(["sysctl", "-n", "kern.memorystatus_vm_pressure_level"], capture_output=True, text=True).stdout.strip()
    return therm, int(level or 0)


def wait_for_quiet():
    """Pauses the run between pictures while something is in the way. The app is never touched."""
    why = in_the_way()
    if not why:
        return
    t = time.time()
    print("PAUSED %s: %s" % (time.strftime("%H:%M:%S"), why[0]), flush=True)
    while in_the_way():
        time.sleep(15)
    print("RESUMED %s after %.0f s" % (time.strftime("%H:%M:%S"), time.time() - t), flush=True)
    PAUSES.append(dict(at=time.strftime("%Y-%m-%d %H:%M:%S"), seconds=round(time.time() - t)))


# ----------------------------------------------------------------------------- rendering
VIGNETTE = None


def load(path, remove=True):
    im = bpy.data.images.load(path)
    im.colorspace_settings.name = "Non-Color"
    w, h = im.size
    c = im.channels
    a = np.empty(w * h * c, dtype=np.float32)
    im.pixels.foreach_get(a)
    bpy.data.images.remove(im)
    if remove:
        os.remove(path)
    return a.reshape(h, w, c)[::-1]


def vignette():
    """The look's vignette (art/lookdev.py's compositor) for the whole master: taken once from the approved frame, whose
    corners it darkens, and carried on past that frame's edges at its edge values. Then the compositor multiplies each
    render, whole or a crop, by its own part of it, before the colour transform as the look does."""
    global VIGNETTE
    ct = scene.node_tree
    n = {x.bl_idname: x for x in ct.nodes}
    mr, co, rl, mx = (n["CompositorNode" + k] for k in ("MapRange", "Composite", "RLayers", "MixRGB"))
    ct.links.new(mr.outputs["Value"], co.inputs["Image"])
    r.resolution_x, r.resolution_y, r.use_border, scene.cycles.samples = 960, 576, False, 1
    r.image_settings.file_format, r.image_settings.color_mode, r.image_settings.color_depth = "OPEN_EXR", "RGB", "32"
    bpy.ops.render.render()
    f = os.path.join(TMP, "vignette.exr")
    bpy.data.images["Render Result"].save_render(f)
    a = load(f)[..., 0]
    scene.cycles.samples = SAMPLES
    r.resolution_x, r.resolution_y = W, H
    px = np.clip(((np.arange(W) + 0.5) / SCALE - MW / 2) / VIEW_W + 0.5, 0, 1) * 960 - 0.5
    py = np.clip(((np.arange(H) + 0.5) / SCALE - MH / 2) / VIEW_H + 0.5, 0, 1) * 576 - 0.5
    rows = np.stack([np.interp(px, np.arange(960), row) for row in a])
    i0 = np.clip(np.floor(py).astype(int), 0, 574)
    t = np.clip(py - i0, 0, 1)[:, None]
    VIGNETTE = (rows[i0] * (1 - t) + rows[i0 + 1] * t).astype(np.float32)
    for k in ("EllipseMask", "Blur", "MapRange"):
        ct.nodes.remove(n["CompositorNode" + k])
    im = ct.nodes.new("CompositorNodeImage")
    im.name = "vignette"
    ct.links.new(im.outputs["Image"], mx.inputs[2])
    ct.links.new(mx.outputs["Image"], co.inputs["Image"])
    print("VIGNETTE %.3f in the middle, %.3f at the approved frame's corner" % (VIGNETTE[H // 2, W // 2], VIGNETTE[round((MH - VIEW_H) / 2 * SCALE), round((MW - VIEW_W) / 2 * SCALE)]), flush=True)


def render(path, box=None, transparent=False, mode="RGB", depth="8", label="", half=False):
    """One picture, whole or the crop `box` of it. half: at half the size (box in those pixels)."""
    wait_for_quiet()
    if VIGNETTE is None:
        vignette()
    W, H = (MASTER_W // 2, MASTER_H // 2) if half else (MASTER_W, MASTER_H)
    r.resolution_x, r.resolution_y = W, H
    r.film_transparent = transparent
    cam.data.dof.use_dof = DOF and not transparent
    if box is None:
        r.use_border = False
        x, y, w, h = 0, 0, W, H
    else:
        x, y, w, h = box
        r.use_border = r.use_crop_to_border = True
        # Blender truncates border edges to pixels: a quarter-pixel bias keeps them exact (checked by the bordertest job)
        r.border_min_x, r.border_max_x = (x + 0.25) / W, min(1.0, (x + w + 0.25) / W)
        r.border_min_y, r.border_max_y = (H - y - h + 0.25) / H, min(1.0, (H - y + 0.25) / H)
    vig = bpy.data.images.new("vignette", w, h, float_buffer=True)
    vig.colorspace_settings.name = "Non-Color"
    v = np.ones((h, w, 4), np.float32)
    v[..., :3] = (VIGNETTE[1::2, 1::2] if half else VIGNETTE)[y:y + h, x:x + w, None]
    vig.pixels.foreach_set(v[::-1].ravel())
    vig.pack()
    scene.node_tree.nodes["vignette"].image = vig
    s = r.image_settings
    s.file_format, s.color_mode, s.color_depth, s.compression = "PNG", mode, depth, 15
    t = time.time()
    bpy.ops.render.render()
    sec = time.time() - t
    bpy.data.images["Render Result"].save_render(path)
    scene.node_tree.nodes["vignette"].image = None
    bpy.data.images.remove(vig)
    got = bpy.data.images.load(path)
    size = tuple(got.size)
    bpy.data.images.remove(got)
    assert size == (w, h), "render %s came out %s" % (box, size)
    TIMES.append(dict(label=label, seconds=round(sec, 2), box=box, pixels=w * h, samples=SAMPLES))
    print("RENDERED %-34s %7.2f s  %s" % (label, sec, box), flush=True)
    return path


def u8(a):
    return np.clip(np.round(a * 255.0), 0, 255).astype(np.uint8)


def lum(a):
    return a[..., 0] * 0.2126 + a[..., 1] * 0.7152 + a[..., 2] * 0.0722


def box_of(points, pad):
    xs, ys = zip(*points)
    x0, y0 = min(W - 1, max(0, int(math.floor(min(xs) - pad)))), min(H - 1, max(0, int(math.floor(min(ys) - pad))))
    x1, y1 = max(x0 + 1, min(W, int(math.ceil(max(xs) + pad)))), max(y0 + 1, min(H, int(math.ceil(max(ys) + pad))))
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
    c = np.cumsum(np.cumsum(np.pad(a.astype(np.float64), ((k + 1, k), (k + 1, k)), mode="edge"), 0), 1)
    n = 2 * k + 1
    return (c[n:, n:] - c[:-n, n:] - c[n:, :-n] + c[:-n, :-n]) / (n * n)


def twice(a):
    """A picture at double size, between its pixels' centres: shadows on the floor are soft, so they are rendered at half."""
    for axis in (0, 1):
        n = a.shape[axis]
        p = np.clip((np.arange(2 * n) + 0.5) / 2 - 0.5, 0, n - 1)
        i = np.minimum(p.astype(int), n - 2)
        t = (p - i).reshape([-1, 1] if axis == 0 else [1, -1])
        a = np.take(a, i, axis) * (1 - t) + np.take(a, i + 1, axis) * t
    return a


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


def world_bounds(geom):
    pts = [o.matrix_world @ Vector(c) for o in geom for c in o.bound_box]
    return (Vector([min(p[i] for p in pts) for i in range(3)]), Vector([max(p[i] for p in pts) for i in range(3)]))


def outline_points(geom):
    """Every object's own box, in the picture: tighter than one box round them all (a lead is long and thin)."""
    return [project(o.matrix_world @ Vector(c)) for o in geom for c in o.bound_box]


# ----------------------------------------------------------------------------- the plate and the layers
PLATE = None


def plate_pixels():
    global PLATE
    if PLATE is None:
        PLATE = load(os.path.join(OUT, "plate16.png"), remove=False)[..., :3]
    return PLATE


BARE = None


def bare_room():
    """The empty room at half size, rendered once: what every shadow picture is divided by."""
    global BARE
    if BARE is None:
        path = os.path.join(OUT, "bare16.png")
        if not os.path.exists(path):
            render(path, mode="RGB", depth="16", label="bare room", half=True)
        BARE = load(path, remove=False)[..., :3]
    return BARE


def smaller(a, w, h):
    """A picture scaled down with a Lanczos filter, the way the app would otherwise do it at every window size."""
    def along(a, n):
        m = a.shape[0]
        k = m / n
        c = (np.arange(n) + 0.5) * k - 0.5
        idx = np.floor(c).astype(int)[:, None] + np.arange(-math.ceil(3 * k), math.ceil(3 * k) + 1)[None]
        d = (idx - c[:, None]) / k
        wt = np.where(np.abs(d) < 3, np.sinc(d) * np.sinc(d / 3), 0)
        wt /= wt.sum(1, keepdims=True)
        idx = np.clip(idx, 0, m - 1)
        out = np.zeros((n,) + a.shape[1:], np.float32)
        for j in range(idx.shape[1]):
            out += a[idx[:, j]] * wt[:, j].astype(np.float32).reshape(-1, *([1] * (a.ndim - 1)))
        return out
    return np.clip(along(along(a, h).transpose(1, 0, 2), w).transpose(1, 0, 2), 0, 1)


def job_plate():
    global PLATE
    p16 = os.path.join(OUT, "plate16.png")
    if os.path.exists(p16):
        print("PLATE exists: kept")
    else:
        render(p16, mode="RGB", depth="16", label="plate")
        res, s = bpy.data.images["Render Result"], r.image_settings
        s.file_format, s.quality, s.color_depth = "JPEG", 90, "8"
        res.save_render(os.path.join(OUT, "plate.jpg"))
        PLATE = None
    a = plate_pixels()
    pngio.write(os.path.join(OUT, "plate.png"), u8(a))
    pngio.write(os.path.join(OUT, "plate@75.png"), u8(smaller(a, W * 3 // 4, H * 3 // 4)))


def layer_path(spot, item):
    folder = os.path.join(OUT, "layers", spot)
    os.makedirs(folder, exist_ok=True)
    return os.path.join(folder, item)


SEEN = None
WALLS = ((2, -1, 0.0), (2, 1, R["room"]["height"]), (0, -1, 0.1 - R["room"]["width"] / 2), (0, 1, R["room"]["width"] / 2 - 0.1), (1, 1, R["room"]["depth"]))


def near_item(bx, lo, hi, reach, front):
    """1 where what the camera sees of the empty room lies near the item, fading to 0 at its reach: the floor, and a wall
    beside it, take its shadow; far walls, lamps and glass the item happens to change do not."""
    global SEEN
    if SEEN is None:                                           # the room's depth at a quarter of the master, once
        SEEN = pedals.depth_map(cam, room_parts, (W // 4, H // 4))
    rot, c = np.array(CAM_ROT), np.array(CAM_POS)
    x0, y0, w, h = bx
    px, py = np.meshgrid(np.arange(x0, x0 + w) + 0.5, np.arange(y0, y0 + h) + 0.5)
    far = SEEN[np.minimum(py.astype(int) // 4, SEEN.shape[0] - 1), np.minimum(px.astype(int) // 4, SEEN.shape[1] - 1)]
    d = np.stack([(px - W / 2) / FOCAL, -(py - H / 2) / FOCAL, -np.ones_like(px)], -1) @ rot.T
    # what reaches past the camera (the floor, the nearest wall boards) is not in the depth: never farther than the room's own box
    with np.errstate(divide="ignore", invalid="ignore"):
        walls = [np.where(d[..., a] * s_ > 1e-6, (v - c[a]) / d[..., a], np.inf) for a, s_, v in WALLS]
    far = np.minimum(far, np.minimum.reduce(walls))
    P = c + d * far[..., None]
    out = np.zeros(px.shape)
    for axis, low, high in ((0, reach, reach), (1, front, reach), (2, 1.0, 0.35 * reach + 0.05)):
        out = np.hypot(out, np.maximum((lo[axis] - P[..., axis]) / low, (P[..., axis] - hi[axis]) / high).clip(0))
    u = np.clip((1.0 - out) / 0.3, 0, 1)
    return (u * u * (3 - 2 * u)).astype(np.float32)


def joined(alpha, own, bs=4):
    """1 where the picture hangs together with the item itself (own), 0 on specks of veil apart from it, such as on the
    chrome of a thing in the background: the app's outline would ring them."""
    h, w = alpha.shape
    H4, W4 = -(-h // bs), -(-w // bs)
    grid = lambda a, lim: np.pad(a > lim, ((0, H4 * bs - h), (0, W4 * bs - w))).reshape(H4, bs, W4, bs).any((1, 3))
    on, keep = grid(alpha, 4 / 255), grid(own, 0.5)
    while True:
        k = np.pad(keep, 1)
        grown = on & (k[1:-1, 1:-1] | k[:-2, 1:-1] | k[2:, 1:-1] | k[1:-1, :-2] | k[1:-1, 2:]) | keep
        if (grown == keep).all():
            return np.repeat(np.repeat(keep, bs, 0), bs, 1)[:h, :w]
        keep = grown


def warm_shadow(base, b8, item_box, box, lit, bare, dark):
    """A shadow picture is one grey, but in the kit's shade the lamps' white goes and the warm light stays: in grey the
    red rug under it turns a murky green. What the grey takes too much of, colour by colour, is put back as a thin veil
    in the kit's own picture, around and between the kit. Writes the shadow and the beauty again; returns the beauty's box."""
    x, y, w, h = box
    ratio = np.stack([twice(lit[..., k] / np.maximum(bare[..., k], 1e-3)) for k in range(3)], -1)
    lum_ratio = np.maximum(twice(lum(lit) / np.maximum(lum(bare), 1e-4)), 1e-3)
    grey = (1 - dark)[..., None]
    want = np.clip(ratio / lum_ratio[..., None], 0.5, 1.6)                   # each colour against the grey
    soft = np.clip(dark / 0.10, 0, 1)[..., None]                              # only where there is a shadow
    want = 1 + (want - 1) * soft
    room = plate_pixels()[y:y + h, x:x + w]
    low = want.min(axis=2, keepdims=True).clip(0, 1)                          # the grey must leave no colour too bright
    under = room * grey * low
    veil = np.maximum(np.clip(room * grey * want, 0, 1) - under, 0)
    alpha = np.clip(4 * (veil / np.maximum(1 - under, 1e-3)).max(axis=2), 0, 1)
    k = box_blur(veil.max(axis=2), 2)
    alpha = np.where(k < 0.75 / 255, 0, np.maximum(alpha, 8 / 255))
    colour = np.clip(under + veil / np.maximum(alpha, 1e-3)[..., None], 0, 1)
    sh = np.where(alpha > 0, 1 - grey[..., 0] * low[..., 0], dark)
    ys, xs = np.nonzero(sh >= 0.5 / 255)
    X0, Y0, X1, Y1 = xs.min(), ys.min(), xs.max() + 1, ys.max() + 1
    pngio.write(base + ".shadow.png", u8(sh[Y0:Y1, X0:X1]))
    shadow_box = [x + int(X0), y + int(Y0), int(X1 - X0), int(Y1 - Y0)]
    # the kit over its veil, in one picture
    ux0, uy0 = min(x, item_box[0]), min(y, item_box[1])
    ux1, uy1 = max(x + w, item_box[0] + item_box[2]), max(y + h, item_box[1] + item_box[3])
    C, A = np.zeros((uy1 - uy0, ux1 - ux0, 3)), np.zeros((uy1 - uy0, ux1 - ux0))
    C[y - uy0:y - uy0 + h, x - ux0:x - ux0 + w], A[y - uy0:y - uy0 + h, x - ux0:x - ux0 + w] = colour, alpha
    sl = (slice(item_box[1] - uy0, item_box[1] - uy0 + item_box[3]), slice(item_box[0] - ux0, item_box[0] - ux0 + item_box[2]))
    f = b8.astype(np.float32) / 255
    fa, own = f[..., 3], np.zeros_like(A)
    own[sl] = fa
    both = fa + (1 - fa) * A[sl]
    C[sl] = (f[..., :3] * fa[..., None] + C[sl] * ((1 - fa) * A[sl])[..., None]) / np.maximum(both, 1e-4)[..., None]
    A[sl] = both
    A *= joined(A, own)
    ys, xs = np.nonzero(A >= 0.5 / 255)
    X0, Y0, X1, Y1 = xs.min(), ys.min(), xs.max() + 1, ys.max() + 1
    pngio.write(base + ".png", u8(np.dstack([C, A])[Y0:Y1, X0:X1]))
    pngio.write(base + ".hit.png", hit_mask(own[Y0:Y1, X0:X1] * 255).astype(np.uint8) * 255)
    return [ux0 + int(X0), uy0 + int(Y0), int(X1 - X0), int(Y1 - Y0)], shadow_box


def job_layer(spot, item):
    """Beauty: the item alone, the room a holdout. Shadow: the same crop of the room, at half size, with the item present
    but unseen by the camera, divided by the empty room (bare_room), on display values; it holds the item's shadow and
    its floor reflection; rolled off and trimmed to where it darkens. Hit mask from the beauty's alpha, dilated, at
    quarter scale."""
    started_ = time.time()
    place, kind, _ = SPOTS[spot]
    made = place_item(spot, item)
    geom, _, cutters = made
    lo, hi = world_bounds(geom)
    beauty_box = box_of(outline_points(geom), 10 * SCALE)
    floor_z = SPOT[spot]["pos"][2] if spot in SPOT else 0.0
    # Soft light: shadow and blurred floor reflection stay within ~0.6 x the item's height, except toward the camera,
    # where the lights at the back of the room throw longer, fainter shadows.
    tall = hi.z - floor_z
    reach, front = (0.15, 0.25) if kind == "lead" else (max(0.45, 0.6 * tall), max(0.6, 1.3 * tall))
    base = layer_path(spot, item)

    for o in room_parts + cutters:
        o.is_holdout = True
    beauty = load(render(os.path.join(TMP, "beauty.png"), beauty_box, transparent=True, mode="RGBA", label="%s %s beauty" % (spot, item)))
    for o in room_parts:
        o.is_holdout = False
    for o in cutters:
        o.hide_render = True
    b8 = u8(beauty)
    ys, xs = np.nonzero(b8[..., 3])
    if not len(xs):
        raise SystemExit("EMPTY: %s %s is not seen at all" % (spot, item))
    edge_alpha = int(max(b8[0, :, 3].max(), b8[-1, :, 3].max(), b8[:, 0, 3].max(), b8[:, -1, 3].max()))      # cut by its box?
    tx0, ty0, tx1, ty1 = max(0, xs.min() - 2), max(0, ys.min() - 2), min(b8.shape[1], xs.max() + 3), min(b8.shape[0], ys.max() + 3)
    b8 = b8[ty0:ty1, tx0:tx1]
    item_box = [beauty_box[0] + int(tx0), beauty_box[1] + int(ty0), int(tx1 - tx0), int(ty1 - ty0)]
    pngio.write(base + ".png", b8)
    if kind != "lead":                # a lead is not clicked
        pngio.write(base + ".hit.png", hit_mask(b8[..., 3]).astype(np.uint8) * 255)

    for o in geom:
        o.hide_render = True
    bare_ = bare_room()
    for o in geom:
        o.hide_render = False
        o.visible_camera = False
        o.visible_transmission = False
    for attempt in range(3):          # grow the search box while the shadow still reaches its edge
        around = [(x_, y_, z_) for x_ in (lo.x - reach, hi.x + reach) for y_ in (max(CAM_POS.y + 0.45, lo.y - front), hi.y + reach) for z_ in (floor_z, hi.z + (0.1 if kind == "lead" else reach * 0.5))]
        x, y, w, h = box_of([project(c) for c in around], 4 * SCALE)
        x, y, w, h = search_box = [x // 2 * 2, y // 2 * 2, min(W - x // 2 * 2, (w + 3) // 2 * 2), min(H - y // 2 * 2, (h + 3) // 2 * 2)]
        hx, hy, hw, hh = [v // 2 for v in search_box]
        lit = load(render(os.path.join(TMP, "lit.png"), [hx, hy, hw, hh], mode="RGB", depth="16", label="%s %s shadow" % (spot, item), half=True))[..., :3]
        dark = 1.0 - lum(lit) / np.maximum(lum(bare_[hy:hy + hh, hx:hx + hw]), 1e-4)
        lost = float(np.percentile(np.clip(-dark, 0, 1), 99.9))
        dark = twice(dark)
        dark = np.clip(dark, 0.0, 1.0) * near_item(search_box, lo, hi, reach, front)
        sides = [dark[0] if y > 0 else None, dark[-1] if y + h < H else None, dark[:, 0] if x > 0 else None, dark[:, -1] if x + w < W else None]
        edge = float(np.percentile(np.concatenate([s_ for s_ in sides if s_ is not None] + [np.zeros(4)]), 99))   # shadow cut by the search box
        if edge <= SHADOW_FADE[0] * 2 or attempt == 2:
            break
        reach, front = reach * 1.6, front * 1.6
    # Roll the faint tail off smoothly (by a blurred copy: 1% and under is dropped, 4% and over kept whole), so no
    # step shows where the layer ends; then trim the box to what is left.
    k = max(3, round(12 * SCALE))
    t = np.clip((box_blur(dark, k) - SHADOW_FADE[0]) / (SHADOW_FADE[1] - SHADOW_FADE[0]), 0.0, 1.0)
    dark = dark * t * t * (3 - 2 * t) * feather(h, w, 2)
    ys, xs = np.nonzero(dark >= 0.5 / 255)
    tx0, ty0, tx1, ty1 = (max(0, xs.min() - 1), max(0, ys.min() - 1), min(w, xs.max() + 2), min(h, ys.max() + 2)) if len(xs) else (0, 0, 1, 1)
    pngio.write(base + ".shadow.png", u8(dark[ty0:ty1, tx0:tx1]))
    shadow_box = [x + int(tx0), y + int(ty0), int(tx1 - tx0), int(ty1 - ty0)]
    if kind == "kit":
        item_box, shadow_box = warm_shadow(base, b8, item_box, search_box, lit, bare_[hy:hy + hh, hx:hx + hw], dark)
    remove_item(made)
    therm, pressure = machine_state()
    files = [e for e in (".png", ".shadow.png", ".hit.png") if e != ".hit.png" or kind != "lead"]
    LAYERS.setdefault(spot, {})[item] = dict(
        box=item_box, shadowBox=shadow_box, hitScale=4,
        cutByItsBox=edge_alpha > 3 and not (beauty_box[0] == 0 or beauty_box[0] + beauty_box[2] == W or beauty_box[1] + beauty_box[3] == H),
        shadowAtSearchEdge=round(edge, 3), searchTries=attempt + 1, lostBrightening=round(lost, 3), seconds=round(time.time() - started_, 1),
        bytes=sum(os.path.getsize(base + e) for e in files), memoryMB=round(resource.getrusage(resource.RUSAGE_SELF).ru_maxrss / 1048576))
    write_index()                     # after every layer: a restart skips what is done
    if pressure >= 4:
        raise SystemExit("STOPPED: memory pressure is critical; the run can be started again and skips finished layers")
    print("LAYER %-9s %-24s %s, shadow %s, %.0f s, %.0f kB; %s" % (spot, item, item_box, LAYERS[spot][item]["shadowBox"], time.time() - started_, LAYERS[spot][item]["bytes"] / 1000, therm), flush=True)


def done(spot, item):
    return item in LAYERS.get(spot, {}) and all(os.path.exists(layer_path(spot, item) + e) for e in (".png", ".shadow.png"))


def run_layers(todo):
    todo = [t for i, t in enumerate(todo) if t not in todo[:i]]
    left = [t for t in todo if not done(*t)]
    print("LAYERS %d, %d done, %d to render" % (len(todo), len(todo) - len(left), len(left)), flush=True)
    t0 = time.time()
    for n, t in enumerate(left):
        job_layer(*t)
        el = time.time() - t0
        print("PROGRESS %d/%d  %.0f min so far, about %.0f min left" % (n + 1, len(left), el / 60, el / (n + 1) * (len(left) - n - 1) / 60), flush=True)


def everything(place=None):
    """Every picture; the pilot's and everything at the places a band fills first come first."""
    todo = [(s, i) for s in SPOTS if place in (None, SPOTS[s][0]) for i in items_for(s)]
    first = pilot() + [(s, i) for s in ("g1.stand", "g2.stand", "b1.stand", "d1.kit", "g1.board", "g1.lead", "g1.amp", "g2.board", "g2.lead", "g2.amp") if s in SPOTS for i in items_for(s)]
    return [t for t in first if t in todo] + [t for t in todo if t not in first]


def pilot():
    out = []
    if NEW_ROOM:
        return out
    if R["id"] == "equipment-room":
        for b in ("guitarist", "guitarist2", "drummer", "guitarist3", "drummer3"):
            out += [t for t in band_items(b).items() if t not in out]
        return out
    for b in ("five", "eight", "fullest"):
        out += [t for t in band_items(b).items() if t not in out]
    return out + [("g1.amp", "plain_combo"), ("b1.amp", "plain_basscab"), ("d1.mic", "mic")]


# ----------------------------------------------------------------------------- putting a band together, and the truth
def composite(band, plate=None):
    """Plate, then every shadow, then every beauty far to near, as the app draws it."""
    img = (plate_pixels() if plate is None else plate).copy()
    for spot, item in band.items():
        x, y, w, h = LAYERS[spot][item]["shadowBox"]
        sh = pngio.read(layer_path(spot, item) + ".shadow.png").astype(np.float32) / 255
        img[y:y + h, x:x + w] *= (1 - sh)[..., None]
    for spot, item in sorted(band.items(), key=lambda kv: ORDER[kv[0]]):
        x, y, w, h = LAYERS[spot][item]["box"]
        be = pngio.read(layer_path(spot, item) + ".png").astype(np.float32) / 255
        a = be[..., 3:4]
        img[y:y + h, x:x + w] = be[..., :3] * a + img[y:y + h, x:x + w] * (1 - a)
    return img


def safe_box():
    return [round(v * SCALE) for v in SAFE]


def job_composite(name):
    x, y, w, h = safe_box()
    pngio.write(os.path.join(OUT, "truth", name + ".composite.png"), u8(composite(band_items(name))[y:y + h, x:x + w]))


def job_truth(name):
    """The band really in the room, in the safe frame; then the same from plate and layers, and the difference x 4."""
    path = os.path.join(OUT, "truth", name + ".png")
    if not os.path.exists(path):
        made = []
        for spot, item in band_items(name).items():
            kind = SPOTS[spot][1]
            if kind == "lead":
                continue
            if kind != "board":
                made.append(place_item(spot, item))
                continue
        tops = {o.name: o for o in bpy.data.objects if o.parent is None}
        before = set(bpy.data.objects)
        for spot, item in band_items(name).items():
            if SPOTS[spot][1] == "board":
                place = SPOTS[spot][0]
                amp = next(o for n, o in tops.items() if n.startswith(place + ".amp_"))
                build_chain(place, {"board_darkglass_b7k": "darkglass:b7k", "board_darkglass_vdu": "darkglass:vdu"}.get(item, item.split("_")[1]), amp, None)
        render(path, safe_box(), mode="RGB", depth="8", label="truth " + name)
        remove_item(([], [o for o in bpy.data.objects if o not in before], []))
        for m in made:
            remove_item(m)
    job_composite(name)
    t, c = pngio_any(path), pngio.read(os.path.join(OUT, "truth", name + ".composite.png"))
    d = np.abs(t.astype(int) - c.astype(int)).max(axis=2)
    TRUTH[name] = dict(mean=round(float(d.mean()), 2), p99=float(np.percentile(d, 99)), max=int(d.max()), over8=round(float((d > 8).mean() * 100), 2))
    pngio.write(os.path.join(OUT, "truth", name + ".diff.png"), np.clip(d * 4, 0, 255).astype(np.uint8))
    print("TRUTH %s: put together against really there, in the safe frame (0-255): %s" % (name, TRUTH[name]), flush=True)


def pngio_any(path):
    return u8(load(path, remove=False)[..., :3])


# ----------------------------------------------------------------------------- floor patches
FLOOR_SOFT = 0.20      # metres over which a place's floor patch fades out beyond its spots' footprints


def job_floor():
    """The floor patch per place (Design/03-stage.md P4): the floor under the place's spots, turned as they are, in the
    room's perspective, as one grey channel (255 inside, fading out over FLOOR_SOFT). Geometry only, no render."""
    rot, c = np.array(CAM_ROT), np.array(CAM_POS)
    for pid, st in PLACES.items():
        rects = [(s["pos"], s["fp"], radians(s.get("yaw", 0))) for s in (SPOT[q["id"]] for q in st["spots"])]
        if pid + ".stand" in SPOT:
            pos, yaw = pedals.board_pose(SPOT[pid + ".stand"], R.get("boards", {}).get(pid))
            rects.append(((*pos, 0.0), (0.7, 0.3, 0), radians(yaw)))
        if pid == "d1":                                   # the riser is the place
            rz = R["riser"]
            rects = [((*rz["centre"], rz["size"][2]), (rz["size"][0] - 2 * FLOOR_SOFT, rz["size"][1] - 2 * FLOOR_SOFT, 0), 0.0)]
        pts = [project((x + dx * (w / 2 + FLOOR_SOFT) * cos(a) - dy * (d / 2 + FLOOR_SOFT) * math.sin(a), y + dx * (w / 2 + FLOOR_SOFT) * math.sin(a) + dy * (d / 2 + FLOOR_SOFT) * cos(a), z))
               for (x, y, z), (w, d, _), a in rects for dx in (-1, 1) for dy in (-1, 1)]
        x0, y0, w_, h_ = bx = box_of(pts, 2)
        px, py = np.meshgrid(np.arange(x0, x0 + w_) + 0.5, np.arange(y0, y0 + h_) + 0.5)
        dirs = np.stack([(px - W / 2) / FOCAL, -(py - H / 2) / FOCAL, -np.ones_like(px)], -1) @ rot.T
        val = np.zeros(px.shape)
        for (x, y, z), (w, d, _), a in rects:
            t = np.where(dirs[..., 2] < -1e-6, (z - c[2]) / np.minimum(dirs[..., 2], -1e-6), 1e6)
            ux, uy = c[0] + t * dirs[..., 0] - x, c[1] + t * dirs[..., 1] - y
            ex = np.maximum(np.abs(ux * cos(a) + uy * math.sin(a)) - w / 2, 0)
            ey = np.maximum(np.abs(-ux * math.sin(a) + uy * cos(a)) - d / 2, 0)
            u = np.clip(1 - np.hypot(ex, ey) / FLOOR_SOFT, 0, 1)
            val = np.maximum(val, u * u * (3 - 2 * u))
        pngio.write(os.path.join(OUT, "floor", APP_ID[pid] + ".png"), u8(val))
        FLOOR[pid] = dict(png="floor/%s.png" % APP_ID[pid], box=bx)
        print("FLOOR %-3s box %s" % (pid, bx))


# ----------------------------------------------------------------------------- the geometry checks, and the name tags
GW, GH = MW // 4, MH // 4
AMP_SHAPES = ["nam_plain_1x12", "nam_plain_4x12", "nam_bass_4x10", "toneking_cream", "nolly_clean_clean", "nolly_crunch_crunch", "nolly_rhythm_rhythm", "nolly_lead_lead", "darkglass_2x10", "darkglass_8x10", "plain_combo", "plain_basscab"]
BOARD_SHAPES = ["board_toneking", "board_nolly", "board_darkglass_b7k", "board_darkglass_vdu"]


def never_together(a, b):
    """Two spots of which only one is ever filled: at a place, keys or an instrument with its rig; "oneOf" in the room's file."""
    sets = R.get("oneOf") or [[p + ".keys"] if k else [p + "." + w for w in ("stand", "amp", "board", "lead", "stool")] for p in PLACES for k in (0, 1)]
    ia, ib = [next((i for i, s in enumerate(sets) if x in s), None) for x in (a, b)]
    return ia is not None and ib is not None and ia != ib and SPOTS[a][0] == SPOTS[b][0]


def job_order():
    """Every shape that may stand in each spot, as depth maps from its triangles (a quarter of the master). Checks that
    the draw order is right wherever two of them overlap, that the leads' instrument end is behind the body of each of
    the six instruments at every place, that all gear is inside the safe frame; then chooses the name tags' points."""
    maps = {}                                                  # (spot, item) -> depth
    lines, t0 = [], time.time()
    sx, sy, sw, sh = [v / 4 for v in SAFE]
    # (A3: the shapes are kept in checks/order_maps.npz; LIVEROOM_ORDER_REBUILD="<spot>,..." draws only those spots
    #  again, e.g. after a stool was moved, and takes the rest from there)
    cache, ends = os.path.join(OUT, "checks", "order_maps.npz"), os.path.join(OUT, "checks", "order_ends.json")
    again = os.environ.get("LIVEROOM_ORDER_REBUILD")
    if again is not None and os.path.exists(cache):
        z, e = np.load(cache), json.load(open(ends))
        for k in z.files:
            sp, it = k.split("|")
            if sp in SPOTS and sp not in again.split(","):
                maps[sp, it] = z[k]
                if k in e:
                    maps[sp, it, "end"] = [tuple(p) for p in e[k]]
    for spot in SPOTS:
        kind = SPOTS[spot][1]
        for item in {"amp": [a for a in AMP_SHAPES if a in items_for(spot)]}.get(kind, items_for(spot)):
            if (spot, item) in maps:
                continue
            made = place_item(spot, item)
            maps[spot, item] = d = pedals.depth_map(cam, made[0], (GW, GH))
            if made[2]:                                        # the amp cuts its lead's picture
                a = pedals.depth_map(cam, made[2], (GW, GH))
                d[a < d] = np.inf
            if kind == "lead":
                end = next(o for o in made[1] if o.name.startswith("jack:guitar"))
                J, n = pedals.jack_of(end)
                maps[spot, item, "end"] = [tuple(v / SCALE / 4 for v in project(J + n * k)) for k in (0.0, 0.02, 0.034)]
            ys, xs = np.nonzero(np.isfinite(d))
            if len(xs) and (xs.min() < sx - 1 or xs.max() > sx + sw or ys.min() < sy - 1 or ys.max() > sy + sh):
                lines.append("SAFE  %s %s reaches out of the safe frame by %.0f left, %.0f right, %.0f above, %.0f below (master pixels)" % (
                    spot, item, *[max(0, v) * 4 for v in (sx - xs.min(), xs.max() - sx - sw, sy - ys.min(), ys.max() - sy - sh)]))
            remove_item(made)
    print("ORDER: %d shapes drawn in %.0f s" % (sum(len(k) == 2 for k in maps), time.time() - t0), flush=True)
    shapes = [k for k in maps if len(k) == 2]
    np.savez_compressed(cache, **{"%s|%s" % k: maps[k] for k in shapes})
    json.dump({"%s|%s" % k[:2]: maps[k] for k in maps if len(k) == 3}, open(ends, "w"))
    solve_order(maps, shapes, lines)
    worst = {}
    for a in shapes:
        for b in shapes:
            if ORDER[a[0]] >= ORDER[b[0]]:                     # a is drawn first, b over it
                continue
            (pa, ka, _), (pb, kb, _) = SPOTS[a[0]], SPOTS[b[0]]
            if never_together(a[0], b[0]):
                continue
            if pa == pb and {ka, kb} == {"amp", "lead"} and lead_for(a[1]) != b[1]:
                continue
            if pa == pb and "board" in (ka, kb) and {ka, kb} & {"amp", "lead"} and a[1].split("_")[ka in ("board", "lead")] != b[1].split("_")[kb in ("board", "lead")]:
                continue
            A, B_ = maps[a], maps[b]
            bad = int(((A < B_ - 0.02) & np.isfinite(B_)).sum())
            if bad > worst.get((a[0], b[0]), (0,))[0]:
                worst[a[0], b[0]] = (bad, a[1], b[1], int(np.isfinite(A).sum()))
    for (sa, sb), (bad, ia, ib, area) in sorted(worst.items(), key=lambda kv: -kv[1][0]):
        lines.append("ORDER %s %s is nearer than %s %s in %d of its %d quarter pixels, but is drawn under it" % (sa, ia, sb, ib, bad, area))
    for k, pts in maps.items():
        if len(k) == 3:
            place = SPOTS[k[0]][0]
            for item in items_for(place + ".stand"):
                m = np.isfinite(maps[place + ".stand", item])
                out = [i for i, (x, y) in enumerate(pts) if not m[int(y) - 1:int(y) + 2, int(x) - 1:int(x) + 2].all()]
                if out:
                    lines.append("LEAD  %s %s: its instrument end shows beside %s (points %s)" % (k[0], k[1], item, out))
    print("\n".join(lines) or "ORDER CHECK: nothing to report", flush=True)
    open(os.path.join(OUT, "checks", "order.txt"), "w").write("\n".join(lines) + "\n")
    gear = {s: np.any([np.isfinite(maps[k]) for k in shapes if k[0] == s], axis=0) for s in SPOTS}
    np.savez_compressed(os.path.join(OUT, "checks", "gear.npz"), **gear)
    if PREFER:                                             # (the equipment room has no name tags)
        job_tags(gear)


def solve_order(maps, shapes, lines):
    """A3: the draw order from where the shapes really overlap, not from the spots' centres alone (A2 found the kit's
    cymbals nearer than the rack and the cases in places, the kit nearer than the mic, the mic than a chain). Per pair
    of spots that can be seen together: how many quarter pixels each is the nearer where both are. The order keeps the
    hard rules (a place's amp, lead, stand, board in that order; the rack's frame under its instruments; with
    catalogue.keepOrder, the shipped catalogue's spots in their shipped order), then takes the pairs' wishes largest
    first, each unless it would undo one already taken, and between free choices the farther first. Writes
    checks/order.json, which the catalogue's other jobs read. Also checks/cover.txt: how much of each other spot's gear
    (its largest shape) each storage piece, stool and keyboard hides."""
    import heapq
    D = {}
    for k in shapes:
        D[k[0]] = np.minimum(D[k[0]], maps[k]) if k[0] in D else maps[k].copy()
    names = sorted(D)
    want = {}
    for i, a in enumerate(names):
        for b in names[i + 1:]:
            if never_together(a, b):
                continue
            both = np.isfinite(D[a]) & np.isfinite(D[b])
            if not both.any():
                continue
            ab = int((both & (D[a] < D[b] - 0.02)).sum())        # a nearer: b first
            ba = int((both & (D[b] < D[a] - 0.02)).sum())
            if ab != ba:
                want[(b, a) if ab > ba else (a, b)] = abs(ab - ba)
    nodes = list(SPOTS)
    after = {n: set() for n in nodes}
    def reaches(u, v):
        seen, todo = set(), [u]
        while todo:
            x = todo.pop()
            if x == v:
                return True
            if x not in seen:
                seen.add(x)
                todo += list(after[x])
        return False
    def edge(u, v):                      # u drawn before v
        if u in after and v in after and not reaches(v, u):
            after[u].add(v)
            return True
        return False
    for p in PLACES:
        chain = [p + "." + k for k in ("amp", "lead", "stand", "board") if p + "." + k in SPOTS]
        for u, v in zip(chain, chain[1:]):
            assert edge(u, v)
    for k in SPOTS:
        if SPOTS[k][1] == "rack":
            assert edge("store.rack", k)
    keep = {}
    if CAT.get("keepOrder"):
        keep = {sp["id"]: sp["order"] for sp in json.load(open(os.path.join(REPO, CAT["keepOrder"])))["spots"]}
        kept = sorted((k for k in keep if k in SPOTS), key=keep.get)
        for u, v in zip(kept, kept[1:]):
            assert edge(u, v), (u, v)
    refused = []
    for (u, v), w in sorted(want.items(), key=lambda kv: -kv[1]):
        if not edge(u, v):
            refused.append((u, v, w))
    indeg = {n: 0 for n in nodes}
    for u in nodes:
        for v in after[u]:
            indeg[v] += 1
    heap = [(-SPOTS[n][2], n) for n in nodes if indeg[n] == 0]
    heapq.heapify(heap)
    seq = []
    while heap:
        _, u = heapq.heappop(heap)
        seq.append(u)
        for v in after[u]:
            indeg[v] -= 1
            if indeg[v] == 0:
                heapq.heappush(heap, (-SPOTS[v][2], v))
    assert len(seq) == len(nodes), "the order has a loop"
    if keep:
        new, used = {}, set(keep.values())
        for i, n in enumerate(seq):
            if n in keep:
                new[n] = keep[n]
        i = 0
        while i < len(seq):                                 # each run of new spots between two kept ones
            if seq[i] in keep:
                i += 1
                continue
            j = i
            while j < len(seq) and seq[j] not in keep:
                j += 1
            lo = keep[seq[i - 1]] if i > 0 else min(used) - 10 * (j - i) - 10
            hi = keep[seq[j]] if j < len(seq) else max(used) + 10 * (j - i) + 10
            free = [v for v in range(lo + 1, hi) if v not in used]
            free = [v for v in free if v > max([u for u in used if u < hi] + [lo])] or free     # after the last one used there
            assert len(free) >= j - i, "no room for %s between %d and %d" % (seq[i:j], lo, hi)
            for k, n in enumerate(seq[i:j]):
                new[n] = free[round((k + 1) * (len(free) + 1) / (j - i + 1)) - 1]
            i = j
        assert len(set(new.values())) == len(new)
    else:
        new = {n: (i + 1) * 10 for i, n in enumerate(seq)}
    moved = sum(1 for a in nodes for b in nodes if ORDER[a] < ORDER[b] and new[a] > new[b])
    ORDER.clear()
    ORDER.update(new)
    json.dump(dict(order=ORDER, refused=[list(r) for r in refused], note="art/stage_catalogue.py solve_order"), open(os.path.join(OUT, "checks", "order.json"), "w"), indent=1)
    print("ORDER SOLVED: %d pairs' wishes, %d not taken (they would undo a larger one or a rule): %s; %d pairs drawn otherwise than by the centres" % (
        len(want), len(refused), ", ".join("%s<%s %d" % r for r in refused[:12]), moved), flush=True)
    # what the new pieces hide
    rep = []
    for a in names:
        if SPOTS[a][1] not in ("stool", "rack", "rackframe", "wall", "cases", "keys"):
            continue
        for k in shapes:
            b = k[0]
            if b == a or never_together(a, b) or SPOTS[b][1] == "lead":
                continue
            fb = np.isfinite(maps[k])
            n = int(fb.sum())
            if not n:
                continue
            hid = int((fb & (D[a] < maps[k] - 0.02)).sum())
            if hid:
                rep.append((hid / n, a, b, k[1], hid, n))
    best = {}
    for r in rep:
        if r[0] > best.get((r[1], r[2]), (0,))[0]:
            best[r[1], r[2]] = r
    text = ["COVER %-12s hides %5.1f%% of %s %s (%d of %d quarter pixels)" % (a, f * 100, b, it, h, n) for f, a, b, it, h, n in sorted(best.values(), reverse=True)]
    open(os.path.join(OUT, "checks", "cover.txt"), "w").write("\n".join(text) + "\n")
    print("\n".join(t for t in text if float(t.split("hides")[1].split("%")[0]) >= 1.0) or "COVER: nothing hides 1% of anything", flush=True)


def job_stoolprobe(which=""):
    """A3, geometry only: where a stool can stand at each guitar or bass place of a room (the Big room: the owner wanted
    one at each) so that it hides nothing at the home view. Every spot's shapes as depth maps (as the order job), then
    for each place a grid of stool positions around its stand that the room's outline check allows (clear of every spot
    of every place, the walls and traps; at its own place clear of the stand, amp and mic): what of every other spot's
    gear it would hide, whether it is in the safe frame, and how much of it would show with the place's own gear there.
    Best first -> checks/stools.json. which: places, comma separated (default every place with a stand)."""
    D, t0 = {}, time.time()
    cache = os.path.join(OUT, "checks", "probe_maps.npz")      # (the spots' maps, kept: a second probe starts at once)
    if os.path.exists(cache):
        z = np.load(cache)
        D = {k: z[k] for k in z.files}
    for spot in SPOTS:
        kind = SPOTS[spot][1]
        if kind == "stool" or spot in D:
            continue
        for item in {"amp": [a for a in AMP_SHAPES if a in items_for(spot)]}.get(kind, items_for(spot)):
            made = place_item(spot, item)
            d = pedals.depth_map(cam, made[0], (GW, GH))
            D[spot] = np.minimum(D[spot], d) if spot in D else d
            remove_item(made)
    np.savez_compressed(cache, **D)
    print("STOOL PROBE: %d spots drawn in %.0f s" % (len(D), time.time() - t0), flush=True)
    if STORE:                     # the storage area's outlines claimed, full, so no stool stands in it
        before = set(bpy.data.objects)
        FURNISHED["rack"](["strat"] * FURNISHED["slots"])
        for k in range(len(FURNISHED["walls"])):
            FURNISHED["keys"](k)
        if R["storage"].get("cases"):
            FURNISHED["cases"]()
        for o in [o for o in bpy.data.objects if o not in before and not under(o, "solo_source_")]:
            bpy.data.objects.remove(o, do_unlink=True)
        FURNISHED["keep"]()
    sx, sy, sw, sh = [v / 4 for v in SAFE]
    out = {}
    for pid in (which.split(",") if which else [p for p in PLACES if p + ".stand" in SPOT]):
        st = PLACES[pid]
        x0, y0 = SPOT[pid + ".stand"]["pos"][:2]
        live = {x["id"] for x in st["spots"] if x["kind"] in ("stand", "amp", "mic")}
        mine = [k for k in D if SPOTS[k][0] == pid and k.split(".")[1] in ("stand", "amp", "mic", "board", "lead")]
        others = [k for k in D if not (SPOTS[k][0] == pid and k.split(".")[1] in ("keys", "kit"))]
        rows = []
        for dx in np.arange(-1.2, 1.21, 0.15):
            for dy in np.arange(-0.6, 1.21, 0.15):
                x, y = x0 + dx, y0 + dy
                yaw = 20 if x < 0 else -20
                table = (R.get("places") or {}).get("stools")      # (the new rooms keep theirs in "places", which solo_room reads first)
                table = R.setdefault("stools", {}) if table is None else table
                table[pid] = {"spot": pid + ".stool", "pos": [round(float(x), 3), round(float(y), 3)], "yaw": yaw}
                STOOLS[pid] = table[pid]
                before = set(bpy.data.objects)
                try:
                    ok = FURNISHED["stool"](st, live)
                except SystemExit:
                    ok = False
                new = [o for o in bpy.data.objects if o not in before]
                if ok:
                    bpy.context.view_layer.update()
                    d = pedals.depth_map(cam, [o for o in new if o.type in ("MESH", "CURVE")], (GW, GH))
                    f = np.isfinite(d)
                    ys, xs = np.nonzero(f)
                    inside = bool(len(xs) and xs.min() >= sx and xs.max() <= sx + sw and ys.min() >= sy and ys.max() <= sy + sh)
                    hides = {k: int((np.isfinite(D[k]) & (d < D[k] - 0.02)).sum()) for k in others}
                    hidden = sum(hides.values())
                    front = np.min([D[k] for k in mine], axis=0) if mine else np.full(d.shape, np.inf)
                    shows = float((f & ~(front < d - 0.02)).sum() / max(1, f.sum()))
                    other = sum(v for k, v in hides.items() if SPOTS[k][0] != pid)      # another place's gear, or the storage area's
                    area = {k: max(1, int(np.isfinite(D[k]).sum())) for k in hides}
                    pct_other = max([100.0 * v / area[k] for k, v in hides.items() if SPOTS[k][0] != pid] or [0.0])
                    pct_own = max([100.0 * v / area[k] for k, v in hides.items() if SPOTS[k][0] == pid] or [0.0])
                    rows.append(dict(pos=[round(float(x), 3), round(float(y), 3)], yaw=yaw, hidden=hidden, hiddenOther=other, hiddenOwn=hidden - other, otherPct=round(pct_other, 2), ownPct=round(pct_own, 2), inSafe=inside, shows=round(shows, 3),
                                     px=int(f.sum()), worst=[[k, v] for v, k in sorted(((v, k) for k, v in hides.items() if v), reverse=True)[:3]], fromStand=round(float(math.hypot(dx, dy)), 2)))
                for o in new:
                    bpy.data.objects.remove(o, do_unlink=True)
                FURNISHED["forget"]()
        # nothing of another place or the storage area hidden first; then little of its own place's (a stool in front of
        # its own amp's foot is as a real one stands), well in view, near its stand
        rows.sort(key=lambda r: (not r["inSafe"], r["hiddenOther"], r["hiddenOwn"] * 0.2 + (1 - r["shows"]) * 500 + abs(r["fromStand"] - 0.65) * 150))
        out[pid] = rows
        print("STOOL %s: %d positions allowed; best %s" % (pid, len(rows), json.dumps(rows[:3])), flush=True)
        STOOLS.pop(pid, None)
    json.dump(out, open(os.path.join(OUT, "checks", "stools.json"), "w"), indent=1)


def job_tags(gear=None):
    """One point per place for its name tag (Design/03-stage.md P2, S6), judged at the smallest room (816 pt across the safe frame) against every
    shape that may stand anywhere: inside the safe frame; over no other place's gear that is nearer the camera; nearer
    to its own gear than to any other's; over as little of its own gear as can be; clear of the other tags."""
    if gear is None:
        z = np.load(os.path.join(OUT, "checks", "gear.npz"))
        gear = {k: z[k] for k in z.files}
    tg = R["tags"]
    pt = SAFE[2] / 4 / tg["safeWidthPt"]                        # quarter pixels per point
    tw, th = tg["widthPt"] * pt, tg["heightPt"] * pt
    mine = {p: np.any([m for s, m in gear.items() if SPOTS[s][0] == p and SPOTS[s][1] != "lead"], axis=0) for p in PLACES}
    stored = np.any([m for s, m in gear.items() if SPOTS[s][0] == "store"] or [np.zeros((GH, GW), bool)], axis=0)   # (the storage area: other gear)
    core = {p: np.any([m for s, m in gear.items() if SPOTS[s][0] == p and SPOTS[s][1] in ("stand", "keys", "mic", "kit")], axis=0) for p in PLACES}
    pts = {p: np.argwhere(m)[::7, ::-1].astype(float) for p, m in core.items()}
    mics = {p: np.any([m for s, m in gear.items() if SPOTS[s][0] == p and SPOTS[s][1] == "mic"], axis=0) for p in PLACES
            if any(SPOTS[s][0] == p and SPOTS[s][1] == "mic" for s in gear)}   # a singer alone sees only the mic: keep the tag off its pole
    base = {p: np.any([m for s, m in gear.items() if SPOTS[s][0] == p and SPOTS[s][1] in ("stand", "amp", "board", "keys", "kit")], axis=0) for p in PLACES}
    near_y = {p: (R["riser"]["centre"][1] - R["riser"]["size"][1] / 2 if p == "d1" else min(SPOT[q["id"]]["pos"][1] for q in st["spots"])) for p, st in PLACES.items()}
    options = {}
    for p, st in PLACES.items():
        if p == "d1":
            x0, y0, z0 = 0.0, near_y[p] - 0.02, 0.1
        else:
            x0, y0, z0 = SPOT[p + ".stand"]["pos"]                # the stand for every floor place: a guitarist at v1/v2 stands there
            y0 -= 0.35                                          # with the amp and board (from the mic it fell on the floor in front)
        rows = np.argwhere(base[p])[:, 0] if p in base else []
        lowest = rows.max() if len(rows) else None              # the lowest edge of the stand, amp and board (keys, kit)
        own = []
        for dx in np.arange(-0.9, 0.91, 0.1):
            for dy in np.arange(-0.9, 0.41, 0.1):
                cx, cy = [v / SCALE / 4 for v in project((x0 + dx, y0 + dy, z0))]
                rect = (cx - tw / 2, cy - th / 2, cx + tw / 2, cy + th / 2)
                if rect[0] < SAFE[0] / 4 or rect[2] > (SAFE[0] + SAFE[2]) / 4 or rect[1] < SAFE[1] / 4 or rect[3] > (SAFE[1] + SAFE[3]) / 4:
                    continue
                sl = (slice(int(rect[1]), int(rect[3]) + 1), slice(int(rect[0]), int(rect[2]) + 1))
                area = mine[p][sl].size
                over_near = sum(mine[q][sl].sum() for q in PLACES if q != p and near_y[q] < near_y[p] + 0.3) / area
                over_far = (sum(mine[q][sl].sum() for q in PLACES if q != p and near_y[q] >= near_y[p] + 0.3) + stored[sl].sum()) / area
                d = {q: float(np.min(np.hypot(*(pts[q] - (cx, cy)).T))) / pt for q in PLACES}
                rival = min([d[q] for q in PLACES if q != p] or [1e9])
                below = max(0.0, cy - lowest) / pt if lowest is not None else 0.0   # points the tag's centre sits below that edge
                g = int(tg["gapPt"] * pt)                       # with a gap either side, so the tag does not graze the pole
                on_mic = bool((mics[p][sl[0], max(0, sl[1].start - g):sl[1].stop + g].mean(axis=0) >= 0.9).any()) if p in mics else False   # a pole runs top to bottom through it; a cable does not
                cost = below * 2 + on_mic * 3 + over_near * 8 + over_far * 1.5 + core[p][sl].mean() * 3 + mine[p][sl].mean() * 1.0 + max(0, d[p] - 12) * 0.05 + max(0, d[p] + 6 - rival) * 0.2 + 0.1 * abs(dx) + 0.1 * abs(dy)
                own.append((cost, (cx, cy), dict(overNearer=round(over_near, 2), overFarther=round(over_far, 2), overOwn=round(float(mine[p][sl].mean()), 2), ownPt=round(d[p]), otherPt=round(rival), belowPt=round(below), onMic=on_mic)))
        options[p] = sorted(own, key=lambda o: o[0])[:120]
    chosen = {}
    for p in sorted(PLACES, key=lambda q: len(options[q])):
        for cost, (cx, cy), info in options[p]:
            if all(abs(cx - c2[0]) > tw + 4 * pt or abs(cy - c2[1]) > th + 4 * pt for c2, _ in chosen.values()):
                chosen[p] = ((cx, cy), info)
                break
        else:
            chosen[p] = (options[p][0][1], dict(options[p][0][2], touches=True))
    for p, ((cx, cy), info) in chosen.items():
        TAGS[p] = dict(anchor=[round(cx * 4 * SCALE), round(cy * 4 * SCALE)], width=tg["widthPt"])
        print("TAG   %-3s %-19s at %s %s" % (p, PLACES[p]["name"], TAGS[p]["anchor"], info), flush=True)


# ----------------------------------------------------------------------------- the index and credits
STAGE_JSON = os.path.join(OUT, "stage.json")
old = json.load(open(STAGE_JSON)) if os.path.exists(STAGE_JSON) else {}
LAYERS, TRUTH, OLD_PAUSES = old.get("layers", {}), old.get("truth", {}), old.get("pauses", [])
FLOOR = {s_["art"]: s_["floor"] for s_ in old.get("stations", []) if s_.get("floor")}
TAGS = {s_["art"]: dict(anchor=s_["tagAnchor"], width=s_["tagWidth"]) for s_ in old.get("stations", []) if s_.get("tagAnchor")}


def write_index():
    s = SCALE
    # (a new room's places are "floor": the seating is the app's table, which says who each takes)
    stations = [dict(id=app, name=name, art=art, kind="drum" if art == "d1" else "floor", tagAnchor=TAGS.get(art, {}).get("anchor"), tagFloats=False,
                     tagWidth=TAGS.get(art, {}).get("width"), floor=FLOOR.get(art)) for app, name, art in APP_PLACES]
    amps = [i["id"] for i in ITEMS["items"] if i["kind"] == "amp" and lead_for(i["id"])]
    index = dict(room=(R.get("places") or {}).get("room") or R["id"].replace("-study", ""), roomVersion=R["version"], blender=bpy.app.version_string, master=[W, H], safe=safe_box(), scale=s, samples=SAMPLES,
                 plate={"png": "plate.png", "jpeg": "plate.jpg", "smaller": [{"png": "plate@75.png", "scale": 0.75}]},
                 standIn=ITEMS["standIn"], plain=ITEMS["plain"], leads={a: lead_for(a) for a in amps}, prefer=PREFER, stations=stations,
                 spots=[dict(id=k, station=APP_ID[SPOTS[k][0]], kind=SPOTS[k][1], order=ORDER[k]) for k in sorted(SPOTS, key=ORDER.get)],
                 oneOf=R.get("oneOf", []), layers=LAYERS, truth=TRUTH, pauses=OLD_PAUSES + PAUSES)
    for k in ("pedals", "pedalsTruth"):       # (written by art/floor_pedals_post.py: kept)
        if k in old:
            index[k] = old[k]
    json.dump(index, open(STAGE_JSON + ".new", "w"), indent=1)
    os.replace(STAGE_JSON + ".new", STAGE_JSON)
    write_credits(ITEMS, OUT)


LICENCES = {"CC-BY-4.0": ("CC BY 4.0", "https://creativecommons.org/licenses/by/4.0/"),
            "CC0-1.0": ("CC0 1.0", "https://creativecommons.org/publicdomain/zero/1.0/"),
            "Apache-2.0": ("Apache License 2.0", "https://www.apache.org/licenses/LICENSE-2.0")}


def write_credits(items, out):
    """credits.json (Design/03-stage.md P10), grouped as the window shows them: every outside work in the pictures, by its
    licence. Instruments: each CC-BY model the catalogue offers. Room: every outside texture, HDRI and photograph the room is
    built from (CC0 needs no credit, but the window names it so anyone can see where each came from)."""
    offered = {i["source"] for i in items["items"]}
    credits = {"note": "Written by art/stage_catalogue.py from art/items.json. Read by the Credits window (Design/03-stage.md P10).",
               "instruments": [], "room": []}
    for key, src_ in items["sources"].items():
        if src_["licence"] not in LICENCES or (src_.get("group") != "room" and key not in offered):
            continue
        name, url = LICENCES[src_["licence"]]
        credits[src_.get("group", "room")].append(dict(what=src_["what"], title=src_["title"], author=src_["author"], licence=name,
                                                       licenceUrl=url, changed=src_.get("changed"), source=src_["url"]))
    json.dump(credits, open(os.path.join(out, "credits.json"), "w"), indent=1, ensure_ascii=False)


CUTOUTS = ["strat", "lespaul", "es335", "acoustic", "pbass", "pjbass", "drums_blue", "drums_black", "keys", "mic", "toneking_turquoise", "toneking_red",
           "toneking_brown", "toneking_cream", "nolly_crunch_crunch", "darkglass_2x10", "plain_combo", "plain_basscab", "unit"]


def plain_rack():
    """A rack unit with blank panels: what stands for any plugin there is no picture of."""
    box, tube, cyl = RS["box"], RS["tube"], RS["cyl"]
    case, steel, dark = RS["mat_tolex"](), RS["amp_brushed"]("rack_face", (0.20, 0.20, 0.21), 0.35), RS["mat_black_metal"]()
    w, d, h = 0.56, 0.40, 0.34
    for sx in (-1, 1):
        box((0.018, d, h), (sx * (w / 2 - 0.009), 0, h / 2 + 0.015), m=case, bev=0.004)
    for z in (0.009, h - 0.009):
        box((w, d, 0.018), (0, 0, z + 0.015), m=case, bev=0.004)
    box((w - 0.036, 0.01, h - 0.036), (0, d / 2 - 0.02, h / 2 + 0.015), m=dark)
    units, z = (1, 2, 1, 2), 0.037
    for u in units:
        uh = u * 0.0445
        box((0.483, 0.006, uh - 0.002), (0, -d / 2 + 0.030, z + uh / 2), m=steel, bev=0.0008)
        box((0.43, d - 0.08, uh - 0.006), (0, 0.01, z + uh / 2), m=dark)
        for sx in (-1, 1):
            for sz in ((-1, 1) if u > 1 else (0,)):
                RS["amp_screw"]((sx * 0.230, -d / 2 + 0.027, z + uh / 2 + sz * 0.030), (radians(90), 0, 0), r=0.0042)
        z += uh + 0.0008
    for sx in (-1, 1):
        for sy in (-1, 1):
            cyl(0.016, 0.015, (sx * 0.23, sy * 0.15, 0.0075), m=RS["mat_rubber"](), seg=24)


def job_cutouts(which=None):
    """The sidebar's small pictures: each item alone, from a little to one side and above, in plain soft light, no floor.
    which: "nam" for the built-in amp's sixteen stacks (nam_<head>_<cab>) instead of CUTOUTS."""
    os.makedirs(os.path.join(OUT, "cutouts"), exist_ok=True)
    for o in scene.objects:
        if o.type in ("MESH", "CURVE", "LIGHT"):
            o.hide_render = True
    bg = next(n for n in scene.world.node_tree.nodes if n.type == "BACKGROUND")
    for l in list(bg.inputs["Color"].links):
        scene.world.node_tree.links.remove(l)
    bg.inputs["Color"].default_value, bg.inputs["Strength"].default_value = (1.0, 0.97, 0.94, 1), 0.35
    for loc, size, watts in (((-2.6, -3.0, 3.2), 2.0, 260), ((3.2, -2.2, 1.6), 2.0, 80), ((0.6, 3.0, 2.8), 1.6, 160)):
        ld = bpy.data.lights.new("studio", "AREA")
        ld.size, ld.energy, ld.color = size, watts, (1.0, 0.95, 0.89)
        o = bpy.data.objects.new("studio", ld)
        scene.collection.objects.link(o)
        o.location = loc
        o.rotation_euler = (Vector((0, 0, 0.5)) - Vector(loc)).to_track_quat("-Z", "Y").to_euler()
        o.visible_camera = False
    r.use_compositing, r.use_border, r.film_transparent = False, False, True
    r.resolution_x, r.resolution_y = 480, 360
    cam.data.dof.use_dof = False
    s = r.image_settings
    for item in (CUTOUTS if which is None else [i["id"] for i in ITEMS["items"] if i["id"].startswith(which + "_")]):
        path = os.path.join(OUT, "cutouts", item + ".png")
        if os.path.exists(path):
            continue
        before = set(bpy.data.objects)
        with group("cut_" + item, (0, 0, 0), (0, 0, radians(-24 if item.startswith("drums") else -32))):
            (plain_rack if item == "unit" else builder(item))()
        if item.startswith("drums"):
            STUDY["bronze_cymbals"]([o for o in bpy.data.objects if o not in before])
        lookdev.strip_logos()
        bpy.context.view_layer.update()
        new = [o for o in bpy.data.objects if o not in before]
        pts = [o.matrix_world @ Vector(c) for o in new if o.type in ("MESH", "CURVE") and not o.hide_render for c in o.bound_box]
        mid = Vector([(min(p[i] for p in pts) + max(p[i] for p in pts)) / 2 for i in range(3)])
        cam.data.lens = 70
        cam.rotation_euler = (radians(82), 0, 0)
        M = cam.rotation_euler.to_matrix().transposed()
        tx, ty = 18.0 / 70 * 0.94, 18.0 / 70 * 0.75 * 0.94
        dist = max(max(abs(q.x) / tx, abs(q.y) / ty) + q.z for q in (M @ (p - mid) for p in pts))
        cam.location = mid + cam.rotation_euler.to_matrix() @ Vector((0, 0, dist))
        wait_for_quiet()
        s.file_format, s.color_mode, s.color_depth = "PNG", "RGBA", "8"
        t = time.time()
        bpy.ops.render.render()
        bpy.data.images["Render Result"].save_render(path)
        TIMES.append(dict(label="cutout " + item, seconds=round(time.time() - t, 2), pixels=480 * 360, samples=SAMPLES))
        print("CUTOUT %-22s %.1f s, %d kB" % (item, time.time() - t, os.path.getsize(path) // 1000), flush=True)
        remove_item(([], new, []))


def job_bordertest():
    """Where Blender puts a crop, and whether a crop's vignette is the whole's: crops against the plate."""
    full = plate_pixels()
    for bx in ([round(v * SCALE) for v in b] for b in ([397, 1472, 369, 293], [2829, 1389, 404, 213], [1101, 937, 333, 251], [4640, 2300, 377, 355])):
        c = load(render(os.path.join(TMP, "bt.png"), bx, mode="RGB", depth="16", label="bordertest"))[..., :3]
        best = min((float(np.abs(full[bx[1] + dy:bx[1] + dy + c.shape[0], bx[0] + dx:bx[0] + dx + c.shape[1]] - c).mean()), dx, dy) for dy in range(-2, 3) for dx in range(-2, 3))
        print("BORDER %s: best offset dx %d dy %d, mean difference %.2f of 255" % (bx, best[1], best[2], best[0] * 255), flush=True)


started = time.time()
try:
    for j in JOBS:
        name, _, arg = j.partition(":")
        if name == "layer":
            for pair in arg.split(","):
                job_layer(*pair.split("="))
        elif name == "pilot":
            run_layers(pilot())
        elif name == "catalogue":
            run_layers(everything())
        elif name == "place":
            run_layers(everything(arg))
        elif name == "kinds":                     # A3: every picture of the spots of these kinds (the Big room's storage, stools)
            run_layers([t for t in everything() if SPOTS[t[0]][1] in arg.split(",")])
        elif name == "list":
            print("\n".join("%s %s" % t for t in (pilot() if arg == "pilot" else everything())))
        elif name == "index":
            pass
        else:
            {"plate": job_plate, "floor": job_floor, "order": job_order, "stoolprobe": job_stoolprobe, "tags": job_tags, "bordertest": job_bordertest,
             "truth": job_truth, "composite": job_composite, "cutouts": job_cutouts}[name](*([arg] if arg else []))
finally:
    write_index()
    tj = os.path.join(OUT, "times.json")
    prev = json.load(open(tj)) if os.path.exists(tj) else []
    json.dump(prev + TIMES, open(tj, "w"), indent=1)
print("DONE in %.1f s, peak RSS %.0f MB" % (time.time() - started, resource.getrusage(resource.RUSAGE_SELF).ru_maxrss / 1048576))

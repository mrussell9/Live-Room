"""The gear of the Stage's rooms: one builder per item id, and the licence check of art/items.json.

Run by art/stage_study.py (exec, in a scene and names it prepares: bpy, json, os, math, radians, cos, Vector, HERE, saved),
for itself and for art/stage_catalogue.py. Imports bpy through art/render.py: a build tool, never part of the app.
"""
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


KIT_FINISH = {"blue": None, "black": ((0.012, 0.012, 0.013), 0.25)}


def drum_kit(finish, with_throne=True):
    before = set(bpy.data.objects)
    with group("kit_centred", (0.115, 0.02, 0)):          # the model's cymbal stands reach further left than right
        RS["drum_kit"]("drums_blue")
    # Ordinary white coated heads on every drum, both sides (owner, 2026-12-11): the model's heads are dark see-through
    # ("Black_transp" on top, "Transparent" underneath) and the bass drum's front head and the toms' centre dots are
    # "Black_Glossy" (0.029 grey; the rims are the darker 0.003 one and stay black). Names gain .001 on a second import.
    coated = pbr("kit_head_coated", (0.80, 0.78, 0.72), rough=0.45, spec=0.35)
    for o in bpy.data.objects:
        if o not in before and o.type == "MESH":
            for slot in o.material_slots:
                m_ = slot.material
                if not m_:
                    continue
                bsdf = m_.node_tree.nodes.get("Principled BSDF") if m_.use_nodes else None
                grey = bsdf.inputs["Base Color"].default_value[0] if bsdf else 0.0
                if m_.name.startswith(("Black_transp", "Transparent")) or (m_.name.startswith("Black_Glossy") and grey > 0.01):
                    slot.material = coated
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


def nolly(head, cab):
    RS["nolly_cab"](cab)
    with group("head", (0, 0.01, RS.get("cab_top", lambda: 0.50)())):
        RS["nolly_head"](head)


def darkglass(cab, pedal=None):
    """The cabinet; with a pedal named (the study's bands do), what RS draws for it on the cab (nothing, with the boards)."""
    RS["darkglass_cab"](cab)
    if pedal:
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
        return lambda: darkglass(*item_id.split("_")[1:])
    if item_id.startswith("nam_"):                              # the built-in amp, as its Amp page draws it (art/nam_amp.py)
        _, h, c = item_id.split("_")
        import nam_amp
        return lambda: nam_amp.stack(RS, h, c)
    if item_id.startswith("plain_"):
        return lambda: centred(0.0, lambda: RS["plain_amp"](item_id.split("_")[1]))
    return {"drums_blue": lambda: drum_kit("blue"), "drums_black": lambda: drum_kit("black"), 
            "keys": lambda: RS["models"].load("keys", RS["PARENTS"][-1]), "mic": lambda: RS["models"].load("mic", RS["PARENTS"][-1])}[item_id]

"""The live room's prototype assets (phase L0, docs/stage-photoreal-plan.md 9.2, 9.6, 9.9): bake and export.

Runs as a hook on the study's own scene, so the export is the approved look and nothing else:

    LIVEROOM_BAND=live0 LIVEROOM_STUDY_BUILD_ONLY=1 LIVEROOM_STUDY_HOOK=art/live_export.py LIVEROOM_LIVE=build-art/live \\
    LOOKDEV_EXPOSURE=-1.0 LOOKDEV_HDRI=0.03 LIVEROOM_AMPS=$T LIVEROOM_LOOKDEV=$T \\
    Blender -b --factory-startup -P art/stage_study.py -- <tmp> 16 600 GPU

Settings (environment): LIVE_LM (lightmap size, 2048), LIVE_LM_SAMPLES (128), LIVE_ENV (environment width, 2048),
LIVE_CHECK_WIDTH (render check width, 1500; 0 skips the check), LIVE_STEPS (any of room,gear,check; default all).

Written to <LIVEROOM_LIVE>.new and moved to <LIVEROOM_LIVE> (git-ignored) in one step when the whole run has succeeded; a
partial run (LIVE_STEPS) or a stopped one leaves the .new folder and does not touch the delivered one:
    room.glb             the room without the band's gear, merged per (material, lightmap), faces nobody can see left out.
                         room.lm<n>.*: a repeating scan (UV 0, in tiles) and a lightmap (UV 1, named in the extras);
                         room.glow.*: lamps and screens, emissive, no lightmap; room.clear.*: glass, alpha blended
    lightmap_<n>.exr     the room's light (Cycles, diffuse, no colour, denoised, half float), the room empty: every lamp but
                         the track spots, direct and bounced; the track spots bounced only (their direct light is the
                         engine's); times each surface's grime, dust and dye lot, which a repeating scan cannot hold.
                         The export stops if one is black or nearly so. A _preview.png beside each
    environment.exr      the empty room from its middle, equirectangular, the fill lamps visible in it, for the gear's
                         ambient light and reflections
    lights.json          the track spots (position, aim, colour, power, cone, blend, size) and the look (exposure, view)
    maps/, maps.json     every picture, with its size, use and texels a metre; the names are those inside the .glb files
    tk_combo_cream.glb   guitar 1's Tone King combo, at its own origin
    tk_board.glb         the Tone King board at its own origin: deck, each pedal its own node, every knob, toggle,
                         footswitch, lamp and the wah's treadle its own node with its pivot on its axis
    controls.json        every control node: pedal, kind, parameter (docs/plugin-pedals.md 8.3), how it moves, its range
    strat_stand.glb      the Strat on its stand (decimated to its budget); mic_stand.glb the mic, stand and headphones
    leads_g1.glb, leads_v1.glb   the leads of those places, in room coordinates
    placements.json      where each item stands in the room (position, turn), from study.json and the board's pose
    cameras.json         the home camera, guitar 1's eye-height view, a close-up on one pedal
    check/               for each camera the original (Cycles, the study scene), the export read back and lit as the
                         engine will light it, and _both: the original above the export
    report.json          sizes, triangles, textures, lightmaps, times, what did not export cleanly
"""
import bpy, bmesh, os, json, math, time, subprocess, shutil
import numpy as np
from math import radians, degrees
from mathutils import Vector, Matrix

scene, R, B, G = HOOK["scene"], HOOK["R"], HOOK["B"], HOOK["G"]         # noqa: F821 (given by stage_study.py)
FINAL = os.path.abspath(os.environ.get("LIVEROOM_LIVE", "build-art/live"))
OUT = FINAL + ".new"                       # written here, moved into place in one step at the very end
if os.path.isdir(OUT):
    shutil.rmtree(OUT)
BOARDS_ONLY = os.environ.get("LIVE_STEPS") in ("boards", "boards,check")          # the four boards (and the close-up's check), the rest of the delivery as it was
if BOARDS_ONLY:
    shutil.copytree(FINAL, OUT)
LM = int(os.environ.get("LIVE_LM", "2048"))
LM_SAMPLES = int(os.environ.get("LIVE_LM_SAMPLES", "128"))
ENV_W = int(os.environ.get("LIVE_ENV", "2048"))
CHECK_W = int(os.environ.get("LIVE_CHECK_WIDTH", "1500"))
STEPS = set((os.environ.get("LIVE_STEPS") or "room,gear,boards,check").split(","))
os.makedirs(OUT, exist_ok=True)
os.makedirs(os.path.join(OUT, "check"), exist_ok=True)
os.makedirs(os.path.join(OUT, "maps"), exist_ok=True)
MAPS = [m for m in json.load(open(os.path.join(OUT, "maps.json")))["maps"] if m["usedBy"] != ["boards"]] if BOARDS_ONLY else []      # every map written, its size and use (maps.json)
REPORT = {"settings": {"lightmap": LM, "lightmapSamples": LM_SAMPLES, "environment": ENV_W}, "notClean": [], "times": {}}
BUDGET = {"room": 250000, "guitar": 40000, "amp": 30000, "board": None, "mic": 15000}      # (a board is never thinned: its print is geometry)
T0 = time.time()


def band_app_running():
    lines = subprocess.run(["ps", "-axo", "comm"], capture_output=True, text=True).stdout.splitlines()
    return any(l.strip().endswith("/Contents/MacOS/Live Room") and "/build-drums/" not in l for l in lines)


def guard(what):
    if band_app_running():
        raise SystemExit("STOPPED before %s: the band's app is running. Baking paused." % what)


def note(msg):
    print("NOTE: " + msg, flush=True)
    REPORT["notClean"].append(msg)


def lap(name, t):
    REPORT["times"][name] = round(time.time() - t, 1)
    print("TIME %-20s %7.1f s" % (name, time.time() - t), flush=True)


# ----------------------------------------------------------------------------- what is what
TOPS = {o.name: o for o in scene.objects if o.parent is None}
SIDS = {st["id"] for st in R["stations"]}


def tree(o):
    return [o] + list(o.children_recursive)


def drawn(objs):
    return [o for o in objs if o.type in ("MESH", "CURVE") and not o.hide_render]


def top_of(prefix):
    return next(o for n, o in TOPS.items() if n.startswith(prefix))


AMP = top_of("g1.amp_toneking")
BOARD = next(o for n, o in TOPS.items() if n.startswith("board_toneking"))
GUITAR = top_of("g1.stand_strat")
MIC = top_of("v1.mic_")
PHONES = [o for o in TOPS.values() if o.name.startswith("headphones") and o.get("station") == "v1"]
LEADS = [o for o in scene.objects if o.get("lead")]
PLUGS = [o for o in TOPS.values() if o.name.startswith("plug")]
LEADS_WRONG = __import__("pedals").check_cables()          # every lead meets its jacks and stays whole: asked now, while the floor and rugs it lies on still have their names
print("LEADS of the room: %s" % (LEADS_WRONG or "clear"), flush=True)


def plugs_of(lead):
    """The plug tubes at a lead's two ends (drawn unparented by pedals.lead)."""
    sp = lead.data.splines[0].points
    ends = [Vector(sp[0].co[:3]), Vector(sp[-1].co[:3])]
    out = []
    for p in PLUGS:
        c = p.matrix_world.translation
        if min((c - e).length for e in ends) < 0.06:
            out.append(p)
    return out


def lead_place(lead):
    names = (lead.get("a", ""), lead.get("b", ""))
    for o in (AMP, BOARD, GUITAR):
        inside = {c.name for c in tree(o)}
        if any(n in inside for n in names):
            return "g1"
    if lead.name.startswith(("lead_mic", "lead_headphones")):
        return "v1"
    if lead.name.startswith("lead_multicore"):
        return "room"
    return "other"


GEAR = set()
for o in [AMP, BOARD, GUITAR, MIC] + PHONES:
    GEAR |= set(tree(o))
for st in SIDS:                                             # every other place's gear, the kit and its overheads
    for n, o in TOPS.items():
        if n.startswith(st + ".") or o.get("station") == st or n.startswith("oh"):
            GEAR |= set(tree(o))
LEAD_PLACE = {l.name: lead_place(l) for l in LEADS}
for l in LEADS:
    if LEAD_PLACE[l.name] != "room":
        GEAR.add(l)
        GEAR |= set(plugs_of(l))
ROOM = [o for o in drawn(scene.objects) if o not in GEAR]
TRACKS = [o for o in scene.objects if o.type == "LIGHT" and o.name.startswith("track")]


# ----------------------------------------------------------------------------- materials
SIMPLE = {"BSDF_PRINCIPLED", "OUTPUT_MATERIAL"}


def principled(m):
    return next((n for n in m.node_tree.nodes if n.type == "BSDF_PRINCIPLED"), None) if m and m.use_nodes else None


def kind_of(m):
    """plain: constants only (the exporter keeps them); uvimage: image maps on the model's own UVs (passed through);
    bake: anything else (procedural, box-projected, mixed)."""
    if not m or not m.use_nodes:
        return "plain"
    kinds = {n.type for n in m.node_tree.nodes}
    if kinds <= SIMPLE:
        return "plain"
    ok = SIMPLE | {"TEX_IMAGE", "NORMAL_MAP", "SEPRGB", "SEPARATE_COLOR", "UVMAP", "GROUP"}     # (GROUP: the importer's settings)
    if kinds <= ok and all(n.projection == "FLAT" for n in m.node_tree.nodes if n.type == "TEX_IMAGE"):
        return "uvimage"
    return "bake"


def realise(objs):
    """Curves to meshes, modifiers applied, every mesh its own (no shared data). Returns the meshes, same order."""
    out = []
    for o in objs:
        if o.type == "CURVE":
            dg = bpy.context.evaluated_depsgraph_get()
            me = bpy.data.meshes.new_from_object(o.evaluated_get(dg))
            n = bpy.data.objects.new(o.name + "_mesh", me)
            for c in o.users_collection:
                c.objects.link(n)
            n.matrix_world = o.matrix_world.copy()
            n.parent = o.parent
            n.matrix_parent_inverse = o.matrix_parent_inverse.copy()
            n.matrix_world = o.matrix_world.copy()
            for k in o.keys():
                n[k] = o[k]
            o.hide_render = o.hide_viewport = True
            out.append(n)
            continue
        if o.data.users > 1:
            o.data = o.data.copy()
        if o.modifiers:
            dg = bpy.context.evaluated_depsgraph_get()
            me = bpy.data.meshes.new_from_object(o.evaluated_get(dg))
            o.modifiers.clear()
            o.data = me
        out.append(o)
    turned = sum(outward(o) for o in out)
    if turned:
        print("TURNED %d inside-out meshes the right way round" % turned, flush=True)
    return out


def outward(o):
    """Turn a closed mesh's faces outward. build_room.box() winds its boxes inwards: Cycles draws both sides alike, so no
    render shows it, but a bake takes the light on the side the normal points to, which was inside the box: black."""
    if o.data.has_custom_normals or not len(o.data.polygons):
        return 0
    bm = bmesh.new()
    bm.from_mesh(o.data)
    bad = 0
    if all(e.is_manifold for e in bm.edges):
        was = [f.normal.copy() for f in bm.faces]
        bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
        bad = sum(1 for a, f in zip(was, bm.faces) if a.dot(f.normal) < 0)
        if bad:
            bm.to_mesh(o.data)
    bm.free()
    return 1 if bad else 0


def uv_layers(o, names=("UVMap",)):
    """Exactly these UV layers, in order; an existing first layer is kept as the first."""
    me = o.data
    while len(me.uv_layers) > 1 and len(me.uv_layers) > len(names):
        me.uv_layers.remove(me.uv_layers[-1])
    if not me.uv_layers:
        me.uv_layers.new(name=names[0])
    me.uv_layers[0].name = names[0]
    for n in names[1:]:
        if n not in me.uv_layers:
            me.uv_layers.new(name=n)


def set_uv(objs, name):
    for o in objs:
        o.data.uv_layers.active = o.data.uv_layers[name]
        for l in o.data.uv_layers:
            l.active_render = l.name == name


def select_only(objs, active=None):
    bpy.ops.object.select_all(action="DESELECT")
    for o in objs:
        o.hide_set(False)
        o.hide_viewport = False
        o.select_set(True)
    bpy.context.view_layer.objects.active = active or objs[0]


def project(objs, face_test, margin=0.003, angle=66.0):
    """Smart UV project the faces passing face_test(obj, polygon) across objs, into their active UV layer, packed
    together in one 0..1 square. Other faces keep their UVs."""
    objs = [o for o in objs if any(face_test(o, p) for p in o.data.polygons)]
    if not objs:
        return
    for o in objs:                      # faces, and their edges and corners: edit mode rebuilds the faces' from those
        me = o.data
        me.polygons.foreach_set("select", np.array([face_test(o, p) for p in me.polygons], bool))
        me.vertices.foreach_set("select", np.zeros(len(me.vertices), bool))
        me.edges.foreach_set("select", np.zeros(len(me.edges), bool))
    select_only(objs)
    bpy.context.tool_settings.mesh_select_mode = (False, False, True)
    bpy.ops.object.mode_set(mode="EDIT")
    bpy.ops.uv.smart_project(angle_limit=radians(angle), island_margin=margin, area_weight=0.0, correct_aspect=True, scale_to_bounds=False)
    bpy.ops.object.mode_set(mode="OBJECT")


def new_image(name, size, colour=True, float_=False):
    im = bpy.data.images.new(name, size, size, alpha=False, float_buffer=float_)
    im.colorspace_settings.name = "sRGB" if colour else "Non-Color"
    return im


def image_node(m, im):
    n = m.node_tree.nodes.new("ShaderNodeTexImage")
    n.image = im
    n.name = n.label = "__bake"
    m.node_tree.nodes.active = n
    return n


def clear_bake_nodes(mats):
    for m in mats:
        if m and m.use_nodes:
            for n in [n for n in m.node_tree.nodes if n.name.startswith("__bake")]:
                m.node_tree.nodes.remove(n)


def emission_copy(m, socket):
    """A copy of m whose surface is one input of its Principled shader, as emission (what that input sees)."""
    c = m.copy()
    c.name = "%s__%s" % (m.name, socket)
    nt = c.node_tree
    pb = principled(c)
    out = next(n for n in nt.nodes if n.type == "OUTPUT_MATERIAL" and n.is_active_output)
    em = nt.nodes.new("ShaderNodeEmission")
    em.inputs["Strength"].default_value = 1.0
    if socket is None:                               # plain white: which texels a surface covers
        em.inputs["Color"].default_value = (1, 1, 1, 1)
        nt.links.new(em.outputs["Emission"], out.inputs["Surface"])
        return c
    if pb is None:                                   # no Principled shader: a mid grey, reported by bake_maps
        em.inputs["Color"].default_value = (0.5, 0.5, 0.5, 1) if socket == "Base Color" else (0.5 if socket == "Roughness" else 0.0,) * 3 + (1,)
        nt.links.new(em.outputs["Emission"], out.inputs["Surface"])
        return c
    inp = pb.inputs[socket]
    if inp.is_linked:
        nt.links.new(inp.links[0].from_socket, em.inputs["Color"])
    else:
        v = inp.default_value
        em.inputs["Color"].default_value = (*v[:3], 1) if hasattr(v, "__len__") else (v, v, v, 1)
    nt.links.new(em.outputs["Emission"], out.inputs["Surface"])
    return c


# ----------------------------------------------------------------------------- what materials know of their object
RND = {}
for _i in bpy.context.evaluated_depsgraph_get().object_instances:       # Object Info's Random, before names change
    if not _i.is_instance:
        RND[_i.object.original.name] = _i.random_id / 4294967295.0


def remember(o, frame="local"):
    """Write down, on the points, what the materials ask of the object itself (Object and Generated coordinates, Object
    Info's Random), so that the answers outlive a join. Call before joining or changing transforms."""
    me = o.data
    n = len(me.vertices)
    co = np.empty(n * 3, np.float32)
    me.vertices.foreach_get("co", co)
    co = co.reshape(-1, 3)
    lo, size = co.min(0), np.maximum(np.ptp(co, axis=0), 1e-9)
    rnd = RND.get(o.name, RND.get(o.name.replace("_mesh", ""), 0.5))
    for name, v in (("lr_obj", co), ("lr_gen", (co - lo) / size), ("lr_rnd", np.full((n, 3), rnd, np.float32))):
        a = me.attributes.get(name) or me.attributes.new(name, "FLOAT_VECTOR", "POINT")
        a.data.foreach_set("vector", v.astype(np.float32).ravel())


def rewire(m):
    """Make a material read those notes instead of its object."""
    if not m or not m.use_nodes or m.get("lr_rewired"):
        return
    nt = m.node_tree
    for n in list(nt.nodes):
        for node, sock, att, out in (("TEX_COORD", "Object", "lr_obj", "Vector"), ("TEX_COORD", "Generated", "lr_gen", "Vector"),
                                     ("OBJECT_INFO", "Random", "lr_rnd", "Fac")):
            if n.type == node and n.outputs[sock].is_linked:
                a = nt.nodes.new("ShaderNodeAttribute")
                a.attribute_type, a.attribute_name = "GEOMETRY", att
                for l in list(n.outputs[sock].links):
                    nt.links.new(a.outputs[out], l.to_socket)
    m["lr_rewired"] = True


def forget(objs):
    for o in objs:
        for k in ("lr_obj", "lr_gen", "lr_rnd"):
            if k in o.data.attributes:
                o.data.attributes.remove(o.data.attributes[k])


# ----------------------------------------------------------------------------- maps
def pixels(im):
    a = np.empty(im.size[0] * im.size[1] * 4, np.float32)
    im.pixels.foreach_get(a)
    return a.reshape(im.size[1], im.size[0], 4)


def to_srgb(a):
    a = np.clip(a, 0, 1)
    return np.where(a <= 0.0031308, a * 12.92, 1.055 * np.power(a, 1 / 2.4) - 0.055)


def to_linear(a):
    return np.where(a <= 0.04045, a / 12.92, np.power((a + 0.055) / 1.055, 2.4))


def shrink(a, size):
    """Box-average an image array down to size x size (a power-of-two step)."""
    while a.shape[0] > size:
        a = (a[0::2, 0::2] + a[1::2, 0::2] + a[0::2, 1::2] + a[1::2, 1::2]) / 4
    return a


def write_map(name, kind, rgb, use, density=None, alpha=None):
    """One map as maps/<name>_<kind>.png (8 bit; basecolor in sRGB, the others plain numbers), listed in maps.json. The
    same name is the picture's name inside the .glb. rgb holds the file's own numbers."""
    full = "%s_%s" % (name, kind)
    h, w = rgb.shape[:2]
    im = bpy.data.images.new(full, w, h, alpha=alpha is not None)
    im.colorspace_settings.name = "sRGB" if kind == "basecolor" else "Non-Color"
    if alpha is not None:
        im.alpha_mode = "CHANNEL_PACKED"                     # the colour under a hole is kept, so edges do not darken
    a = np.ones((h, w, 4), np.float32)
    a[..., :3] = np.clip(rgb, 0, 1)
    if alpha is not None:
        a[..., 3] = alpha
    im.pixels.foreach_set(a.ravel())
    im.filepath_raw = os.path.join(OUT, "maps", full + ".png")
    im.file_format = "PNG"
    im.save()
    MAPS.append({"map": full, "file": "maps/%s.png" % full, "size": [w, h], "kind": kind, "colourSpace": "sRGB" if kind == "basecolor" else "linear",
                 "usedBy": use, "texelsPerMetre": density, "bytesPng": os.path.getsize(im.filepath_raw)})
    return im


def mapped_material(name, maps, factor=(1, 1, 1), rough=1.0, metal=0.0, spec=0.5, clearcoat=0.0):
    """A material the exporter understands whole: maps is {basecolor, orm, normal} (any may be missing)."""
    mat = bpy.data.materials.new(name)
    mat.use_nodes = True
    nt = mat.node_tree
    pb = principled(mat)
    new, link = nt.nodes.new, nt.links.new
    pb.inputs["Specular"].default_value = spec
    pb.inputs["Clearcoat"].default_value = clearcoat
    if "basecolor" in maps:
        t = new("ShaderNodeTexImage")
        t.image = maps["basecolor"]
        if min(factor) < 0.999:
            mul = new("ShaderNodeMix")                      # the exporter reads this one as baseColorFactor
            mul.data_type, mul.blend_type = "RGBA", "MULTIPLY"
            mul.inputs[0].default_value = 1.0
            mul.inputs[7].default_value = (*[min(1.0, float(f)) for f in factor], 1)
            link(t.outputs["Color"], mul.inputs[6])
            link(mul.outputs[2], pb.inputs["Base Color"])
        else:
            link(t.outputs["Color"], pb.inputs["Base Color"])
    else:
        pb.inputs["Base Color"].default_value = (*factor, 1)
    if "orm" in maps:
        t = new("ShaderNodeTexImage")
        t.image = maps["orm"]
        sep = new("ShaderNodeSeparateColor")
        link(t.outputs["Color"], sep.inputs["Color"])
        link(sep.outputs["Green"], pb.inputs["Roughness"])
        link(sep.outputs["Blue"], pb.inputs["Metallic"])
    else:
        pb.inputs["Roughness"].default_value, pb.inputs["Metallic"].default_value = rough, metal
    if "normal" in maps:
        t = new("ShaderNodeTexImage")
        t.image = maps["normal"]
        nm = new("ShaderNodeNormalMap")
        link(t.outputs["Color"], nm.inputs["Color"])
        link(nm.outputs["Normal"], pb.inputs["Normal"])
    return mat


# the scans repeat across the room instead of being baked out wall by wall: one set each, however large the surface
TILE_SIZE = {"wood_floor": (2048, 1024, 512), "oak_veneer_01": (1024, 1024, 512), "sapele_veneer": (512, 512, 256),      # colour, normal, orm
             "white_plaster_02": (512, 512, 256), "dark_wooden_planks": (1024, 512, 256), "rough_linen": (512, 512, 256)}


def tile_sets(mats):
    """For every material lookdev.surface() built: the shared maps of its scan and a material using them.
    Returns {old material: (new material, metres, rotation)}. What the scan does not hold (grime where surfaces meet, dust,
    each panel's dye lot) is slow across the surface and goes into the lightmap."""
    users = {}
    for m in mats:
        if m.get("lr_surface"):
            r = json.loads(m["lr_surface"])
            users.setdefault(r["diff"], []).append((m, r))
    out = {}
    for diff, us in sorted(users.items()):
        key = os.path.basename(diff).split("_diff")[0] if "_diff" in os.path.basename(diff) else os.path.basename(os.path.dirname(diff))
        size, nsize, osize = TILE_SIZE[key]
        r0 = us[0][1]

        def load(f):                       # (the box projection lays a whole picture on a whole tile, whatever its shape)
            im = bpy.data.images.load(f, check_existing=False)
            if im.size[0] != 2048 or im.size[1] != 2048:
                im.scale(2048, 2048)
            return pixels(im)[..., :3]

        s = np.max([r["colour"] for _, r in us], axis=0)
        lin = to_linear(load(diff))
        if r0["sat"] != 1.0:
            v = lin.max(-1, keepdims=True)
            sat = 1 - lin.min(-1, keepdims=True) / np.maximum(v, 1e-6)
            lin = v - (v - lin) * np.where(sat > 0, np.minimum(sat * r0["sat"], 1) / np.maximum(sat, 1e-6), 1)
        lin = shrink(lin / np.maximum(np.array(r0["mean"]), 1e-4) * s, size)
        names = sorted(m.name for m, _ in us)
        per_m = lambda px: round(px / min(r["metres"] for _, r in us))
        maps = {"basecolor": write_map("tile_" + key, "basecolor", to_srgb(lin), names, per_m(size))}
        lo, hi = np.mean([r["roughRange"] for _, r in us], axis=0)
        ro = shrink(load(r0["rough"])[..., :1], osize) * (hi - lo) + lo
        maps["orm"] = write_map("tile_" + key, "orm", np.concatenate([np.ones_like(ro), ro, np.zeros_like(ro)], -1), names, per_m(osize))
        n = load(r0["nor"]) * 2 - 1
        k = max(r["normal"] for _, r in us)
        n[..., :2] *= k
        if r0.get("disp"):                             # the scan's height as well, as the bump it was (0.4 of 2 mm)
            h = load(r0["disp"])[..., 0]
            step = r0["metres"] / h.shape[0]
            n[..., 0] -= 0.4 * 0.002 * (np.roll(h, -1, 1) - np.roll(h, 1, 1)) / (2 * step)
            n[..., 1] -= 0.4 * 0.002 * (np.roll(h, -1, 0) - np.roll(h, 1, 0)) / (2 * step)
        n = shrink(n, nsize)
        n /= np.maximum(np.linalg.norm(n, axis=-1, keepdims=True), 1e-6)
        maps["normal"] = write_map("tile_" + key, "normal", n * 0.5 + 0.5, names, per_m(nsize))
        over = float((lin > 1).mean())
        if over > 0.002:
            note("tile_%s: %.1f%% of its colour is over 1 and clipped" % (key, 100 * over))
        for m, r in us:
            out[m] = (mapped_material("room_" + m.name.replace(".", "_"), maps, np.array(r["colour"]) / s, spec=0.4), r["metres"], r["rot"])
    return out


def box_uv(o, test, metres, rot=0.0, layer="UVMap"):
    """UVs for a repeating map as Cycles' box projection lays it: by each face's main direction, in metres."""
    me = o.data
    nl, np_ = len(me.loops), len(me.polygons)
    co = np.empty(len(me.vertices) * 3, np.float32)
    me.vertices.foreach_get("co", co)
    co = co.reshape(-1, 3)
    vi = np.empty(nl, np.int32)
    me.loops.foreach_get("vertex_index", vi)
    no = np.empty(np_ * 3, np.float32)
    me.polygons.foreach_get("normal", no)
    tot = np.empty(np_, np.int32)
    me.polygons.foreach_get("loop_total", tot)
    pick = np.array([test(o, p) for p in me.polygons], bool)
    poly = np.repeat(np.arange(np_), tot)
    axis = np.abs(no.reshape(-1, 3)).argmax(1)[poly]
    c = co[vi] / metres
    a = radians(rot)
    c = np.stack([c[:, 0] * math.cos(a) - c[:, 1] * math.sin(a), c[:, 0] * math.sin(a) + c[:, 1] * math.cos(a), c[:, 2]], 1)
    u = np.where(axis == 0, c[:, 1], np.where(axis == 1, c[:, 0], c[:, 1]))
    v = np.where(axis == 2, c[:, 0], c[:, 2])
    uv = np.empty(nl * 2, np.float32)
    lay = me.uv_layers[layer]
    lay.data.foreach_get("uv", uv)
    uv = uv.reshape(-1, 2)
    sel = pick[poly]
    uv[sel] = np.stack([u, v], 1)[sel]
    lay.data.foreach_set("uv", uv.ravel())


def isolate(objs):
    """Hide every other object from the render while a map is baked. Returns the undo."""
    keep = set(o.name for o in objs)
    hid = [o for o in scene.objects if o.name not in keep and not o.hide_render]
    for o in hid:
        o.hide_render = True

    def undo():
        for o in hid:
            o.hide_render = False
    return undo


def bake_into(o, im, kind, samples, margin, **kw):
    """Bake one object, every material of it into im."""
    ms = [s.material for s in o.material_slots if s.material]
    for m in ms:
        image_node(m, im)
    select_only([o])
    scene.render.engine = "CYCLES"
    scene.cycles.samples = samples
    bpy.ops.object.bake(type=kind, margin=margin, use_clear=True, **kw)
    clear_bake_nodes(ms)


def swapped(o, fn):
    """Each material of o replaced by fn(material) (a copy); returns the undo."""
    old = [s.material for s in o.material_slots]
    new = {m: fn(m) for m in set(old) if m}
    for s in o.material_slots:
        s.material = new.get(s.material)

    def undo():
        for s, m in zip(o.material_slots, old):
            s.material = m
        for c in new.values():
            bpy.data.materials.remove(c)
    return undo


def bake_maps(o, size, name, use, orm_size=None, samples=16, density=None, isolated=True, clearcoat=0.0, normal_size=None):
    """Bake every material of one object, whose UVs are laid out in its active layer, to one set of maps. A channel
    that hardly varies becomes a number instead of a map. Returns the material."""
    t = time.time()
    unhide = isolate([o]) if isolated else (lambda: None)
    got = {}
    margin = max(4, size // 256)
    for chan, socket in (("base", "Base Color"), ("rough", "Roughness"), ("metal", "Metallic")):
        im = new_image("%s__%s" % (name, chan), size, False, True)
        back = swapped(o, lambda m: emission_copy(m, socket))
        bake_into(o, im, "EMIT", samples, margin)
        back()
        got[chan] = pixels(im)[..., :3]
        bpy.data.images.remove(im)
    im = new_image(name + "__cover", size, False, True)
    back = swapped(o, lambda m: emission_copy(m, None))
    bake_into(o, im, "EMIT", 1, 0)
    back()
    cover = pixels(im)[..., 0] > 0.5
    bpy.data.images.remove(im)
    im = new_image(name + "__normal", size, False, True)
    bake_into(o, im, "NORMAL", samples, margin, normal_space="TANGENT")
    nor = pixels(im)[..., :3]
    bpy.data.images.remove(im)
    unhide()
    flat = lambda a, tol: float(np.abs(a[cover] - a[cover].mean(0)).mean()) < tol
    mean = lambda a: a[cover].mean(0)
    maps, kw = {}, {}
    if flat(got["base"], 0.003):
        kw["factor"] = tuple(float(c) for c in mean(got["base"]))
    else:
        maps["basecolor"] = write_map(name, "basecolor", to_srgb(got["base"]), use, density)
    if flat(got["rough"], 0.012) and flat(got["metal"], 0.01):
        kw["rough"], kw["metal"] = float(mean(got["rough"])[0]), float(mean(got["metal"])[0])
    else:
        orm = np.concatenate([np.ones_like(got["rough"][..., :1]), got["rough"][..., :1], got["metal"][..., :1]], -1)
        maps["orm"] = write_map(name, "orm", shrink(orm, orm_size or size // 2), use, density and density // 2)
    if not flat(nor, 0.004):
        maps["normal"] = write_map(name, "normal", shrink(nor, normal_size or size), use, density and density * (normal_size or size) // size)
    lap("bake " + name, t)
    return mapped_material(name, maps, clearcoat=clearcoat, **kw)


def constants_only(m, spec=None):
    """Materials the exporter would drop or spoil, as plain numbers: the microphone's old diffuse-plus-glossy shaders,
    and the faint noise in the roughness of chrome. Returns the material to use."""
    nt = m.node_tree
    pb = principled(m)
    if pb is None:
        d = next((n for n in nt.nodes if n.type == "BSDF_DIFFUSE"), None)
        g = next((n for n in nt.nodes if n.type == "BSDF_GLOSSY"), None)
        dc = d.inputs["Color"].default_value[:3] if d else (0, 0, 0)
        gc = g.inputs["Color"].default_value[:3] if g else (0, 0, 0)
        shiny = max(gc) > max(dc)
        return mapped_material(m.name + "_plain", {}, gc if shiny else dc, rough=(g or d).inputs["Roughness"].default_value, metal=1.0 if shiny else 0.0)
    r = pb.inputs["Roughness"]
    others = any(pb.inputs[k].is_linked for k in ("Base Color", "Metallic", "Normal"))
    if r.is_linked and r.links[0].from_node.type == "MAP_RANGE" and not others:
        mr = r.links[0].from_node
        v = (mr.inputs["To Min"].default_value + mr.inputs["To Max"].default_value) / 2
        if pb.inputs["Anisotropic"].default_value > 0.01:          # brushed metal: its streaks, as a repeating map
            c = mapped_material(m.name + "_brushed", {"orm": brushed_map(round(v, 2))}, tuple(pb.inputs["Base Color"].default_value[:3]))
            c["lr_brushed"] = True
            note("%s: the stretched highlight of brushed metal (anisotropy) is not exported by Blender 3.6; its streaks are kept in the roughness" % m.name)
            return c
        return mapped_material(m.name + "_plain", {}, tuple(pb.inputs["Base Color"].default_value[:3]), rough=v, metal=pb.inputs["Metallic"].default_value,
                               clearcoat=pb.inputs["Clearcoat"].default_value)
    return None


BRUSHED = {}
BRUSHED_M = 0.12            # one copy of the streaks covers this many metres


def brushed_map(rough, size=512):
    """Streaks along u, repeating: the roughness of amps.mat_brushed (0.8 to 1.25 of its value)."""
    if rough not in BRUSHED:
        g = np.random.default_rng(7)
        rows = np.zeros((size, size))
        for cells, amp in ((2, 1.0), (4, 0.5), (8, 0.25)):           # slow along the streak, quick across it
            k = g.random((size, cells))
            x = np.arange(size) / size * cells
            i = x.astype(int)
            f = (x - i) * (x - i) * (3 - 2 * (x - i))
            rows += amp * (k[:, i] * (1 - f) + k[:, (i + 1) % cells] * f)
        rows = (rows - rows.min()) / np.ptp(rows)
        r = (rough * (0.8 + 0.45 * rows))[..., None]
        BRUSHED[rough] = write_map("tile_brushed_%03d" % round(rough * 100), "orm", np.concatenate([np.ones_like(r), r, np.ones_like(r)], -1), ["brushed metal, roughness %.2f" % rough], round(size / BRUSHED_M))
    return BRUSHED[rough]


FINE_M, FINE = 0.06, {}


def periodic(rng, size, across, along, octaves=3):
    """Smooth repeating noise, 0 to 1, about 0.5: cells across the picture's rows and along its columns."""
    out, total = np.zeros((size, size)), 0.0
    smooth = lambda x: x * x * (3 - 2 * x)
    for k in range(octaves):
        ny, nx, amp = min(size, across * 2 ** k), min(size, along * 2 ** k), 0.5 ** k
        g = rng.random((ny, nx))
        y, x = np.arange(size) / size * ny, np.arange(size) / size * nx
        iy, ix = y.astype(int), x.astype(int)
        fy, fx = smooth(y - iy)[:, None], smooth(x - ix)[None]
        at = lambda a, b: g[(iy + a) % ny][:, (ix + b) % nx]
        out += amp * ((at(0, 0) * (1 - fx) + at(0, 1) * fx) * (1 - fy) + (at(1, 0) * (1 - fx) + at(1, 1) * fx) * fy)
        total += amp
    return out / total


def fine_material(m):
    """The pedals' brushed plates (pedal_shapes.brushed) and the wah's tread, on two pictures all the boards share: the
    brushing 6 cm wide, streaks along u, as a light and dark to multiply a colour by and as roughness; the tread's grain."""
    pb = principled(m)
    if m.get("lr_tread"):
        if "tread" not in FINE:
            h = periodic(np.random.default_rng(11), 512, 54, 54, 2)
            step = FINE_M / 512
            gx, gy = [(np.roll(h, -1, a) - np.roll(h, 1, a)) * 0.0002 / (2 * step) for a in (1, 0)]
            n = np.stack([-gx, -gy, np.ones_like(gx)], -1)
            n /= np.linalg.norm(n, axis=-1, keepdims=True)
            FINE["tread"] = write_map("tile_pedal_tread", "normal", n * 0.5 + 0.5, ["boards"], round(512 / FINE_M))
        c = mapped_material(m.name + "_fine", {"normal": FINE["tread"]}, tuple(pb.inputs["Base Color"].default_value[:3]), rough=pb.inputs["Roughness"].default_value, metal=0.0)
        c["lr_along"] = "X"
        return c
    grain = 0.045
    if "brush" not in FINE:
        t = np.clip((periodic(np.random.default_rng(5), 1024, 312, 4) - 0.3) / 0.4, 0, 1)[..., None]
        light = (1 - grain + 2 * grain * t) / (1 + grain)
        FINE["brush"] = {"basecolor": write_map("tile_pedal_brushing", "basecolor", to_srgb(np.repeat(light, 3, -1)), ["boards"], round(1024 / FINE_M)),
                         "orm": write_map("tile_pedal_brushing", "orm", np.concatenate([np.ones_like(t), 0.31 + 0.13 * t, np.full_like(t, 0.36)], -1), ["boards"], round(1024 / FINE_M))}
    r, g, b, x = m["lr_fine"]
    c = mapped_material(m.name + "_fine", FINE["brush"], tuple(v * (1 + grain) for v in (r, g, b)))
    c["lr_along"] = "X" if x > 0.5 else "Y"
    return c


AMP_TILES, PALETTE = {}, {}


def amp_material(m):
    """An amp's covering, cloth or mesh (amp_shapes.MATS): its colour on a repeating picture all the amps share, with the
    picture's own see-through part. The amps' shapes already carry the picture's coordinates in real size."""
    import amp_shapes as A
    name, s = m["lr_tile"], A.MATS[m.name.split(".")[0][len("amp2_"):]]
    if name not in AMP_TILES:
        t = A.tile(name)
        shape = (t["colour"] if t["colour"] is not None else t["alpha"]).shape[:2]
        px = round(shape[1] / t["size"][0])
        AMP_TILES[name] = {"basecolor": write_map("tile_amp_" + name, "basecolor", to_srgb(t["colour"] if t["colour"] is not None else np.ones((*shape, 3))), ["amps"], px, alpha=t["alpha"])}
        if t["normal"] is not None:
            AMP_TILES[name]["normal"] = write_map("tile_amp_" + name, "normal", t["normal"], ["amps"], px)
    c = mapped_material(m.name + "_tile", AMP_TILES[name], s["colour"], rough=s["rough"], metal=s["metal"])
    if A.tile(name)["alpha"] is not None:
        pb = principled(c)
        im = next(n for n in c.node_tree.nodes if n.type == "TEX_IMAGE" and n.image == AMP_TILES[name]["basecolor"])
        c.node_tree.links.new(im.outputs["Alpha"], pb.inputs["Alpha"])
        c.blend_method = "BLEND"
    return c


def palette():
    """One material for all the amps' plain colours (amp_shapes.palette): fewer draws an amp."""
    if not PALETTE:
        import amp_shapes as A
        where, colour, orm = A.palette()
        maps = {"basecolor": write_map("amp_colours", "basecolor", to_srgb(colour), ["amps"]), "orm": write_map("amp_colours", "orm", orm, ["amps"])}
        PALETTE.update(where=where, material=mapped_material("amp_colours", maps))
    return PALETTE


def is_emissive(m):
    p = principled(m)
    return bool(p) and p.inputs["Emission Strength"].default_value > 0 and max(p.inputs["Emission"].default_value[:3]) > 0


def hard_edges(o):
    """Write a mesh's smoothing angle into its edges. A joined mesh has one angle, the first part's, so without this a nut
    came out round and a plug's steps melted together (seen in the close-up)."""
    me = o.data
    if me.has_custom_normals:
        return
    if me.use_auto_smooth and me.auto_smooth_angle < math.pi - 0.001:
        bm = bmesh.new()
        bm.from_mesh(me)
        for e in bm.edges:
            if len(e.link_faces) == 2 and e.calc_face_angle(0.0) > me.auto_smooth_angle:
                e.smooth = False
        bm.to_mesh(me)
        bm.free()
    elif not me.use_auto_smooth:                            # (no angle: its marked edges were not used either)
        me.edges.foreach_set("use_edge_sharp", [False] * len(me.edges))
    me.use_auto_smooth, me.auto_smooth_angle = True, math.pi


def join(objs, name):
    """Join meshes into one object (the first), named name. Returns it."""
    objs = [o for o in objs if o.type == "MESH"]
    if not objs:
        return None
    for o in objs:
        hard_edges(o)
    select_only(objs, objs[0])
    if len(objs) > 1:
        bpy.ops.object.join()
    o = bpy.context.view_layer.objects.active
    o.name = name
    o.data.name = name
    return o


def tris(objs):
    n = 0
    for o in objs:
        if o.type == "MESH":
            o.data.calc_loop_triangles()
            n += len(o.data.loop_triangles)
    return n


def export(objs, path, extras=True):
    for o in objs:                 # triangles out, so the exporter can compute tangents (it refuses n-gons)
        if o.type == "MESH" and not any(m.type == "TRIANGULATE" for m in o.modifiers):
            md = o.modifiers.new("tris", "TRIANGULATE")
            md.keep_custom_normals = True
    select_only(objs)
    bpy.ops.export_scene.gltf(filepath=path, export_format="GLB", use_selection=True, export_apply=True, export_yup=True,
                              export_texcoords=True, export_normals=True, export_tangents=True, export_materials="EXPORT",
                              export_image_format="AUTO", export_extras=extras, export_lights=False, export_cameras=False)
    shapes_only(path)
    REPORT.setdefault("models", {})[os.path.basename(path)] = inspect_glb(path)
    return os.path.getsize(path)


# ----------------------------------------------------------------------------- cameras
def view_camera(v):
    """A study view as a camera record: position, target (along the view at its focus distance), up, lens, sensor."""
    pos = Vector(v["pos"])
    rot = (radians(90 + v["pitch"]), 0, radians(v["heading"]))
    fwd = Vector((0, 0, -1))
    fwd.rotate(__import__("mathutils").Euler(rot))
    focus = v.get("focus")
    dist = (Vector(focus) - pos).dot(fwd) if focus else 4.0
    return {"position": [round(c, 4) for c in pos], "target": [round(c, 4) for c in pos + fwd * max(0.3, dist)],
            "up": [0, 0, 1], "lensMm": v["lens"], "sensorWidthMm": 36.0, "sensorFit": "horizontal",
            "focusDistance": round(max(0.3, dist), 3), "fStop": v.get("fstop"), "what": v.get("what", "")}


def pedal_camera(pedal_node):
    """Looking almost straight down at a pedal from the player's side, the pedal a little over half the height."""
    M = pedal_node.matrix_world
    c = M.translation
    toward_player = (M.to_3x3() @ Vector((0, -1, 0))).normalized()
    pos = c + toward_player * 0.16 + Vector((0, 0, 0.5))
    return {"position": [round(x, 4) for x in pos], "target": [round(x, 4) for x in c], "up": [0, 0, 1],
            "lensMm": 50, "sensorWidthMm": 36.0, "sensorFit": "horizontal",
            "focusDistance": round((pos - c).length, 3), "fStop": 5.6, "what": "close-up on %s" % pedal_node.name}


# ----------------------------------------------------------------------------- the originals, for the check
def cam_from(rec, cam):
    cam.location = rec["position"]
    d = Vector(rec["target"]) - Vector(rec["position"])
    cam.rotation_euler = d.to_track_quat("-Z", "Y").to_euler()
    cam.data.lens, cam.data.sensor_width, cam.data.sensor_fit = rec["lensMm"], rec["sensorWidthMm"], "HORIZONTAL"
    cam.data.dof.use_dof = bool(rec.get("fStop"))
    if rec.get("fStop"):
        cam.data.dof.aperture_fstop = rec["fStop"]
        cam.data.dof.focus_distance = rec["focusDistance"]


def render_to(sc, rec, path, width, samples=64):
    cam = sc.camera
    lamps = close_up_lamps(sc, rec) if rec.get("closeUp") else []
    cam_from(rec, cam)
    sc.render.resolution_x, sc.render.resolution_y = width, round(width * 0.6)
    sc.render.resolution_percentage = 100
    sc.cycles.samples = samples
    sc.render.filepath = path
    t = time.time()
    bpy.ops.render.render(write_still=True, scene=sc.name)
    for o in lamps:
        bpy.data.objects.remove(o)
    return round(time.time() - t, 1)


# ============================================================================= run
REPORT["band"] = os.environ.get("LIVEROOM_BAND")
VIEWS = R["views"]
CAMS = {"home": view_camera(VIEWS["home_a"]), "guitar1": view_camera(VIEWS["p_guitar1"])}

# controls: name every control node of the Tone King board before anything is merged
# Tone King's pedals in signal order, from docs/plugin-pedals.md 8.3: (id, knobs, toggles, footswitches), each control
# as (node name, the plugin's parameter, extra). Knobs are listed in face order, the order pedals.knob_spots gives:
# "2+1" top left, top right, bottom centre; "2x2" top left, top right, bottom left, bottom right; "6" the two beside
# the read-out, then the lower row left to right; "3+2" the top row left to right, then lower left, lower right.
PCT = {"low": "0 %", "high": "100 %"}
TK_PEDALS = [
    ("wah", [], [], []),
    ("comp", [("compression", "Compressor Compression", PCT), ("volume", "Compressor Volume", PCT), ("blend", "Compressor Blend", PCT)],
     [("speed", "Compressor Speed", {"steps": [[0, "Slow"], [1, "Fast"]], "axis": "x", "deg": [20.0, -20.0], "lean": "Slow down, Fast up"})],
     [("active", "Compressor Active")]),
    ("od1", [("drive", "Overdrive 1 Drive", PCT), ("level", "Overdrive 1 Level", PCT), ("treble", "Overdrive 1 Treble", PCT), ("bass", "Overdrive 1 Bass", PCT)],
     [], [("active", "Overdrive 1 Active")]),
    ("od2", [("drive", "Overdrive 2 Drive", PCT), ("level", "Overdrive 2 Level", PCT), ("treble", "Overdrive 2 Treble", PCT), ("bass", "Overdrive 2 Bass", PCT)],
     [], [("active", "Overdrive 2 Active")]),
    ("chorus", [("mix", "Chorus Mix", PCT), ("rate", "Chorus Rate", PCT), ("depth", "Chorus Depth", PCT)], [], [("active", "Chorus Active")]),
    ("delay", [("mix", "Delay Mix", PCT), ("feedback", "Delay Feedback", PCT),
               ("low_cut", "Delay HPF", {"low": "20 Hz", "high": "800 Hz"}),
               ("time_l", "Delay Time L", {"low": "100.0 ms", "high": "1100.0 ms", "alsoParameter": "Delay Sync Note L",
                                           "note": "the time while Sync reads Free, the note (21 steps) while it reads DAW or Tap"}),
               ("time_r", "Delay Time R", {"low": "100.0 ms", "high": "1100.0 ms", "alsoParameter": "Delay Sync Note R",
                                           "note": "as TIME L; dark and dead while Mode reads Single"}),
               ("high_cut", "Delay LPF", {"low": "1.00 kHz", "high": "16.0 kHz"})],
     [("sync", "Delay Sync", {"steps": [[0, "Free"], [0.5, "DAW"], [1, "Tap"]], "axis": "y", "deg": [-20.0, 0.0, 20.0], "lean": "left, middle, right"}),
      ("mode", "Delay Stereo Mode", {"steps": [[0, "Single"], [1, "Dual"]], "axis": "y", "deg": [-20.0, 20.0], "lean": "left, right"})],
     [("engage", "Delay Active"), ("tap", None)]),
    ("reverb", [("mix", "Reverb Mix", PCT), ("pre_delay", "Reverb Pre-Delay", {"low": "1.0 ms", "high": "200.0 ms"}),
                ("decay", "Reverb Decay", PCT), ("low_cut", "Reverb Low Cut", {"low": "20 Hz", "high": "800 Hz"}),
                ("high_cut", "Reverb High Cut", {"low": "800 Hz", "high": "12.0 kHz"})],
     [], [("active", "Reverb Active")]),
]
SECTION = {"comp": "Pre FX Section Active", "od1": "Pre FX Section Active", "od2": "Pre FX Section Active",
           "chorus": "Post FX Section Active", "delay": "Post FX Section Active", "reverb": "Post FX Section Active"}
LAMP_ON = [0.72, 0.84, 1.0]   # blue-white


UPDOWN, LEFTRIGHT = {"axis": "x", "deg": [20.0, -20.0]}, {"axis": "y", "deg": [-20.0, 20.0]}


def sw(steps, how, lean, **kw):
    n = len(steps)
    return dict(steps=[[k / (n - 1), w] for k, w in enumerate(steps)], axis=how["axis"], lean=lean,
                deg=how["deg"] if n == 2 else [how["deg"][0], 0.0, how["deg"][1]], **kw)


def pct(**names):
    """Knobs that read 0 to 100 percent: name in the node="the parameter"."""
    return [(k, v, PCT) for k, v in names.items()]


NOLLY_PEDALS = [                              # docs/plugin-pedals.md 8.3, each control in pedal_shapes.BOARDS' order
    ("comp", pct(compression="Compressor Compression", level="Compressor Level"), [("attack", "Compressor Attack", sw(["Smooth", "Snappy"], LEFTRIGHT, "left, right"))], [("active", "Compressor Active")]),
    ("od1", pct(drive="Overdrive-1 Drive", level="Overdrive-1 Level", tone="Overdrive-1 Tone"), [("bright", "Overdrive-1 Bright", sw(["Off", "On"], UPDOWN, "down, up"))], [("active", "Overdrive-1 Active")]),
    ("delay1", [("mix", "Delay-1 Mix", PCT), ("feedback", "Delay-1 Feedback", {"low": "0 %", "high": "90 %"}),
                ("time", "Delay-1 Time", {"low": "50 ms", "high": "1000 ms", "alsoParameter": "Delay-1 SyncNote", "note": "the time while Sync reads Ms, the note (21 steps) while it reads Note"}), ("tone", "Delay-1 Tone", PCT)],
     [("sync", "Delay-1 Sync", sw(["Ms", "Note"], UPDOWN, "down, up"))], [("active", "Delay-1 Active")]),
    ("od2", pct(gain="Overdrive-2 Gain", level="Overdrive-2 Level", bass="Overdrive-2 Bass", treble="Overdrive-2 Treble"), [], [("active", "Overdrive-2 Active")]),
    ("delay2", [("mix", "Delay-2 Mix", PCT), ("feedback", "Delay-2 Feedback", PCT), ("low_cut", "Delay-2 Low Cut", {"low": "60 Hz", "high": "500 Hz"}),
                ("time", "Delay-2 Time", {"low": "21.00 ms", "high": "3000.00 ms", "alsoParameter": "Delay-2 Note", "note": "the time while Sync reads Free, the note (21 steps) while it reads Daw or Tap"}),
                ("mod", "Delay-2 Mod", PCT), ("high_cut", "Delay-2 High Cut", {"low": "500 Hz", "high": "5.00 kHz"})],
     [("sync", "Delay-2 Sync", sw(["Free", "Daw", "Tap"], LEFTRIGHT, "left, middle, right")), ("ping_pong", "Delay-2 Ping Pong", sw(["Off", "On"], LEFTRIGHT, "left, right"))], [("engage", "Delay-2 Active"), ("tap", None)]),
    ("reverb", [("mix", "Reverb Mix", PCT), ("decay", "Reverb Decay", {"low": "1.00s", "high": "8.50s"}), ("low_cut", "Reverb Low Cut", PCT), ("high_cut", "Reverb High Cut", PCT)], [], [("active", "Reverb Active")]),
]
UNSURE = "the plugin's words for its positions do not follow one order (docs/plugin-pedals.md 8.2): show the plugin's own word, never one of ours"
DG_PEDALS = [
    ("comp", pct(compression="Compressor Compression", level="Compressor Level", blend="Compressor Blend"), [], [("active", "Compressor Active")]),
    ("autowah", [("sensitivity", "Auto-Wah Sensitivity", {"low": "+18.0 dB", "high": "+54.0 dB"}), ("range", "Auto-Wah Range", {"low": "600 Hz", "high": "1.70 kHz"}),
                 ("attack", "Auto-Wah Attack", {"low": "100.00 ms", "high": "1000.00 ms"}), ("decay", "Auto-Wah Decay", {"low": "100.00 ms", "high": "1000.00 ms"})], [], [("active", "Auto-Wah Active")]),
    ("octaver", pct(octave_1="Octaver Octave 1", octave_2="Octaver Octave 2", dry_level="Octaver Level"), [], [("active", "Octaver Active")]),
    ("fuzz", pct(gain="Fuzz Gain", level="Fuzz Level", tone="Fuzz Tone", mix="Fuzz Mix"), [], [("active", "Fuzz Active")]),
    ("preamp", pct(master="Preamp Master", blend="Preamp Blend", level="Preamp Level", drive="Preamp Drive", bass="Preamp Bass", low_mids="Preamp Low-Mids", high_mids="Preamp High-Mids", treble="Preamp Treble"),
     [("attack", "Preamp Attack", sw(["Cut", "Boost", "Neutral"], UPDOWN, "down, middle, up", note=UNSURE)), ("low_mids_at", "Preamp Low-Mid Frequency", sw(["250 Hz", "1 kHz", "500 Hz"], UPDOWN, "down, middle, up")),
      ("grunt", "Preamp Grunt", sw(["Neutral", "Cut", "Boost"], UPDOWN, "down, middle, up", note=UNSURE)), ("high_mids_at", "Preamp High-Mid Frequency", sw(["750 Hz", "3 kHz", "1.5 kHz"], UPDOWN, "down, middle, up"))],
     [("distortion", "Preamp Distortion"), ("active", "Preamp Section Active")]),
    ("chorus", [("rate", "Chorus Rate", {"low": "0.32 Hz", "high": "3.85 Hz"}), ("depth", "Chorus Depth", PCT), ("mix", "Chorus Mix", PCT)], [("stereo", "Chorus Stereo", sw(["Off", "On"], UPDOWN, "down, up"))], [("active", "Chorus Active")]),
    ("delay", [("mix", "Delay Mix", PCT), ("feedback", "Delay Feedback", PCT), ("tone", "Delay Tone", PCT),
               ("time", "Delay Time", {"low": "7.0 ms", "high": "6000.0 ms", "alsoParameter": "Delay Sync Note", "note": "the time while Sync reads Free, the note (21 steps) while it reads App or Tap"}),
               ("tape_saturation", "Delay Tape Saturation", PCT), ("tape_modulation", "Delay Modulation", PCT)],
     [("sync", "Delay Sync", sw(["Free", "App", "Tap"], LEFTRIGHT, "left, middle, right")), ("ping_pong", "Delay Ping Pong", sw(["Off", "On"], LEFTRIGHT, "left, right"))], [("engage", "Delay Active"), ("tap", None)]),
]
two_rows = lambda pre, post, a, b: {**{p: a for p in pre}, **{p: b for p in post}}
FACES = {                                     # plugin: (short name in the nodes, its pedals, each pedal's section switch, its lamps' colour)
    "toneking": ("tk", TK_PEDALS, SECTION, LAMP_ON),
    "nolly": ("nolly", NOLLY_PEDALS, two_rows(("comp", "od1", "delay1", "od2"), ("delay2", "reverb"), "Active Pre FX Section", "Active Post FX Section"), [0.46, 0.30, 0.95]),
    "darkglass": ("dg", DG_PEDALS, dict(two_rows(("comp", "autowah", "octaver", "fuzz"), ("chorus", "delay"), "Pre-FX Section Active", "Post FX Section Active"), preamp="Preamp Section Active"), [0.45, 0.62, 1.0]),
}


def name_controls(plugin, board):
    """Name a board's control nodes pedal.<tk|nolly|dg>.<pedal>.<kind>.<control> and say what each is and how it moves."""
    import pedals
    short, table, section, lamp_on = FACES[plugin.split(":")[0]]
    spec = pedals.BOARDS[plugin.split(":")[0]]
    specs = ([None] if spec.get("wah") else []) + spec["pre"] + spec["post"]
    groups = []
    for g in ("pedals_pre", "pedals_post"):
        grp = next(c for c in board.children_recursive if c.name.startswith(g))
        groups += [c for c in grp.children if c.name.startswith(("pedal", "wah")) and c.type == "EMPTY"]
    inv = board.matrix_world.inverted()
    groups.sort(key=lambda c: (inv @ c.matrix_world.translation).x)   # along the board's own x, in signal order
    assert len(groups) == len(table), [g.name for g in groups]
    controls = []
    pedal_nodes = {}
    for (pid, knobs, toggles, switches), node, sp in zip(table, groups, specs):
        node.name = "pedal.%s.%s" % (short, pid)
        pedal_nodes[pid] = node
        kids = [c for c in node.children if c.type == "EMPTY"]
        if pid == "wah":
            tr = next(c for c in node.children_recursive if c.name.startswith("treadle"))
            tr.name = "pedal.tk.wah.treadle.position"
            controls.append({"node": tr.name, "pedal": "wah", "kind": "treadle", "parameter": "Wah Position", "range": ["0 %", "100 %"],
                             "move": {"type": "rotate", "axis": "x", "fromDeg": -12.0, "toDeg": 6.0, "restDeg": round(degrees(tr.rotation_euler.x), 2)},
                             "note": "0 % heel down (fromDeg), 100 % toe down (toDeg). The wah's on and off (Wah Section Active), "
                                     "Auto-Wah Active and its three knobs sit beside the pedal in the plugin, not on it: no node"})
            continue
        ks = [c for c in kids if c.name.startswith("pedal_knob")]
        spots = pedals.knob_spots(sp)
        assert len(ks) == len(spots) == len(knobs), (pid, len(ks), len(spots), len(knobs))
        for c in ks:
            x, y = c.location.x, c.location.y
            k = min(range(len(spots)), key=lambda i: (spots[i][0] - x) ** 2 + (spots[i][1] - y) ** 2)
            nm, par, ex = knobs[k]
            c.name = "pedal.%s.%s.knob.%s" % (short, pid, nm)
            rec = {"node": c.name, "pedal": pid, "kind": "knob", "parameter": par, "range": [ex["low"], ex["high"]],
                   "move": {"type": "rotate", "axis": "z", "fromDeg": 150.0, "toDeg": -150.0, "restDeg": round(degrees(c.rotation_euler.z), 2)},
                   "faceIndex": k}
            if "alsoParameter" in ex:
                rec["alsoParameter"], rec["note"] = ex["alsoParameter"], ex["note"]
            controls.append(rec)
        tg = [c for c in kids if c.name.startswith("pedal_toggle")]
        where = [pedals.at(sp, t[0], t[1]) for t in sp.get("toggles", [])]                  # (in the layout's own order)
        tg = [min(tg, key=lambda c: (c.location.x - x) ** 2 + (c.location.y - y) ** 2) for x, y in where]
        assert len(tg) == len(toggles), (pid, len(tg))
        for c, (nm, par, ex) in zip(tg, toggles):
            c.name = "pedal.%s.%s.toggle.%s" % (short, pid, nm)
            c.rotation_euler = [radians(ex["deg"][0]) if ex["axis"] == a else 0.0 for a in "xyz"]          # drawn at its first step
            rec = {"node": c.name, "pedal": pid, "kind": "toggle", "parameter": par, "steps": ex["steps"],
                   "move": {"type": "rotate", "axis": ex["axis"], "fromDeg": ex["deg"][0], "toDeg": ex["deg"][-1], "restDeg": ex["deg"][0], "stepDeg": ex["deg"]},
                   "lean": ex["lean"]}
            if "note" in ex:
                rec["note"] = ex["note"]
            controls.append(rec)
        fs = sorted([c for c in kids if c.name.startswith("pedal_footswitch")], key=lambda c: c.location.x)
        lp = sorted([c for c in kids if c.name.startswith("pedal_lamp")], key=lambda c: c.location.x)
        assert len(fs) == len(lp) == len(switches), (pid, len(fs), len(lp))
        for c, l, (nm, par) in zip(fs, lp, switches):
            c.name = "pedal.%s.%s.footswitch.%s" % (short, pid, nm)
            rec = {"node": c.name, "pedal": pid, "kind": "footswitch", "parameter": par, "steps": [[0, "Off"], [1, "On"]] if par else None,
                   "move": {"type": "translate", "axis": "z", "travelM": -0.002, "momentary": True}}
            if par is None:
                rec["note"] = ("tap tempo: no parameter. Live Room times the presses and writes the delay's tempo, 40 to 240 BPM, "
                               "value = (BPM - 40) / 200; it has an effect only while the delay's Sync reads Tap")
                rec["writes"] = "Delay-2 Tempo" if short == "nolly" else "Delay Tempo"
            controls.append(rec)
            l.name = "pedal.%s.%s.lamp.%s" % (short, pid, nm)
            controls.append({"node": l.name, "pedal": pid, "kind": "lamp", "parameter": None,
                             "follows": [par, section[pid]] if par else None,
                             "move": {"type": "emission", "offColour": "dark", "onColour": lamp_on},
                             "note": "lit while every parameter in follows is On" if par else
                                     "the tap footswitch's lamp: what lights it in the plugin was not checked; leave it dark"})
    return controls, pedal_nodes


def board_data(plugin, board, file, controls):
    """What the close-up's labels and clicks need of one board, beside its controls: everything in the pedal's own frame,
    millimetres, x from the pedal's middle, y from its far edge toward the player, z up from its face."""
    import pedals
    from pedal_shapes import MM
    name = plugin.split(":")[0]
    short = FACES[name][0]
    spec = pedals.BOARDS[name]
    sps = ([None] if spec.get("wah") else []) + spec["pre"] + spec["post"]
    inv = board.matrix_world.inverted()
    reach = {"nolly": 8.6, "toneking": 11.1, "darkglass": 8.4}[name]                 # the furthest any part of a knob gets from its axis, at any setting
    ring = {"nolly": 10.7, "toneking": 12.6, "darkglass": 10.2}[name]                # the outside of its scale, figures included
    tall = {"nolly": 15.0, "toneking": 10.7, "darkglass": 14.0}[name]
    bw, bd, _ = pedals.board_size(plugin)
    out, spans = [], []
    for sp, row in zip(sps, FACES[name][1]):
        pid = row[0]
        node = next(c for c in board.children_recursive if c.name == "pedal.%s.%s" % (short, pid))
        M = inv @ node.matrix_world
        w, d = (sp["mm"] if sp else (101.0, 246.0))
        spans.append((M.translation.x * 1000, w))
        rec = {"pedal": pid, "node": node.name, "place": {"position": [round(c, 5) for c in M.translation], "tiltDeg": round(degrees(M.to_euler().x), 2)}, "sizeMm": [w, d]}
        mine = [c for c in controls if c["pedal"] == pid]
        node_of = lambda kind, k: [c["node"] for c in mine if c["kind"] == kind][k]
        if sp is None:
            rec.update(faceMm=52.0, controls=[{"node": mine[0]["node"], "kind": "treadle", "at": [0, d / 2], "click": {"box": [0, d / 2, w, d]}}], words=[], rows={})
            out.append(rec)
            continue
        face = {"nolly": 46.0, "toneking": 47.6, "darkglass": 50.5 if sp.get("preamp") else 46.0}[name]
        knob_node = {c["faceIndex"]: c["node"] for c in mine if c["kind"] == "knob"}
        rows = sorted({k["y"] for k in sp["knobs"]})
        cs = []
        for k, kn in enumerate(sp["knobs"]):
            cs.append({"node": knob_node[k], "kind": "knob", "at": [kn["x"], kn["y"]], "reachMm": reach, "topMm": tall, "ringMm": ring, "click": {"circle": [kn["x"], kn["y"], ring + 0.5]}})
        for k, t in enumerate(sp.get("toggles", [])):
            cs.append({"node": node_of("toggle", k), "kind": "toggle", "at": [t[0], t[1]], "reachMm": 5.7, "topMm": 12.9, "click": {"box": [t[0], t[1], 12.5, 14.0]}})
        foot = {"nolly": 97.0, "toneking": 94.5, "darkglass": 84.0}[name]
        span = {"nolly": 43.5, "toneking": 54.0, "darkglass": 47.0}[name]
        feet = [(-span, sp["foot"]), (span, sp["foot"])] if "double" in sp else [(0.0, foot)]
        lamps = [pedals_lamp(node, sp, l["node"], MM) for l in mine if l["kind"] == "lamp"]
        for k, (x, y) in enumerate(feet):
            cs.append({"node": node_of("footswitch", k), "kind": "footswitch", "at": [x, y], "reachMm": 9.0, "topMm": 13.6, "click": {"circle": [x, y, 11.5]}, "lampAt": lamps[k]})
        rec.update(faceMm=face, controls=cs, words=G["RS"]["pedal_printed"][plugin][sp["id"]])
        rec["rows"] = {"upper": [knob_node[k] for k, kn in enumerate(sp["knobs"]) if kn["y"] == rows[0]],
                       "lower": [knob_node[k] for k, kn in enumerate(sp["knobs"]) if len(rows) > 1 and kn["y"] == rows[-1]]}
        rec["scaleFigures"] = name == "toneking"
        if "screen" in sp:
            x, y, sw_, sh = sp["screen"]
            rec["readOut"] = {"box": [x, y, sw_, sh], "zMm": 0.7, "colourLinear": None, "note": "the glass inside its frame; empty in the art, its text is the app's"}
        out.append(rec)
    # a pedal's whole share of the board, for a click at a player's place: to the middle of the gap, the board's whole depth
    edges = [-bw * 500] + [((a + wa / 2) + (b - wb / 2)) / 2 for (a, wa), (b, wb) in zip(spans, spans[1:])] + [bw * 500]
    for k, rec in enumerate(out):
        rec["share"] = {"boxM": [round(edges[k] / 1000, 4), round(-bd / 2, 4), 0.0, round(edges[k + 1] / 1000, 4), round(bd / 2, 4), 0.125], "frame": "the board's: x0, y0, z0, x1, y1, z1"}
        rec["order"] = k
        # the close-up at 1440 x 900 (a room area of 1140 x 682 points, R3 and R6): the face fills what is left between the
        # heading, the bottom row and one row of values above it, 5.5 points a millimetre at most
        w, d = rec["sizeMm"]
        W, H, top, bottom, above, lens = 1140.0, 682.0, 44.0, 36.0, 24.0, 85.0
        s = min(5.5, (H - top - bottom - above) / d)
        dist = lens / 36.0 * W / s / 1000
        node = next(c for c in board.children_recursive if c.name == rec["node"])
        N = inv @ node.matrix_world
        up_mm = ((top + above) - bottom) / 2 / s                       # how far the picture's middle lies beyond the face's
        tgt = N @ Vector((0, up_mm / 1000, rec["faceMm"] / 1000))
        n = (N.to_3x3() @ Vector((0, 0, 1))).normalized()               # the face's normal in the board's frame: + is toward the player
        slope = math.atan2(-n.y, n.z)
        lean = max(radians(4), slope)                                  # nearly straight down, always from the player's side, or the picture turns over
        eye = tgt + Vector((0, -math.sin(lean), math.cos(lean))) * dist
        off = 2 * (lean - slope)                                       # where the plate mirrors a lamp to the camera, from the camera
        rec["closeUp"] = {"position": [round(c, 4) for c in eye], "target": [round(c, 4) for c in tgt], "up": [0, 0, 1], "lensMm": lens, "sensorWidthMm": 36.0, "sensorFit": "horizontal",
                          "focusDistance": round(dist, 4), "fStop": None, "pointsPerMm": round(s, 3), "mirrorOffset": [0.0, round(dist * math.sin(off), 4), round(-dist * (1 - math.cos(off)), 4)], "frame": "the board's, metres"}
    return {"board": file, "plugin": plugin, "pedals": out}


def pedals_lamp(node, sp, name, MM):
    l = next(c for c in node.children_recursive if c.name == name)
    return [round(l.location.x / MM, 2), round((sp["size"][1] / 2 - l.location.y) / MM, 2)]


CONTROLS, PEDAL_NODES = name_controls("toneking", BOARD)
TK_DATA = board_data("toneking", BOARD, "tk_board.glb", CONTROLS)


def in_room(rec, top):
    """A close-up of boards.json in the room's frame, for a board that stands there."""
    M = top.matrix_world
    return dict({k: v for k, v in rec.items() if k not in ("frame", "pointsPerMm", "mirrorOffset")}, position=[round(c, 4) for c in M @ Vector(rec["position"])],
                target=[round(c, 4) for c in M @ Vector(rec["target"])], closeUp=1.0, up=[0, 0, 1], what="close-up on %s" % rec.get("what", ""))


CAMS["pedal_od1"] = in_room(dict(next(q for q in TK_DATA["pedals"] if q["pedal"] == "od1")["closeUp"], what="pedal.tk.od1"), BOARD)
if BOARDS_ONLY:                                             # the other views stay as delivered
    CAMS = dict(json.load(open(os.path.join(OUT, "cameras.json"))), pedal_od1=CAMS["pedal_od1"])
CLOSE_UP = {}                                               # the close-up's own lamp as it was settled (plan 9.5): carried over, it is the engine's
if os.path.exists(os.path.join(FINAL, "lights.json")):
    CLOSE_UP = json.load(open(os.path.join(FINAL, "lights.json"))).get("closeUp") or {}


def close_up_lamps(sc, rec):
    """The engine's close-up light (Source/StageLive.h CloseUpLight) in a Cycles scene: five spots at the middle and corners of a square."""
    c = dict({"watts": 10.0, "colourLinear": [1.0, 0.97, 0.93], "offset": [0.0, 0.31, -0.09], "coneDeg": 100.0, "sizeM": 0.4}, **CLOSE_UP)
    eye, at = Vector(rec["position"]), Vector(rec["target"])
    ahead = (at - eye).normalized()
    side = ahead.cross(Vector((0, 0, 1))).normalized()
    above = side.cross(ahead)
    mid = eye + side * c["offset"][0] + above * c["offset"][1] - ahead * c["offset"][2]
    out = []
    for dx, dy in ((0, 0), (-.5, -.5), (.5, -.5), (-.5, .5), (.5, .5)):
        ld = bpy.data.lights.new("close_up", "SPOT")
        ld.energy, ld.color, ld.spot_size, ld.spot_blend, ld.shadow_soft_size = c["watts"] / 5, c["colourLinear"], radians(c["coneDeg"]), 0.3, 0.05
        o = bpy.data.objects.new("close_up", ld)
        o.location = mid + side * dx * c["sizeM"] + above * dy * c["sizeM"]
        o.rotation_euler = (at - o.location).to_track_quat("-Z", "Y").to_euler()
        sc.collection.objects.link(o)
        out.append(o)
    return out


PLACEMENTS = {}
for key, top in (("tk_combo_cream", AMP), ("tk_board", BOARD), ("strat_stand", GUITAR), ("mic_stand", MIC)):
    m = top.matrix_world
    PLACEMENTS[key] = {"position": [round(c, 4) for c in m.translation], "yawDeg": round(degrees(m.to_euler().z), 3),
                       "from": top.name}
json.dump(CAMS, open(os.path.join(OUT, "cameras.json"), "w"), indent=1)
json.dump(PLACEMENTS, open(os.path.join(OUT, "placements.json"), "w"), indent=1)
json.dump({"note": "The Tone King board's control nodes (art/live_export.py), named and ranged from docs/plugin-pedals.md 8.3 "
                   "(confirmed with the plugin loaded). Node names: pedal.tk.<pedal>.<kind>.<control>. Every node's pivot is its "
                   "turning axis or its base; moves are about the node's own axes, in degrees, in the room's Z-up axes like every "
                   "other .json here (the .glb is Y-up: our x, y, z are its x, -z, y). A knob maps value 0..1 to "
                   "fromDeg..toDeg, measured from 12 o'clock (pointer along the pedal's +Y, away from the player): 7 o'clock at 0, "
                   "5 o'clock at 1, clockwise (8.2); restDeg is the angle the model was drawn at. A toggle takes stepDeg[i] at "
                   "steps[i]. faceIndex counts as art/pedals.py knob_spots does. range is the plugin's own reading at 0 and 1.",
           "board": "tk_board.glb", "controls": CONTROLS}, open(os.path.join(OUT, "controls.json"), "w"), indent=1)

# the original pictures, from the study's own scene, before anything is changed
CHECK = {}
if "check" in STEPS and CHECK_W:
    guard("the original pictures")
    t = time.time()
    for k, rec in CAMS.items():
        if BOARDS_ONLY and k not in ("pedal_od1", "home"):
            continue
        CHECK[k] = render_to(scene, rec, os.path.join(OUT, "check", "%s_original.png" % k), CHECK_W)
    lap("originals", t)

# lights.json: the track spots stay live in the engine
LIGHTS = []
for l in TRACKS:
    d = l.data
    M = l.matrix_world
    aim = (M.to_3x3() @ Vector((0, 0, -1))).normalized()
    LIGHTS.append({"name": l.name, "type": "spot", "position": [round(c, 4) for c in M.translation],
                   "direction": [round(c, 4) for c in aim], "colourLinear": [round(c, 4) for c in d.color],
                   "watts": round(d.energy, 2), "coneDeg": round(degrees(d.spot_size), 2), "blend": round(d.spot_blend, 3),
                   "radiusM": round(d.shadow_soft_size, 4), "castsShadow": True})
if not BOARDS_ONLY:
    json.dump({"note": "The track spots (study.json lights.tracks, with the look test's multiplier): live lights with shadow maps in "
                       "the engine. Blender watts. Their direct light is not in the lightmaps; their bounced light is. look is what the "
                       "Cycles pictures (check/*_original.png) are shown with.",
               "look": {"display": scene.display_settings.display_device, "viewTransform": scene.view_settings.view_transform, "contrast": scene.view_settings.look,
                        "exposureStops": round(scene.view_settings.exposure, 4), "gamma": round(scene.view_settings.gamma, 4)},
               "lightmapScale": 1.0, **({"closeUp": CLOSE_UP} if CLOSE_UP else {}), "lights": LIGHTS},
              open(os.path.join(OUT, "lights.json"), "w"), indent=1)
REPORT["lights"] = len(LIGHTS)
if len(LIGHTS) != 8:
    note("%d track spots, not 8: the two added for the 8-place room (Front middle right, Middle right) are in" % len(LIGHTS))


# ----------------------------------------------------------------------------- the room
def lm_group(o):
    n = o.name
    if n.startswith(("floor", "rug")):
        return 0
    if n.startswith(("wall_left", "slats_left", "dado_left", "wall_right", "slats_right", "dado_right", "panel_", "fabric_", "cloth_left", "cloth_right", "sconce")):
        return 1
    if n.startswith(("wall_back", "slats_back", "dado_back", "ceiling", "cloud", "qrd", "trap", "cloth_back", "wall_front", "slats_front", "dado_front", "cloth_front", "sill")):
        return 2
    return 3


def squares(o, step=0.5):
    """Cut a large flat piece (floor, wall, ceiling) along a half-metre grid, so the parts hidden behind the panels, under
    the riser or beyond the walls can be left out of the lightmap by themselves."""
    if o.name.startswith("rug") or max((p.area for p in o.data.polygons), default=0) < 2.0:
        return
    bm = bmesh.new()
    bm.from_mesh(o.data)
    Mi = o.matrix_world.inverted()
    c = [o.matrix_world @ v.co for v in bm.verts]
    for ax in range(3):
        lo, hi = min(v[ax] for v in c), max(v[ax] for v in c)
        if hi - lo < 1.0:
            continue
        n = Vector([1.0 if i == ax else 0.0 for i in range(3)])
        for i in range(1, int((hi - lo) / step)):
            co = n * (lo + i * (hi - lo) / int((hi - lo) / step))
            bmesh.ops.bisect_plane(bm, geom=bm.verts[:] + bm.edges[:] + bm.faces[:], plane_co=Mi @ co, plane_no=(Mi.to_3x3() @ n).normalized(), dist=1e-5)
    bm.to_mesh(o.data)
    bm.free()


NEAR = {}
CLOSE_M = 2.6


def unseen(objs):
    """Faces nobody in the room can see (the undersides of the floor and the rugs, the far sides of the walls), so they
    take no room in the lightmaps and are left out of the export. {object: set of face numbers}. Glass is looked through."""
    from mathutils.bvhtree import BVHTree
    t = time.time()
    g = np.random.default_rng(3)
    vs, fs = [], []
    for o in objs:
        if any(s.material and "glass" in s.material.name for s in o.material_slots):
            continue
        b = len(vs)
        vs += [o.matrix_world @ v.co for v in o.data.vertices]
        fs += [[b + i for i in p.vertices] for p in o.data.polygons]
    tree_ = BVHTree.FromPolygons(vs, fs)
    eyes = [Vector((x, y, z)) for x in (-3.6, -1.2, 1.2, 3.6) for y in (0.4, 2.0, 4.6, 7.2, 9.6) for z in (0.5, 1.6, 2.6)]
    eyes += [Vector(c["position"]) for c in CAMS.values()]
    out = {}
    for o in objs:
        M = o.matrix_world
        if o.name.startswith("rug"):
            out[o] = {p.index for p in o.data.polygons if (M.to_3x3() @ p.normal).z < -0.5}
            continue
        for p in o.data.polygons:
            if p.area < 0.002:
                continue
            c = [M @ o.data.vertices[i].co for i in p.vertices]
            mid = sum(c, Vector()) / len(c)
            pts = [mid] + [mid.lerp(v, 0.93) for v in c]
            for _ in range(min(240, int(p.area * 80))):
                w = g.dirichlet([1.0] * len(c))
                pts.append(sum((v * float(k) for v, k in zip(c, w)), Vector()))
            seen = False
            for q in pts:
                for e in eyes:
                    d = q - e
                    L = d.length
                    h = tree_.ray_cast(e, d / L, L)
                    if h[0] is None or h[3] > L - 0.004:
                        seen = True
                        break
                if seen:
                    break
            if not seen:
                out.setdefault(o, set()).add(p.index)
    lap("what can be seen", t)
    return out


def nearest(objs):
    """How near a player's view or the home view comes to each material's surfaces, in metres: {material: distance}."""
    out = {}
    views = [v for k, v in VIEWS.items() if k.startswith("p_") or k == "home_a"]
    views += [dict(v, pos=[-v["pos"][0]] + v["pos"][1:], heading=-v["heading"]) for v in views]      # the right side's places, which have no view yet
    for v in views:
        c = view_camera(v)
        eye = Vector(c["position"])
        fwd = (Vector(c["target"]) - eye).normalized()
        edge = math.cos(math.atan(18.0 / c["lensMm"] * 1.17) * 1.05)      # the picture's corner, and a little
        for o in objs:
            seen = o.data.attributes["lr_unseen"].data
            for p in o.data.polygons:
                if seen[p.index].value:
                    continue
                d = o.matrix_world @ p.center - eye
                L = d.length
                if L > 0.01 and d.dot(fwd) > edge * L:
                    m = o.material_slots[p.material_index].material.name
                    out[m] = min(out.get(m, 99.0), L)
    return out


def lum(a):
    return a[..., 0] * 0.2126 + a[..., 1] * 0.7152 + a[..., 2] * 0.0722


def grime_copy(m):
    """What a tiled surface has on top of its scan (grime, dust, dye lot), as a multiplier; 1 for everything else."""
    c = emission_copy(m, "Base Color")
    nt = c.node_tree
    em = next(n for n in nt.nodes if n.type == "EMISSION" and n.outputs[0].is_linked)
    tiled = nt.nodes.get("lr_tiled")
    if m.get("lr_surface") and tiled:
        d = nt.nodes.new("ShaderNodeVectorMath")
        d.operation = "DIVIDE"
        nt.links.new(em.inputs["Color"].links[0].from_socket, d.inputs[0])
        nt.links.new(tiled.outputs["Color"], d.inputs[1])
        nt.links.new(d.outputs["Vector"], em.inputs["Color"])
    else:
        for l in list(em.inputs["Color"].links):
            nt.links.remove(l)
        em.inputs["Color"].default_value = (1, 1, 1, 1)
    return c


def bake_lightmap(k, o, size, others, emissive):
    """One lightmap: (1) every lamp but the track spots, direct and bounced; (2) the track spots, bounced only: their
    direct light is the engine's; both times the surface's own grime. Returns the picture's numbers and its cover."""
    t = time.time()
    parts = {}
    for what in ("room", "spots"):
        dark = TRACKS if what == "room" else others
        off = [l for l in dark if not l.hide_render]
        for l in off:
            l.hide_render = True
        bg = next(n for n in scene.world.node_tree.nodes if n.type == "BACKGROUND")
        keep = [(bg.inputs["Strength"], bg.inputs["Strength"].default_value)] + [(principled(m).inputs["Emission Strength"], principled(m).inputs["Emission Strength"].default_value) for m in emissive]
        if what == "spots":                            # only the spots: the glowing things were counted in (1)
            for s, _ in keep:
                s.default_value = 0.0
        im = new_image("lm%s_%s" % (k, what), size, False, True)
        bake_into(o, im, "DIFFUSE", LM_SAMPLES, 4, pass_filter={"DIRECT", "INDIRECT"} if what == "room" else {"INDIRECT"})
        parts[what] = pixels(im)[..., :3]
        bpy.data.images.remove(im)
        for s, v in keep:
            s.default_value = v
        for l in off:
            l.hide_render = False
    for what, fn, smp, margin in (("grime", grime_copy, 32, 4), ("cover", lambda m: emission_copy(m, None), 1, 0)):
        im = new_image("lm%s_%s" % (k, what), size, False, True)
        back = swapped(o, fn)
        bake_into(o, im, "EMIT", smp, margin)
        back()
        parts[what] = pixels(im)[..., :3]
        bpy.data.images.remove(im)
    cover = parts["cover"][..., 0] > 0.5
    out = (parts["room"] + parts["spots"]) * np.clip(parts["grime"], 0, 4)
    m = lambda a: round(float(lum(a)[cover].mean()), 5)
    rec = {"size": size, "cover": round(float(cover.mean()), 3), "mean": m(out), "meanRoom": m(parts["room"]), "meanSpotsBounce": m(parts["spots"]),
           "meanGrime": m(parts["grime"]), "black": round(float((lum(out)[cover] < 1e-5).mean()), 3), "max": round(float(out.max()), 2)}
    print("LIGHTMAP %s %s" % (k, json.dumps(rec)), flush=True)
    if os.environ.get("LIVE_DARK"):                    # where the dark is: faces whose middle is black
        me, uv, L = o.data, o.data.uv_layers["lightmap"].data, lum(out)
        rows = []
        for p in me.polygons:
            a, b = np.mean([uv[i].uv[:] for i in p.loop_indices], axis=0)
            if p.area > 0.02 and (a or b) and L[min(size - 1, int(b * size)), min(size - 1, int(a * size))] < 1e-5:
                rows.append((round(p.area, 3), o.material_slots[p.material_index].material.name, [round(c, 2) for c in p.center], [round(c, 1) for c in p.normal]))
        rows.sort(key=lambda r: -r[0])
        print("DARK %s: %d faces, %.1f m2 of %.1f" % (k, len(rows), sum(r[0] for r in rows), sum(p.area for p in me.polygons)), flush=True)
        for r in rows[:25]:
            print("DARK ", r, flush=True)
    if rec["mean"] < 0.01 or rec["black"] > 0.5 or rec["cover"] < 0.2 or rec["meanSpotsBounce"] <= 0:
        raise SystemExit("STOPPED: lightmap %s is black or nearly so: %s" % (k, rec))
    lap("lightmap %s" % k, t)
    return out, rec


def bake_room():
    t_all = time.time()
    for o in ROOM:                                         # the rugs' unevenness does not need 8,000 squares a side
        for md in o.modifiers:
            if md.type == "SUBSURF" and o.name.startswith("rug"):
                md.levels = md.render_levels = 5
    room = [o for o in realise(ROOM) if o.type == "MESH" and len(o.data.polygons)]
    REPORT["room"] = {"objectsBefore": len(room), "trianglesBefore": tris(room)}
    for o in room:
        uv_layers(o, ("UVMap", "lightmap"))
        remember(o)
    mats = {s.material for o in room for s in o.material_slots if s.material}
    emissive = {m for m in mats if is_emissive(m)}
    for o in room:
        squares(o)
    hidden_faces = unseen(room)
    REPORT["room"]["facesNobodySees"] = sum(len(v) for v in hidden_faces.values())
    for o in room:
        a = o.data.attributes.new("lr_unseen", "INT", "FACE")
        v = np.zeros(len(o.data.polygons), np.int32)
        v[list(hidden_faces.get(o, ()))] = 1
        a.data.foreach_set("value", v)
    NEAR.update(nearest(room))
    # 1. the rugs: each its own maps, laid flat across it
    for o in [o for o in room if o.name.startswith("rug")]:
        guard("baking " + o.name)
        me = o.data
        gen = np.empty(len(me.vertices) * 3, np.float32)
        me.attributes["lr_gen"].data.foreach_get("vector", gen)
        vi = np.empty(len(me.loops), np.int32)
        me.loops.foreach_get("vertex_index", vi)
        me.uv_layers["UVMap"].data.foreach_set("uv", gen.reshape(-1, 3)[vi][:, :2].ravel())
        set_uv([o], "UVMap")
        for s in o.material_slots:
            rewire(s.material)
        photo = not o.active_material.name.startswith("rugplain")
        m = bake_maps(o, 2048 if photo else 1024, "room_" + o.name.replace(".", "_"), [o.active_material.name], density=round((2048 if photo else 1024) / max(o.dimensions)), normal_size=1024)
        for s in o.material_slots:
            s.material = m
    for m in mats:
        rewire(m)
    # 2. one object per lightmap, transforms applied; what glows and what is glass is kept apart, without baked light
    groups = {}
    clear = {m for m in mats if "glass" in m.name}
    for o in room:
        groups.setdefault("glow" if o.active_material in emissive else "clear" if o.active_material in clear else lm_group(o), []).append(o)
    for k in list(groups):
        for o in groups[k]:
            mw = o.matrix_world.copy()
            o.parent = None
            o.matrix_world = mw
        j = join(groups[k], "room.%s" % (k if isinstance(k, str) else "lm%d" % k))
        select_only([j])
        bpy.ops.object.transform_apply(location=True, rotation=True, scale=True)
        groups[k] = j
    # 3. the lightmaps: the room empty
    guard("the lightmaps")
    hidden = [o for o in scene.objects if o in GEAR and not o.hide_render]
    for o in hidden:
        o.hide_render = True
    others = [o for o in scene.objects if o.type == "LIGHT" and o not in TRACKS]
    REPORT["lightmaps"] = {}
    for k in sorted(k for k in groups if not isinstance(k, str)):
        o = groups[k]
        guard("lightmap %d" % k)
        seen = np.empty(len(o.data.polygons), np.int32)
        o.data.attributes["lr_unseen"].data.foreach_get("value", seen)
        set_uv([o], "lightmap")
        o.data.uv_layers["lightmap"].data.foreach_set("uv", np.zeros(len(o.data.loops) * 2, np.float32))
        project([o], lambda o, p: not seen[p.index], margin=0.002, angle=60.0)
        size = LM if k != 3 else LM // 2
        a, rec = bake_lightmap(k, o, size, others, emissive)
        path = os.path.join(OUT, "lightmap_%d.exr" % k)
        im = new_image("lightmap_%d" % k, size, False, True)
        full = np.ones((size, size, 4), np.float32)
        full[..., :3] = a
        im.pixels.foreach_set(full.ravel())
        im.update()
        denoise_save(im, path)
        back = bpy.data.images.load(path, check_existing=False)        # what was written, read again
        rec["meanInFile"] = round(float(lum(pixels(back)).mean()), 5)
        if rec["meanInFile"] < 0.0005:
            raise SystemExit("STOPPED: %s is black on disk (mean %g)" % (path, rec["meanInFile"]))
        rec["bytes"] = os.path.getsize(path)
        area = sum(p.area for p in o.data.polygons if not seen[p.index])
        rec["texelsPerMetre"] = round(size * math.sqrt(rec["cover"] / area))
        REPORT["lightmaps"]["lightmap_%d.exr" % k] = rec
        MAPS.append({"map": "lightmap_%d" % k, "file": "lightmap_%d.exr" % k, "size": [size, size], "kind": "lightmap", "colourSpace": "linear, half float",
                     "usedBy": ["room meshes whose extras name it, TEXCOORD_1"], "texelsPerMetre": rec["texelsPerMetre"], "bytesExr": rec["bytes"]})
    for o in hidden:
        o.hide_render = False
    # 4. the surfaces' own materials: repeating scans, or numbers
    tiles = tile_sets(sorted(mats, key=lambda m: m.name))
    merged = []
    for k, o in groups.items():
        set_uv([o], "UVMap")
        for i, s in enumerate(o.material_slots):
            if s.material in tiles:
                new, metres, rot = tiles[s.material]
                box_uv(o, lambda o, p, i=i: p.material_index == i, metres, rot)
                s.material = new
            elif s.material in clear:
                g = mapped_material("room_" + s.material.name, {}, (0.02, 0.02, 0.02), rough=0.04)
                principled(g).inputs["Alpha"].default_value = 0.12
                g.blend_method = "BLEND"
                s.material = g
            elif s.material and s.material not in emissive:
                s.material = constants_only(s.material) or s.material
        bm = bmesh.new()                                    # what nobody sees goes
        bm.from_mesh(o.data)
        lay = bm.faces.layers.int["lr_unseen"]
        bmesh.ops.delete(bm, geom=[f for f in bm.faces if f[lay]], context="FACES")
        bm.to_mesh(o.data)
        bm.free()
        o.data.attributes.remove(o.data.attributes["lr_unseen"])
        forget([o])
        select_only([o])
        bpy.ops.object.mode_set(mode="EDIT")
        bpy.ops.mesh.select_all(action="SELECT")
        bpy.ops.mesh.separate(type="MATERIAL")
        bpy.ops.object.mode_set(mode="OBJECT")
        for j in list(bpy.context.selected_objects):
            if not len(j.data.polygons):
                bpy.data.objects.remove(j)
                continue
            m = j.material_slots[j.data.polygons[0].material_index].material
            j.data.materials.clear()
            j.data.materials.append(m)
            j.data.polygons.foreach_set("material_index", np.zeros(len(j.data.polygons), np.int32))
            for key in list(j.keys()):
                del j[key]
            j.name = j.data.name = "room.%s.%s" % (k if isinstance(k, str) else "lm%d" % k, m.name)
            if not isinstance(k, str):
                j["lightmap"] = "lightmap_%d.exr" % k
                j["lightmapUV"] = "TEXCOORD_1"
            merged.append(j)
    REPORT["room"].update({"meshes": len(merged), "materials": sorted({j.active_material.name for j in merged}), "triangles": tris(merged), "budget": BUDGET["room"]})
    if tris(merged) > BUDGET["room"]:
        note("room: %d triangles, over its budget of %d" % (tris(merged), BUDGET["room"]))
    REPORT["room"]["bytes"] = export(merged, os.path.join(OUT, "room.glb"))
    for j in merged:
        j.hide_render = True
    lap("room", t_all)
    return merged


def denoise_save(im, path):
    """Denoise a baked image (OIDN, through the compositor) and save it as half-float EXR, with a PNG preview."""
    sc = bpy.data.scenes.new("denoise")
    sc.render.engine = "BLENDER_WORKBENCH"
    sc.render.resolution_x, sc.render.resolution_y = im.size
    sc.render.resolution_percentage = 100
    cam = bpy.data.objects.new("dn_cam", bpy.data.cameras.new("dn_cam"))
    sc.collection.objects.link(cam)
    sc.camera = cam
    sc.use_nodes = True
    nt = sc.node_tree
    for n in list(nt.nodes):
        nt.nodes.remove(n)
    a = nt.nodes.new("CompositorNodeImage")
    a.image = im
    dn = nt.nodes.new("CompositorNodeDenoise")
    dn.use_hdr = True
    dn.prefilter = "NONE"
    co = nt.nodes.new("CompositorNodeComposite")
    nt.links.new(a.outputs["Image"], dn.inputs["Image"])
    nt.links.new(dn.outputs["Image"], co.inputs["Image"])
    sc.view_settings.view_transform = "Standard"
    st = sc.render.image_settings
    st.file_format, st.color_depth, st.exr_codec, st.color_mode = "OPEN_EXR", "16", "ZIP", "RGB"
    sc.render.filepath = path
    bpy.ops.render.render(write_still=True, scene=sc.name)
    # the denoised result replaces the bake in memory, for the check
    res = bpy.data.images.load(path, check_existing=False)
    res.colorspace_settings.name = "Non-Color"
    res.name = im.name + "_denoised"
    im["denoised"] = res.name
    # a preview to look at (exposure up, Filmic)
    st.file_format, st.color_depth = "PNG", "8"
    sc.view_settings.view_transform = "Filmic"
    sc.view_settings.exposure = 2.0
    sc.render.resolution_percentage = 25
    sc.render.filepath = path.replace(".exr", "_preview.png")
    bpy.ops.render.render(write_still=True, scene=sc.name)
    bpy.data.scenes.remove(sc)


def bake_environment():
    """The empty room from its middle, equirectangular (Cycles), for the gear's ambient light and reflections."""
    guard("the environment")
    t = time.time()
    hidden = [o for o in scene.objects if o in GEAR and not o.hide_render]
    for o in hidden:
        o.hide_render = True
    cam = bpy.data.objects.new("env_cam", bpy.data.cameras.new("env_cam"))
    scene.collection.objects.link(cam)
    cam.data.type = "PANO"
    try:
        cam.data.panorama_type = "EQUIRECTANGULAR"
    except AttributeError:
        cam.data.cycles.panorama_type = "EQUIRECTANGULAR"
    cam.location = (0.0, 4.3, 1.4)
    cam.rotation_euler = (radians(90), 0, radians(90))     # the image's centre looks along -X, as Blender's world maps it
    old = scene.camera
    scene.camera = cam
    # the lamps are hidden from the cameras, but the gear is lit by this picture alone (and the track spots): show the
    # fills here, or their light on the gear is in neither
    shown = [l for l in scene.objects if l.type == "LIGHT" and l not in TRACKS and not l.visible_camera and l.data.energy > 0]
    for l in shown:
        l.visible_camera = True
    scene.render.engine = "CYCLES"
    scene.cycles.samples = 64
    scene.render.resolution_x, scene.render.resolution_y, scene.render.resolution_percentage = ENV_W, ENV_W // 2, 100
    st = scene.render.image_settings
    keep = (st.file_format, st.color_depth, st.color_mode, scene.render.use_compositing, cam.data.dof.use_dof)
    st.file_format, st.color_depth, st.exr_codec, st.color_mode = "OPEN_EXR", "16", "ZIP", "RGB"
    scene.render.use_compositing = False
    scene.render.filepath = os.path.join(OUT, "environment.exr")
    bpy.ops.render.render(write_still=True)
    st.file_format, st.color_depth, st.color_mode = keep[0], keep[1], keep[2]
    scene.render.use_compositing = keep[3]
    scene.camera = old
    for l in shown:
        l.visible_camera = False
    for o in hidden:
        o.hide_render = False
    REPORT["environment"] = {"size": [ENV_W, ENV_W // 2], "bytes": os.path.getsize(os.path.join(OUT, "environment.exr"))}
    lap("environment", t)


# ----------------------------------------------------------------------------- gear
def own_maps(m, name, use, base=2048, other=1024):
    """A scanned model's own pictures at the sizes we need, as maps like the rest."""
    pb = principled(m)

    def source(sock):
        n = pb.inputs[sock].links[0].from_node if pb.inputs[sock].is_linked else None
        while n is not None and n.type != "TEX_IMAGE":
            l = next((i.links[0] for i in n.inputs if i.is_linked), None)
            n = l.from_node if l else None
        return n.image if n else None

    maps = {}
    for kind, sock, size in (("basecolor", "Base Color", base), ("orm", "Roughness", other), ("normal", "Normal", other)):
        im = source(sock)
        if im:
            a = pixels(im)[..., :3]
            if kind == "orm":
                a[..., 0] = 1.0
            maps[kind] = write_map(name, kind, shrink(a, size), use)
    return mapped_material(m.name + "_maps", maps)


def gear_item(key, top, extra=(), atlas=2048, budget=None, controls_from=None, controls=None):
    """One item at its own origin: procedural materials baked to one atlas, merged per material, controls kept as
    their own nodes (pivots unchanged). Returns its export record."""
    t = time.time()
    guard("baking " + key)
    objs = realise(drawn(tree(top) + [c for e in extra for c in tree(e)]))
    ctrl_roots = []
    if controls_from:
        ctrl_roots = [c for c in controls_from.children_recursive if c.name.startswith("pedal.") and c.name.count(".") >= 4]
    ctrl_of = {}
    for c in ctrl_roots:
        for d in c.children_recursive:
            ctrl_of[d] = c
    pedal_of = {}
    if controls_from:
        for p in [c for c in controls_from.children_recursive if c.name.startswith("pedal.") and c.name.count(".") == 2]:
            for d in p.children_recursive:
                pedal_of.setdefault(d, p)
    for o in objs:
        uv_layers(o, ("UVMap",))
        remember(o)
    set_uv(objs, "UVMap")
    mats = {s.material for o in objs for s in o.material_slots if s.material}
    new, bake = {}, []
    for m in mats:
        k = kind_of(m)
        c = amp_material(m) if m.get("lr_tile") else fine_material(m) if m.get("lr_fine") or m.get("lr_tread") else constants_only(m)
        if c is not None:
            new[m] = c
        elif k == "uvimage":
            new[m] = own_maps(m, os.path.basename(key) + "_" + m.name, [key])
        elif k == "bake":
            bake.append(m)
    for o in objs:                                          # the pedals' plates and the wah's tread: one picture, in real size
        for i, s in enumerate(o.material_slots):
            along = new[s.material].get("lr_along") if s.material in new else None
            if along:
                me = o.data
                for p in me.polygons:
                    if p.material_index == i:
                        for li in p.loop_indices:
                            c = me.vertices[me.loops[li].vertex_index].co
                            me.uv_layers["UVMap"].data[li].uv = (c.x / FINE_M, c.y / FINE_M) if along == "X" else (c.y / FINE_M, c.x / FINE_M)
    for o in objs:                                          # brushed metal: the streaks along the part's own x
        for i, s in enumerate(o.material_slots):
            if s.material in new and new[s.material].get("lr_brushed"):
                me = o.data
                for p in me.polygons:
                    if p.material_index == i:
                        for li in p.loop_indices:
                            c = me.vertices[me.loops[li].vertex_index].co
                            me.uv_layers["UVMap"].data[li].uv = (c.x / BRUSHED_M, (c.y + c.z) / BRUSHED_M)
    for o in objs:                                          # an amp's plain colours: each face on its colour's patch
        for i, s in enumerate(o.material_slots):
            n = s.material.name.split(".")[0] if s.material else ""
            if n.startswith("amp2_") and n[5:] in palette()["where"]:
                new[s.material] = PALETTE["material"]
                for p in o.data.polygons:
                    if p.material_index == i:
                        for li in p.loop_indices:
                            o.data.uv_layers["UVMap"].data[li].uv = PALETTE["where"][n[5:]]
    if bake:
        test = lambda o, p: o.material_slots and o.material_slots[p.material_index].material in bake
        some = [o for o in objs if any(test(o, p) for p in o.data.polygons)]
        project(some, test, margin=0.003)
        # the baked parts side by side in their own frames, as one object: their materials follow each part's own axes
        parts = []
        for i, o in enumerate(some):
            c = bpy.data.objects.new("bake%d" % i, o.data.copy())
            scene.collection.objects.link(c)
            bm = bmesh.new()
            bm.from_mesh(c.data)
            idx = {j for j, s in enumerate(o.material_slots) if s.material in bake}
            bmesh.ops.delete(bm, geom=[f for f in bm.faces if f.material_index not in idx], context="FACES")
            bm.to_mesh(c.data)
            bm.free()
            c.scale = o.matrix_world.to_scale()
            c.location = (i * 20.0, 0, 0)
            parts.append(c)
        area = sum(p.area for c in parts for p in c.data.polygons)
        bpy.context.view_layer.update()
        j = join(parts, key + "_bake")
        for m in bake:
            rewire(m)
        baked = bake_maps(j, atlas, os.path.basename(key), [key + ": " + ", ".join(sorted(m.name for m in bake))], density=round(atlas * math.sqrt(0.6 / area)),
                          clearcoat=float(np.mean([principled(m).inputs["Clearcoat"].default_value for m in bake])))
        bpy.data.objects.remove(j)
        new.update({m: baked for m in bake})
    for o in objs:
        for s in o.material_slots:
            s.material = new.get(s.material, s.material)
    forget(objs)
    # merge: controls one mesh each at their pivot; each pedal's body one mesh; the rest one mesh
    root = bpy.data.objects.new(key, None)
    scene.collection.objects.link(root)
    Minv = top.matrix_world.inverted()
    nodes = []
    for c in ctrl_roots:
        parts = [o for o in objs if ctrl_of.get(o) is c]
        if not parts:
            continue
        for o in parts:
            mw = o.matrix_world.copy()
            o.parent = None
            o.matrix_world = mw
        j = join(parts, c.name + "__mesh")
        # the mesh in the control's own frame: its origin on the control's pivot
        P = c.matrix_world
        j.data.transform(P.inverted() @ j.matrix_world)
        j.matrix_world = Matrix.Identity(4)
        j.name = c.name
        j.data.name = c.name
        j.matrix_world = Minv @ P
        nodes.append(j)
    rest = [o for o in objs if o not in ctrl_of]
    groups = {}
    for o in rest:
        p = pedal_of.get(o)
        groups.setdefault(p.name if p else key + ".body", []).append(o)
    pedal_nodes = {}
    frames = {p.name: p.matrix_world.copy() for p in pedal_of.values()}
    for p in set(pedal_of.values()):                     # the name is the exported node's alone
        p.name += "__source"
    for name, parts in groups.items():
        for o in parts:
            mw = o.matrix_world.copy()
            o.parent = None
            o.matrix_world = mw
        j = join(parts, name)
        if name != key + ".body":                      # a pedal: its origin where the pedal's group was
            P = frames[name]
            j.data.transform(P.inverted() @ j.matrix_world)
            j.matrix_world = Minv @ P
            pedal_nodes[name] = j
        else:
            j.data.transform(Minv @ j.matrix_world)
            j.matrix_world = Matrix.Identity(4)
        nodes.append(j)
    for j in nodes:
        for k in list(j.keys()):
            del j[k]
        j.parent = root
    for c in [n for n in nodes if n.name.count(".") >= 4]:     # each control under its pedal
        pid = ".".join(c.name.split(".")[:3])
        if pid in pedal_nodes:
            mw = c.matrix_world.copy()
            c.parent = pedal_nodes[pid]
            c.matrix_world = mw
    n = tris(nodes)
    if budget and n > budget:
        ratio = budget / n * 0.98
        heavy = sorted([j for j in nodes if j.name.count(".") < 4], key=lambda j: -len(j.data.polygons))
        for j in heavy[:3]:
            md = j.modifiers.new("decimate", "DECIMATE")
            md.ratio = max(0.1, ratio)
            select_only([j])
            bpy.ops.object.modifier_apply(modifier="decimate")
        note("%s: %d triangles over its budget of %d: the largest meshes decimated to %d" % (key, n, budget, tris(nodes)))
    rec = {"triangles": tris(nodes), "budget": budget, "nodes": len(nodes), "atlas": atlas if bake else None,
           "materials": sorted({s.material.name for j in nodes for s in j.material_slots if s.material}),
           "images": sorted({"%s %dx%d" % (nd.image.name, *nd.image.size) for j in nodes for s in j.material_slots if s.material and s.material.use_nodes
                             for nd in s.material.node_tree.nodes if nd.type == "TEX_IMAGE" and nd.image})}
    rec["bytes"] = export([root] + nodes, os.path.join(OUT, key + ".glb"))
    if controls_from:
        with open(os.path.join(OUT, key + ".glb"), "rb") as f:
            head = f.read(20)
            doc = json.loads(f.read(int.from_bytes(head[12:16], "little")))
        have = {n["name"] for n in doc["nodes"]}
        lost = [c["node"] for c in (controls or CONTROLS) if c["node"] not in have] + [n for n in pedal_nodes if n not in have]
        if lost:
            raise SystemExit("STOPPED: nodes named in controls.json are not in %s.glb: %s" % (key, lost))
    lap("gear " + key, t)
    return rec


COSTLY = ("KHR_materials_ior", "KHR_materials_specular", "KHR_materials_transmission", "KHR_materials_volume")


def glb_parts(path):
    data = open(path, "rb").read()
    n = int.from_bytes(data[12:16], "little")
    return json.loads(data[20:20 + n]), data[28 + n:]


def shapes_only(path):
    """Rewrite a .glb as the engine wants it (plan 9.6, 9.11): shapes, names and materials; each picture a file beside it
    (uri maps/<map>.png), listed once; and none of the extensions that make the engine draw the screen twice."""
    doc, old = glb_parts(path)
    images, place = [], {}
    for im in doc.get("images", []):
        if im["name"] not in place:
            if not os.path.exists(os.path.join(OUT, "maps", im["name"] + ".png")):
                raise SystemExit("STOPPED: %s uses a picture that is not in maps/: %s" % (path, im["name"]))
            place[im["name"]] = len(images)
            images.append({"name": im["name"], "uri": "maps/%s.png" % im["name"]})
    drop = {im["bufferView"] for im in doc.get("images", []) if "bufferView" in im}
    for t in doc.get("textures", []):
        t["source"] = place[doc["images"][t["source"]]["name"]]
    # textures that are the same picture and sampler become one
    seen, to = [], []
    for t in doc.get("textures", []):
        if t not in seen:
            seen.append(t)
        to.append(seen.index(t))
    for m in doc.get("materials", []):
        for k in COSTLY:
            m.get("extensions", {}).pop(k, None)
        if "extensions" in m and not m["extensions"]:
            del m["extensions"]
        for where in [m, m.get("pbrMetallicRoughness", {})] + list(m.get("extensions", {}).values()):
            for k, v in where.items():
                if k.endswith("Texture") and isinstance(v, dict):
                    v["index"] = to[v["index"]]
    if images:
        doc["images"], doc["textures"] = images, seen
    for key in ("extensionsUsed", "extensionsRequired"):
        if key in doc:
            doc[key] = [e for e in doc[key] if e not in COSTLY]
            if not doc[key]:
                del doc[key]
    new, moved, views = bytearray(), {}, []
    for i, v in enumerate(doc["bufferViews"]):
        if i in drop:
            continue
        new += b"\0" * (-len(new) % 4)
        at = v.get("byteOffset", 0)
        moved[i] = len(views)
        views.append(dict(v, byteOffset=len(new)))
        new += old[at:at + v["byteLength"]]
    new += b"\0" * (-len(new) % 4)
    for a in doc["accessors"]:
        if "bufferView" in a:
            a["bufferView"] = moved[a["bufferView"]]
    doc["bufferViews"], doc["buffers"] = views, [{"byteLength": len(new)}]
    text = json.dumps(doc, separators=(",", ":")).encode()
    text += b" " * (-len(text) % 4)
    u = lambda n: n.to_bytes(4, "little")
    with open(path, "wb") as f:
        f.write(b"glTF" + u(2) + u(28 + len(text) + len(new)) + u(len(text)) + b"JSON" + text + u(len(new)) + b"BIN\0" + bytes(new))


def inspect_glb(path):
    """The last word on a written model: stops the export if a costly extension or a picture inside slipped through."""
    doc, _ = glb_parts(path)
    text = json.dumps(doc)
    bad = [k for k in COSTLY if k in text]
    inside = [im.get("name") for im in doc.get("images", []) if "uri" not in im]
    names = [im["uri"] for im in doc.get("images", [])if "uri" in im]
    if bad or inside or len(set(names)) != len(names):
        raise SystemExit("STOPPED: %s carries %s" % (path, bad or inside or "a picture twice"))
    return {"pictures": len(names), "extensions": doc.get("extensionsUsed", [])}


def leads_item(place):
    t = time.time()
    ls = [l for l in LEADS if LEAD_PLACE[l.name] == place and not l.name.startswith("patch")]          # (the patch leads are the board's)
    objs = []
    for l in ls:
        objs += realise([l]) + plugs_of(l)
    for o in objs:
        for s in o.material_slots:
            s.material = (constants_only(s.material) if s.material else None) or s.material
    rec = {"leads": len(ls), "triangles": tris(objs)}
    rec["bytes"] = export(objs, os.path.join(OUT, "leads_%s.glb" % place))
    lap("leads " + place, t)
    return rec


if "room" in STEPS:
    bake_environment()
    ROOM_MERGED = bake_room()
if "gear" in STEPS:
    REPORT["gear"] = {
        "tk_combo_cream": gear_item("tk_combo_cream", AMP, atlas=2048, budget=BUDGET["amp"]),
        "strat_stand": gear_item("strat_stand", GUITAR, atlas=2048, budget=BUDGET["guitar"]),
        "mic_stand": gear_item("mic_stand", MIC, extra=PHONES, atlas=1024, budget=BUDGET["mic"]),
        "leads_g1": leads_item("g1"), "leads_v1": leads_item("v1")}


# ----------------------------------------------------------------------------- the check: read back, render beside
def check():
    t = time.time()
    sc = bpy.data.scenes.new("live_check")
    sc.render.engine = "CYCLES"
    sc.cycles.device = "GPU"
    sc.cycles.use_denoising = True
    sc.view_settings.view_transform = scene.view_settings.view_transform
    sc.view_settings.look = scene.view_settings.look
    sc.view_settings.exposure = scene.view_settings.exposure
    sc.render.film_transparent = False
    before = set(bpy.data.objects)
    win = bpy.context.window
    layer = sc.view_layers[0]
    with bpy.context.temp_override(scene=sc, view_layer=layer):
        for f in ["room.glb", "tk_combo_cream.glb", "tk_board.glb", "strat_stand.glb", "mic_stand.glb", "leads_g1.glb", "leads_v1.glb"]:
            if os.path.exists(os.path.join(OUT, f)):
                n0 = set(bpy.data.objects)
                bpy.ops.import_scene.gltf(filepath=os.path.join(OUT, f))
                new = [o for o in bpy.data.objects if o not in n0]
                key = f[:-4]
                if key in PLACEMENTS:                        # each item to its place
                    pl = PLACEMENTS[key]
                    M = Matrix.Translation(pl["position"]) @ Matrix.Rotation(radians(pl["yawDeg"]), 4, "Z")
                    for o in new:
                        if o.parent is None:
                            o.matrix_world = M @ o.matrix_world
    imported = [o for o in bpy.data.objects if o not in before]
    for o in imported:
        if o.type == "MESH":
            print("IMPORTED %s | uv %d | %s" % (o.name, len(o.data.uv_layers), ", ".join(s.material.name for s in o.material_slots if s.material)), flush=True)
        if not o.users_collection:
            sc.collection.objects.link(o)
    # the room's materials: base colour x lightmap as emission, the track spots live (as the engine will)
    lms = {}
    for o in imported:
        lm = o.get("lightmap")
        if not lm or o.type != "MESH":
            continue
        if lm not in lms:
            lms[lm] = bpy.data.images.load(os.path.join(OUT, lm), check_existing=True)
            lms[lm].colorspace_settings.name = "Non-Color"
        uvs = [l.name for l in o.data.uv_layers]
        for s in o.material_slots:
            m = s.material
            if not m or m.get("lm_done") == lm:
                continue
            m = s.material = m.copy()
            m["lm_done"] = lm
            nt = m.node_tree
            pb = principled(m)
            out = next(n for n in nt.nodes if n.type == "OUTPUT_MATERIAL")
            uvn = nt.nodes.new("ShaderNodeUVMap")
            uvn.uv_map = uvs[1] if len(uvs) > 1 else uvs[0]
            ti = nt.nodes.new("ShaderNodeTexImage")
            ti.image = lms[lm]
            nt.links.new(uvn.outputs["UV"], ti.inputs["Vector"])
            mul = nt.nodes.new("ShaderNodeMixRGB")
            mul.blend_type = "MULTIPLY"
            mul.inputs["Fac"].default_value = 1.0
            bc = pb.inputs["Base Color"]
            if bc.is_linked:
                nt.links.new(bc.links[0].from_socket, mul.inputs[1])
            else:
                mul.inputs[1].default_value = bc.default_value
            nt.links.new(ti.outputs["Color"], mul.inputs[2])
            em = nt.nodes.new("ShaderNodeEmission")
            nt.links.new(mul.outputs["Color"], em.inputs["Color"])
            add = nt.nodes.new("ShaderNodeAddShader")
            nt.links.new(out.inputs["Surface"].links[0].from_socket, add.inputs[0])
            nt.links.new(em.outputs["Emission"], add.inputs[1])
            nt.links.new(add.outputs["Shader"], out.inputs["Surface"])
    for rec in LIGHTS:
        ld = bpy.data.lights.new(rec["name"], "SPOT")
        ld.color, ld.energy, ld.spot_size, ld.spot_blend, ld.shadow_soft_size = rec["colourLinear"], rec["watts"], radians(rec["coneDeg"]), rec["blend"], rec["radiusM"]
        lo = bpy.data.objects.new(rec["name"], ld)
        lo.location = rec["position"]
        lo.rotation_euler = Vector(rec["direction"]).to_track_quat("-Z", "Y").to_euler()
        sc.collection.objects.link(lo)
    w = bpy.data.worlds.new("live_env")
    w.use_nodes = True
    env = w.node_tree.nodes.new("ShaderNodeTexEnvironment")
    env.image = bpy.data.images.load(os.path.join(OUT, "environment.exr"))
    w.node_tree.links.new(env.outputs["Color"], w.node_tree.nodes["Background"].inputs["Color"])
    sc.world = w
    cam = bpy.data.objects.new("check_cam", bpy.data.cameras.new("check_cam"))
    sc.collection.objects.link(cam)
    sc.camera = cam
    sc.render.image_settings.file_format, sc.render.image_settings.color_mode = "PNG", "RGBA"
    # the engine adds baked light and the spots' direct light on the room, and full light on the gear. Here that is two
    # pictures (the room without a bounce, for its bounce is in the lightmaps; the gear under environment.exr and the spots,
    # the room taken away) joined by the gear's cut-out.
    gear = [o for o in imported if o.type == "MESH" and not o.name.startswith("room.")]
    rooms = [o for o in imported if o.type == "MESH" and o.name.startswith("room.")]
    sky = w.node_tree.nodes["Background"].inputs["Strength"]
    times = {}
    for k, rec in CAMS.items():
        if BOARDS_ONLY and k not in ("pedal_od1", "home"):
            continue
        guard("the check")
        base = os.path.join(OUT, "check", k)
        t1 = time.time()
        sky.default_value, sc.cycles.diffuse_bounces = 0.0, 0
        render_to(sc, rec, base + "_r.png", CHECK_W)
        sky.default_value, sc.cycles.diffuse_bounces = 1.0, 2
        for o in rooms:
            o.hide_render = True
        render_to(sc, rec, base + "_g.png", CHECK_W)
        for o in rooms:
            o.hide_render = False
        for o in rooms:
            o.is_holdout = True
        sc.render.film_transparent = True
        render_to(sc, rec, base + "_m.png", CHECK_W, 16)
        for o in rooms:
            o.is_holdout = False
        sc.render.film_transparent = False
        ims = [bpy.data.images.load(base + e) for e in ("_r.png", "_g.png", "_m.png", "_original.png")]
        r, g, m, orig = (pixels(i) for i in ims)
        a = m[..., 3:4]
        out = np.ones_like(r)
        out[..., :3] = g[..., :3] * a + r[..., :3] * (1 - a)
        for name, px in (("_export", out), ("_both", np.concatenate([out, orig], 0))):           # both: the original above the export
            im = bpy.data.images.new(k + name, px.shape[1], px.shape[0])
            im.pixels.foreach_set(px.ravel())
            im.filepath_raw, im.file_format = base + name + ".png", "PNG"
            im.save()
        for e in ("_r.png", "_g.png", "_m.png"):
            os.remove(base + e)
        d = np.abs(out[..., :3] - orig[..., :3])
        times[k] = {"seconds": round(time.time() - t1, 1), "meanDifference": round(float(d.mean()), 4), "meanExport": round(float(out[..., :3].mean()), 4), "meanOriginal": round(float(orig[..., :3].mean()), 4)}
        print("CHECK %s %s" % (k, json.dumps(times[k])), flush=True)
    REPORT["check"] = {"original": CHECK, "export": times}
    lap("check", t)


if BOARDS_ONLY:                                  # the place's own two leads: its patch leads are in the board now
    REPORT["gear"] = {"leads_g1": leads_item("g1")}
def stands_right(plugin, board):
    """A board's pedals stand on its deck, none in it or over it, and the far edge is the higher one. Returns what is wrong."""
    import pedals
    bad, inv, worst = [], board.matrix_world.inverted(), 0.0
    tops = [c for c in board.children_recursive if c.name.startswith("pedal.") and c.name.count(".") == 2]
    for p in tops:
        low = 9.0
        for o in p.children_recursive:
            if o.type == "MESH" and o.visible_get():
                for v in o.data.vertices:
                    q = inv @ (o.matrix_world @ v.co)
                    low = min(low, q.z - pedals.deck_top(q.y))
        worst = max(worst, abs(low))
        if not -0.0015 < low < 0.0015:
            bad.append("%s stands %.1f mm off the deck" % (p.name, low * 1000))
        if (inv @ p.matrix_world).to_euler().x <= 0:
            bad.append(p.name + " slopes away from the player")
    print("ON THE DECK %s: %d pedals, at most %.2f mm off %s" % (plugin, len(tops), worst * 1000, bad or ""), flush=True)
    return bad


if "boards" in STEPS:
    import pedals as PEDALS
    patches = lambda ls: [x for l in ls for x in [l] + plugs_of(l)]
    tk = patches([l for l in LEADS if l.name.startswith("patch") and LEAD_PLACE.get(l.name) == "g1"])          # (before the other boards' plugs)
    data, also = [], {}
    WRONG = list(LEADS_WRONG)
    for plugin, key in (("nolly", "boards/nolly_board"), ("darkglass:b7k", "boards/dg_board_b7k"), ("darkglass:vdu", "boards/dg_board_vdu")):
        had = set(scene.objects)
        PLUGS.clear()
        _, ls = PEDALS.place_board(G["RS"], plugin, (0.0, 0.0), 0.0)
        top = next(o for o in scene.objects if o not in had and o.parent is None and o.name.startswith("board_"))
        PLUGS.extend(o for o in scene.objects if o not in had and o.name.startswith("plug"))
        bpy.context.view_layer.update()
        if plugin.endswith("vdu"):               # the same pedals with the other preamp: the same nodes, so the first one's names give way
            for o in bpy.data.objects:
                if o.name.startswith("pedal.dg."):
                    o.name = "was." + o.name
        cs, _ = name_controls(plugin, top)
        WRONG += stands_right(plugin, top)
        mine = [f for f in PEDALS.check_cables() if any(f.startswith(l.name + " (") for l in ls)]
        print("LEADS of %s: %s" % (plugin, mine or "clear"), flush=True)
        WRONG += mine
        data.append(board_data(plugin, top, key + ".glb", cs))
        also[plugin] = cs
        REPORT.setdefault("gear", {})[key] = None
        os.makedirs(os.path.join(OUT, "boards"), exist_ok=True)
        REPORT["gear"][key] = gear_item(key, top, extra=patches(ls), controls_from=top, controls=cs)
    WRONG += stands_right("toneking", BOARD)
    if WRONG:
        raise SystemExit("STOPPED: %s; the delivered folder was not touched" % "; ".join(WRONG))
    data.insert(0, TK_DATA)
    REPORT["gear"]["tk_board"] = gear_item("tk_board", BOARD, extra=tk, controls_from=BOARD, controls=CONTROLS)
    json.dump({"note": "The other plugins' boards: the same form as controls.json, one list for each board of boards/. Both Darkglass boards have the same nodes (only the preamp's face differs).",
               "boards": {"boards/nolly_board.glb": also["nolly"], "boards/dg_board_b7k.glb": also["darkglass:b7k"], "boards/dg_board_vdu.glb": also["darkglass:vdu"]}},
              open(os.path.join(OUT, "controls_more.json"), "w"), indent=1)
    json.dump({"note": "What the close-up's labels and clicks need of every board (art/live_export.py, from art/pedal_shapes.py's own layout). at, boxes, circles and words are millimetres in the "
                       "pedal's own frame: x from its middle, y from its far edge toward the player (box: middle x, middle y, width, height; circle: x, y, radius). place: the pedal's origin in the "
                       "board's frame, metres, y away from the player, and its tilt about x; its face is faceMm above that origin. words: every printed word and sign but the knobs' scale figures; of says "
                       "what it belongs to (knob <faceIndex>, toggle <n>, footswitch <n>, pedal), cap is its capitals' height. reachMm: the furthest any part of a control gets from its point at any setting; "
                       "topMm: how high it stands over the face. click: what may be clicked in the close-up (never smaller than the knob's scale); share: the pedal's part of the board, for a click at a "
                       "player's place. closeUp.mirrorOffset: where a lamp stands from that camera (right, up, back, metres) when the flat plate mirrors it to the lens. pedals are in signal order, left to right along the board as its player sees it.",
               "boards": data}, open(os.path.join(OUT, "boards.json"), "w"), indent=1)

if "check" in STEPS and CHECK_W:
    check()

for m in MAPS:
    if m["kind"] == "lightmap" or BOARDS_ONLY and "seen" in m:
        continue
    if any(u in NEAR for u in m["usedBy"]) or m["map"].startswith(("tile_", "room_")) and not m["map"].startswith("tile_brushed"):
        near = min([NEAR.get(u, 99.0) for u in m["usedBy"]])
        m["nearestMetres"] = round(near, 2) if near < 99 else None
        m["seen"] = "seen close" if near < CLOSE_M else "never close"
    else:
        m["seen"] = "seen close"                       # gear: a player's own view, or the pedal close-up
json.dump({"note": "Every picture of the export. maps/<map>.png is what the models name (image uri); no model holds a picture, and one "
                   "picture may serve several materials and models, so a compressed copy can keep the name (<map>.ktx). tile_* repeat (UVs run past 0..1: wrap REPEAT); the others do not. "
                   "orm: red 1 (no occlusion in it), green roughness, blue metal. Lightmaps are held apart, on TEXCOORD_1, already in "
                   "the pictures' own light units (multiply by the surface's colour). seen: \"seen close\" if a player's view (study.json "
                   "p_*), the home view or the pedal close-up comes within %.1f m of a surface that uses it, else \"never close\"." % CLOSE_M,
           "maps": sorted(MAPS, key=lambda m: -m["size"][0] * m["size"][1])}, open(os.path.join(OUT, "maps.json"), "w"), indent=1)
px = sum(m["size"][0] * m["size"][1] for m in MAPS if m["kind"] != "lightmap")
lp = sum(m["size"][0] * m["size"][1] for m in MAPS if m["kind"] == "lightmap")
REPORT["textures"] = {"maps": len(MAPS), "MBuncompressedRGBA8WithMips": round(px * 4 * 4 / 3 / 1e6), "MBinASTC6x6WithMips": round(px * 16 / 36 * 4 / 3 / 1e6, 1),
                      "lightmapsMBat4BytesAPixel": round(lp * 4 / 1e6)}
print("TEXTURES %s" % json.dumps(REPORT["textures"]), flush=True)
REPORT["files"] = {f: os.path.getsize(os.path.join(OUT, f)) for f in sorted(os.listdir(OUT)) if os.path.isfile(os.path.join(OUT, f))}
REPORT["maps"] = {f: os.path.getsize(os.path.join(OUT, "maps", f)) for f in sorted(os.listdir(os.path.join(OUT, "maps")))} if os.path.isdir(os.path.join(OUT, "maps")) else {}
REPORT["times"]["total"] = round(time.time() - T0, 1)
json.dump(REPORT, open(os.path.join(OUT, "report_boards.json" if BOARDS_ONLY else "report.json"), "w"), indent=1)
if BOARDS_ONLY or STEPS >= {"room", "gear", "boards"}:         # the GPU's copies of the pictures and lightmaps, always of this very delivery
    import subprocess, tempfile
    tool = os.path.join(tempfile.mkdtemp(), "stage_live_compress")
    src = os.path.join(G["HERE"], "..", "Tests", "stage_live_compress.m")
    subprocess.run(["clang", "-fobjc-arc", "-O2", src, "-o", tool, "-framework", "Foundation", "-framework", "CoreGraphics", "-framework", "ImageIO"], check=True)
    for what in ("--maps", "--lights"):
        done = subprocess.run([tool, OUT, what], capture_output=True, text=True)
        print("COMPRESS", what, done.returncode, (done.stdout + done.stderr)[-400:], flush=True)
        if done.returncode:
            raise SystemExit("STOPPED: the compressed copies could not be made, the delivered folder was not touched")

if BOARDS_ONLY or STEPS >= {"room", "gear", "boards", "check"}:      # whole: into place in one step, so nobody reads half an export
    old = FINAL + ".old"
    if os.path.isdir(old):
        shutil.rmtree(old)
    if os.path.isdir(FINAL):
        os.rename(FINAL, old)
    os.rename(OUT, FINAL)
    if os.path.isdir(old):
        shutil.rmtree(old)
    OUT = FINAL
print("LIVE EXPORT done in %.0f s: %s" % (time.time() - T0, OUT), flush=True)

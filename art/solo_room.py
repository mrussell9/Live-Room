"""The solo room's furniture (art/stage/solo.json; MOCK-UP for the owner, 2026-12-15, not committed): a small tracking room
sized for one drum kit, lived in and full of gear round the walls, around the one place in the middle. Scenery only.

    solo_room.furnish(B, G, scene)      # after art/lookdev.py's apply(), before anything is rendered

The same kinds of pieces as the equipment room (art/equipment.py), placed for this room: instruments are the models in
Assets/models (art/items.json has their licences) in finishes the sidebar does not offer; amps are the plain ones of
art/amp_shapes.py in other coverings; shelves, cases, loose drums, microphones and cables are our own shapes, with no
names on them. Built from a fixed seed. Nothing may stand in anything else (claim()). If the room is approved, the
helpers shared with equipment.py move to one module; for the mock-up they are copied here so equipment.py is untouched.
Imports bpy: a build tool in art/, never part of the app.
"""
import bpy, math, os, random
from math import radians, pi, sin, cos
from mathutils import Vector
import equipment
from equipment import small_case, coil


RACK_TURN = float(os.environ.get('SOLO_RACK_TURN', '-15'))


def furnish(B, G, scene, stored=None):
    RS, R = G["RS"], B["R"]
    box, cyl, tube, sphere, torus, group, pbr = (RS[k] for k in ("box", "cyl", "tube", "sphere", "torus", "group", "pbr"))
    rnd = random.Random(23)
    depth = R["room"]["depth"]
    hw = R["room"]["width"] / 2
    T = R["room"]["treatment"]
    wall = depth - 0.05                     # the face of the back wall's cladding
    lwall, rwall = -hw + T, hw - T          # the faces of the side walls' slats
    metal, rubber, chrome, steel = RS["mat_black_metal"](), RS["mat_rubber"](), RS["mat_chrome"](), RS["mat_steel"]()
    wood = bpy.data.materials.get("dado") or bpy.data.materials["riser"]
    oak = bpy.data.materials["slat"]
    foam = pbr("solo_foam", (0.015, 0.015, 0.016), rough=0.95)
    covering = {k: RS["mat_covering"]("solo_case_" + k, c, 700, 0.3) for k, c in
                dict(black=(0.014, 0.014, 0.015), brown=(0.10, 0.045, 0.02), tweed=(0.36, 0.25, 0.12), blue=(0.02, 0.035, 0.07),
                     grey=(0.07, 0.07, 0.075), oxblood=(0.09, 0.012, 0.010)).items()}
    edge = pbr("solo_edge", (0.45, 0.45, 0.47), rough=0.35, metallic=1.0)
    brass = pbr("solo_brass", (0.55, 0.38, 0.14), rough=0.35, metallic=1.0)

    MK = R.get("mockup", {})
    MODE = MK.get("walls", "zoned" if MK else "none")        # slats, zoned, or none: the room's own walls kept (the Big room's storage check)
    ST = R.get("storage") or {}              # the storage area's spots (docs/rooms-plan.md, A1); the mock-up's keys if absent
    # ---------------------------------------------------------------- the back wall: the live room's pieces off
    off = ("booth_", "rec_sign", "slats_back", "cloth_back", "dado_back", "stagebox", "wallplate_back",
           "lead_multicore", "lead_overhead", "wallbox", "boothpendant")
    if MODE == "slats":
        off += ("qrd_", "trap_")
    else:
        off += ("slats_left", "slats_right", "cloth_left", "cloth_right", "panel_left", "panel_right")
    for o in list(scene.objects) if MODE != "none" else []:
        if o.name.startswith(off) or \
                (o.parent is not None and o.parent.name.startswith(("stagebox", "wallplate_back", "xlr_socket", "wallbox"))):
            o.hide_render = True
    for o in list(scene.objects) if MODE != "none" else []:          # everything under a hidden top (the stage box's sockets and the like)
        p = o.parent
        while p is not None:
            if p.hide_render and p.name.startswith(("stagebox", "wallplate_back", "wallbox")):
                o.hide_render = True
                break
            p = p.parent
    H = R["room"]["height"]
    sl, dz = R["room"]["slats"], R["room"]["dado"]["z"][1]
    pitch = sl["width"] + sl["gap"]
    cloth = bpy.data.materials.get("black_cloth") or foam
    fabrics = sorted([m for m in bpy.data.materials if m.name.startswith("fabric_")], key=lambda m: m.name)
    dark = bpy.data.materials.get("panel_charcoal") or (fabrics[0] if fabrics else foam)
    red = pbr("solo_linen_red", (0.20, 0.03, 0.025), rough=0.95)
    if fabrics and fabrics[0].node_tree and fabrics[0].node_tree.nodes.get("lr_tiled"):
        red = fabrics[0].copy()                 # the same linen, dyed deep red
        red.name = "solo_linen_red"
        red.node_tree.nodes["lr_tiled"].inputs[2].default_value = (0.24, 0.03, 0.025, 1)
    frame_m = bpy.data.materials.get("door") or wood
    for o in scene.objects:
        if o.name.startswith("trap_") and o.type == "MESH" and MODE != "none":
            o.data.materials.clear()
            o.data.materials.append(dark)

    def slat_run(name, a0, a1, z0, z1, along, face, sgn):
        """Oak slats over dark cloth from a0 to a1 along a wall. face: the slats' front plane; sgn: +1 if the room lies
        toward + from this wall."""
        n = int((a1 - a0) / pitch)
        if n < 1:
            return
        if along == "x":
            box((a1 - a0, 0.04, z1 - z0), ((a0 + a1) / 2, face - sgn * (sl["depth"] + 0.02), (z0 + z1) / 2), m=cloth, name=name + "_cloth")
            o = box((sl["width"], sl["depth"], z1 - z0), (a0 + pitch / 2, face - sgn * sl["depth"] / 2, (z0 + z1) / 2), m=oak, name=name)
            off_ = (pitch, 0, 0)
        else:
            box((0.04, a1 - a0, z1 - z0), (face - sgn * (sl["depth"] + 0.02), (a0 + a1) / 2, (z0 + z1) / 2), m=cloth, name=name + "_cloth")
            o = box((sl["depth"], sl["width"], z1 - z0), (face - sgn * sl["depth"] / 2, a0 + pitch / 2, (z0 + z1) / 2), m=oak, name=name)
            off_ = (0, pitch, 0)
        mod = o.modifiers.new("array", "ARRAY")
        mod.count, mod.use_relative_offset, mod.use_constant_offset = n, False, True
        mod.constant_offset_displace = off_

    def flush_absorbers(name, a0, a1, z0, z1, along, face, sgn, count, mats, ztop):
        """Fabric absorbers set flush into a walnut wall between a0 and a1: their faces and the walnut's in one plane
        (face), 0.10 deep, a walnut reveal round each."""
        rim, th = 0.06, 0.10
        w_ = (a1 - a0 - rim * (count + 1)) / count

        def bx(c0, c1, zz0, zz1, m, nm, bev=0.0):
            if along == "x":
                box((c1 - c0, th, zz1 - zz0), ((c0 + c1) / 2, face - sgn * th / 2, (zz0 + zz1) / 2), m=m, bev=bev, name=nm)
            else:
                box((th, c1 - c0, zz1 - zz0), (face - sgn * th / 2, (c0 + c1) / 2, (zz0 + zz1) / 2), m=m, bev=bev, name=nm)
        bx(a0, a1, dz, z0, wood, name + "_walnut")
        bx(a0, a1, z1, ztop, wood, name + "_walnut")
        c = a0
        for k in range(count):
            bx(c, c + rim, z0, z1, wood, name + "_walnut")
            bx(c + rim + 0.003, c + rim + w_ - 0.003, z0 + 0.003, z1 - 0.003, mats[k % len(mats)], name + "_absorber", bev=0.010)
            c += rim + w_
        bx(c, a1, z0, z1, wood, name + "_walnut")

    if MODE == "slats":                    # revision 1's walls: slats across the whole back wall too
        top = H - 0.32
        box((2 * hw, 0.04, H), (0, depth - 0.02, H / 2), m=cloth, name="solo_backing")
        box((2 * hw, 0.05, dz), (0, depth - 0.045, dz / 2), m=wood, name="solo_dado")
        box((2 * hw, 0.065, 0.03), (0, depth - 0.05, dz + 0.015), m=wood, bev=0.004, name="solo_dado_cap")
        o = box((sl["width"], sl["depth"], top - dz - 0.05), (-hw + pitch / 2, depth - 0.05, (top + dz + 0.05) / 2), m=oak, name="solo_slats")
        mod = o.modifiers.new("array", "ARRAY")
        mod.count, mod.use_relative_offset, mod.use_constant_offset = int(2 * hw / pitch), False, True
        mod.constant_offset_displace = (pitch, 0, 0)
        box((2 * hw, 0.03, H - top), (0, depth - 0.05, (H + top) / 2), m=wood, name="solo_head")
    elif MODE == "zoned":
        # zoned (owner, 2026-12-15: nothing on top of the slats): the back wall is the diffuser in the middle and an
        # absorber either side set flush in walnut, the corner traps beyond; the side walls run slats, then a walnut
        # section with absorbers flush in it, then slats again
        top = sl["z"][1]
        q = R["treatment"]["qrd"]
        trap = R["treatment"]["cornerTraps"][0]["face"] / math.sqrt(2)
        face_b = depth - 0.12
        box((2 * hw, 0.04, H), (0, depth - 0.02, H / 2), m=cloth, name="solo_backing")
        box((2 * hw, 0.12, dz), (0, depth - 0.06, dz / 2), m=wood, name="solo_dado")
        box((2 * hw, 0.135, 0.03), (0, depth - 0.0675, dz + 0.015), m=wood, bev=0.004, name="solo_dado_cap")
        box((2 * hw, 0.12, H - top), (0, depth - 0.06, (H + top) / 2), m=wood, name="solo_head")
        box((q["x"][1] - q["x"][0], 0.04, top - q["z"][1]), (0, depth - 0.02, (top + q["z"][1]) / 2), m=wood, name="solo_over_qrd")
        box((q["x"][1] - q["x"][0], 0.04, q["z"][0] - dz), (0, depth - 0.02, (q["z"][0] + dz) / 2), m=wood, name="solo_under_qrd")
        for sg in (-1, 1):
            a0, a1 = sorted((sg * (q["x"][1] + 0.01), sg * (hw - trap + 0.02)))
            flush_absorbers("solo_back%d" % sg, a0, a1, q["z"][0], q["z"][1], "x", face_b, -1, 1, [red], top)
        zones = MK.get("zones", {}).get("side", [])
        for side, sgn in (("left", 1), ("right", -1)):
            face = -sgn * (hw - T)                 # the slats' front plane on this wall; the room lies toward +sgn
            for k, (kind, y0, y1) in enumerate(zones):
                y1 = depth - trap if y1 is None else y1
                if kind == "slats":
                    slat_run("solo_slats_%s%d" % (side, k), y0, y1, sl["z"][0], top, "y", face, sgn)
                    box((T - sl["depth"], y1 - y0, top - sl["z"][0]), (-sgn * (hw - (T - sl["depth"]) / 2), (y0 + y1) / 2, (top + sl["z"][0]) / 2), m=cloth, name="solo_slats_back")
                else:
                    flush_absorbers("solo_zone_%s%d" % (side, k), y0, y1, 1.05, 2.05, "y", face, sgn, 2, [dark, red], top)
                    box((T - 0.10, y1 - y0, top - dz), (-sgn * (hw - (T - 0.10) / 2), (y0 + y1) / 2, (top + dz) / 2), m=cloth, name="solo_zone_back")
            # the wall's walnut frame, so the zones read as one wall: a band from the zones' top to the ceiling, and a
            # stile at each zone's edge, flush with the slats' face
            y_end = depth - trap
            box((0.12, y_end - T, H - top), (face - sgn * 0.06, (T + y_end) / 2, (H + top) / 2), m=wood, name="solo_wall_band")
            box((0.13, y_end - T, 0.03), (face - sgn * 0.065, (T + y_end) / 2, top + 0.015), m=wood, bev=0.004, name="solo_wall_rail")
            box((0.13, y_end - T, 0.03), (face - sgn * 0.065, (T + y_end) / 2, dz + 0.015), m=wood, bev=0.004, name="solo_wall_rail")
            edges = sorted({z_[1] for z_ in zones} | {z_[2] if z_[2] is not None else y_end for z_ in zones})
            for ye in edges:
                box((0.13, 0.06, top - dz), (face - sgn * 0.065, min(max(ye, T + 0.03), y_end - 0.03), (top + dz) / 2), m=wood, bev=0.004, name="solo_wall_stile")
            # A3: walnut trim a centimetre proud of the wall, over every joint the eye sees at the home view: a thin dark
            # edge showed where the slats meet a zone and along the dado's top (A2's trial, the cloth behind)
            for ye in edges:
                box((0.014, 0.05, top - dz + 0.02), (face + sgn * 0.008, min(max(ye, T + 0.025), y_end - 0.025), (top + dz) / 2), m=wood, bev=0.003, name="solo_wall_trim")
            for zz in (dz + 0.016, top - 0.006):
                box((0.014, y_end - T, 0.036), (face + sgn * 0.005, (T + y_end) / 2, zz), m=wood, bev=0.003, name="solo_wall_trim")

    # ---------------------------------------------------------------- outlines, so that nothing stands in anything
    taken = []

    def claim(name, x, y, w, d, yaw=0.0, z0=0.0, z1=3.0, ignore=()):
        import pedals
        P = pedals.ccw(pedals.rect(x, y, w, d, yaw))
        for n2, Q, a0, a1 in taken:
            if n2 in ignore:
                continue
            if z0 < a1 - 1e-4 and a0 < z1 - 1e-4 and pedals.overlap(P, Q):
                raise SystemExit("SOLO ROOM: %s stands in %s" % (name, n2))
        if not name.startswith("the place"):          # inside the floor, clear of the corner traps
            uf = R["room"]["usableFloor"]
            for px_, py_ in P:
                if not (uf["x"][0] - 1e-3 <= px_ <= uf["x"][1] + 1e-3 and uf["y"][0] - 1e-3 <= py_ <= uf["y"][1] + 1e-3):
                    raise SystemExit("SOLO ROOM: %s stands in a wall (%.3f, %.3f)" % (name, px_, py_))
                for t_ in R["treatment"].get("cornerTraps", []):
                    sx_ = -1 if t_["corner"] == "back-left" else 1
                    if (hw - sx_ * px_) + (depth - py_) < t_["face"] - 1e-3:
                        raise SystemExit("SOLO ROOM: %s stands in the %s bass trap" % (name, t_["corner"]))
        taken.append((name, P, z0, z1))

    # the places: a kit's footprint always (where a kit can stand, it is kept clear), and whatever is live at the others
    # (A1, 2026-12-16: every spot of every place is claimed, whatever is live, so the storage area and the stools are
    # checked against all that can ever stand at a place; a place's own spots are one or another, never all at once)
    live = R.get("band", {}) or {}
    own = {}
    for st in R["stations"]:
        names = ["the place (%s)" % x["id"] for x in st["spots"]]
        for s in sorted(st["spots"], key=lambda x: x["kind"] != "kit"):
            fp = s.get("footprint", R["kinds"][s["kind"]]["footprint"])
            own[s["id"]] = names
            claim("the place (" + s["id"] + ")", s["pos"][0], s["pos"][1], fp[0], fp[1], s.get("yaw", 0), 0, fp[2], ignore=names)

    # ---------------------------------------------------------------- instruments: one import of each, then linked copies
    sources = {}

    def instrument(model, loc, rot, tint, size=1.0):
        if model not in sources:
            before = set(bpy.data.objects)
            outer = list(RS["PARENTS"])                  # the source stands alone, outside whatever group asks for it
            del RS["PARENTS"][:]
            with group("solo_source_" + model, (0, 0, -20)):
                RS["models"].load(model, RS["PARENTS"][-1])
            RS["PARENTS"].extend(outer)
            bpy.context.view_layer.update()
            root = [o for o in bpy.data.objects if o not in before and o.parent is None][0]
            rows = [(o, root.matrix_world.inverted() @ o.matrix_world) for o in root.children_recursive if o.type == "MESH" and not o.hide_render]
            low = min((M @ Vector(c)).z for o, M in rows for c in o.bound_box)
            sources[model] = (rows, low)
            for o, _ in rows:
                o.hide_render = True
        rows, low = sources[model]
        with group("solo_%s" % model, loc, rot) as parent:
            parent.scale = (size,) * 3
            for src, M in rows:
                c = src.copy()
                c.hide_render = False
                scene.collection.objects.link(c)
                c.parent = parent
                c.matrix_parent_inverse.identity()
                Tm = M.copy()
                Tm.translation.z -= low
                c.matrix_basis = Tm
                if tint:
                    for s in c.material_slots:
                        s.link = "OBJECT"
                        s.material = tinted(src.data.materials[min(len(src.data.materials) - 1, list(c.material_slots).index(s))], tint, parent, RS["models"].LIBRARY[model]["length"])

    def tinted(m, t, frame, length):
        """As equipment.py: the body in another colour, the neck and headstock keep their wood."""
        c = m.copy()
        c.name = m.name + "~solo"
        nt = c.node_tree
        b = next((n for n in nt.nodes if n.type == "BSDF_PRINCIPLED"), None)
        if b is None:
            return c
        new, link = nt.nodes.new, nt.links.new

        def math_(op, x, y):
            n = new("ShaderNodeMath")
            n.operation = op
            for k, v in enumerate((x, y)):
                if isinstance(v, (int, float)):
                    n.inputs[k].default_value = v
                else:
                    link(v, n.inputs[k])
            return n.outputs[0]

        tc, sep = new("ShaderNodeTexCoord"), new("ShaderNodeSeparateXYZ")
        tc.object = frame
        link(tc.outputs["Object"], sep.inputs["Vector"])
        wide = math_("GREATER_THAN", math_("ABSOLUTE", sep.outputs["X"], 0.0), 0.034)
        low = math_("LESS_THAN", sep.outputs["Z"], 0.27 * length)
        fac = math_("MULTIPLY", math_("MAXIMUM", wide, low), math_("LESS_THAN", sep.outputs["Z"], 0.56 * length))
        s = b.inputs["Base Color"]
        h = new("ShaderNodeHueSaturation")
        h.inputs["Hue"].default_value, h.inputs["Saturation"].default_value, h.inputs["Value"].default_value = (0.5 + t[0]) % 1.0, t[1], t[2]
        mul, mix, dim = new("ShaderNodeMixRGB"), new("ShaderNodeMixRGB"), new("ShaderNodeMixRGB")
        mul.blend_type, dim.blend_type = "MULTIPLY", "MULTIPLY"
        mul.inputs["Fac"].default_value, dim.inputs["Fac"].default_value = 1.0, 1.0
        mul.inputs["Color2"].default_value = (*(t[3] if len(t) > 3 else (1, 1, 1)), 1)
        dim.inputs["Color2"].default_value = (0.5, 0.5, 0.5, 1)
        for into in (h.inputs["Color"], dim.inputs["Color1"]):
            if s.is_linked:
                link(s.links[0].from_socket, into)
            else:
                into.default_value = s.default_value
        link(h.outputs["Color"], mul.inputs["Color1"])
        link(fac, mix.inputs["Fac"])
        link(dim.outputs["Color"], mix.inputs["Color1"])
        link(mul.outputs["Color"], mix.inputs["Color2"])
        link(mix.outputs["Color"], s)
        return c

    GREEN, TEAL, BLUE, WINE, BLACK, SMOKE, OLIVE = (0.24, 0.8, 0.55), (0.40, 0.8, 0.6), (0.52, 0.7, 0.65), (-0.08, 0.9, 0.4), (0.0, 0.15, 0.22), (0.0, 0.1, 0.5), (0.10, 0.7, 0.5)
    SUNBURST = (0.02, 1.1, 0.75)
    PINE, RUST = (0.0, 1.0, 1.0, (0.035, 0.085, 0.06)), (0.0, 1.0, 1.0, (0.16, 0.05, 0.02))

    head, hoop = RS["mat_head"](), chrome
    shells = [pbr("solo_shell_red", (0.16, 0.012, 0.012), rough=0.2, clearcoat=0.8), pbr("solo_shell_amber", (0.34, 0.15, 0.04), rough=0.25, clearcoat=0.8),
              pbr("solo_shell_black", (0.012, 0.012, 0.014), rough=0.2, clearcoat=0.8), pbr("solo_shell_cream", (0.55, 0.48, 0.36), rough=0.3, clearcoat=0.6),
              pbr("solo_shell_steel", (0.6, 0.6, 0.62), rough=0.22, metallic=1.0), pbr("solo_shell_green", (0.02, 0.07, 0.05), rough=0.2, clearcoat=0.8)]

    def drum(x, y, z, r, h, shell, lugs=8, upright=True, yaw=0.0):
        rot = (0, 0, yaw) if upright else (radians(90), 0, yaw)
        with group("solo_drum", (x, y, z + (h / 2 if upright else r + 0.006)), rot):
            cyl(r - 0.006, h - 0.034, (0, 0, 0), m=shell, seg=72)
            for s in (-1, 1):
                cyl(r - 0.004, 0.004, (0, 0, s * (h / 2 - 0.012)), m=head, seg=72)
                torus(r, 0.0035, (0, 0, s * (h / 2 - 0.004)), m=hoop, seg=72, rseg=8)
                cyl(r + 0.002, 0.022, (0, 0, s * (h / 2 - 0.014)), m=hoop, seg=72, cap=False)
            for i in range(lugs):
                a = 2 * pi * i / lugs + 0.2
                c, s_ = cos(a), sin(a)
                box((0.016, 0.016, min(0.055, h * 0.4)), ((r + 0.002) * c, (r + 0.002) * s_, 0), (0, 0, a), m=hoop, bev=0.004)
                tube(((r + 0.007) * c, (r + 0.007) * s_, -h / 2 + 0.01), ((r + 0.007) * c, (r + 0.007) * s_, h / 2 - 0.01), 0.003, hoop, seg=8)

    web = pbr("solo_web", (0.035, 0.033, 0.03), rough=0.9)

    def drum_case(x, y, z, r, h, cover, name, shelf_=False):
        if not shelf_:
            claim(name, x, y, 2 * r + 0.02, 2 * r + 0.02, 0, z, z + h)
        m = covering[cover]
        with group("solo_" + name, (x, y, z), (0, 0, radians(rnd.uniform(-25, 25)))):
            cyl(r - 0.006, h * 0.62, (0, 0, h * 0.31), m=m, seg=72, bev=0.004)
            cyl(r, h * 0.42, (0, 0, h * 0.79), m=m, seg=72, bev=0.008)
            torus(r + 0.001, 0.004, (0, 0, h * 0.585), m=m, seg=72, rseg=8)
            box((0.038, 2 * r + 0.012, 0.004), (0, 0, h + 0.002), m=web, bev=0.001)
            for sy_ in (-1, 1):
                box((0.038, 0.004, h * 0.94), (0, sy_ * (r + 0.004), h * 0.53), m=web, bev=0.001)
            box((0.052, 0.008, 0.04), (0, -r - 0.007, h * 0.5), m=steel, bev=0.003)
            torus(0.045, 0.008, (0, 0, h + 0.006), (radians(90), 0, 0), m=covering["black"], seg=32, rseg=8)

    # ---------------------------------------------------------------- the rack: how a real multi-guitar floor rack holds them
    def shape_of(model):
        """The instrument's own points (its frame: neck up Z, front toward -Y, lowest point at z 0), for fitting it to the rack."""
        import numpy as np
        instrument(model, (0, 0, -40), (0, 0, 0), None)              # makes sure its source is loaded (this copy is removed)
        for o in [o for o in bpy.data.objects if o.name.startswith("solo_" + model) and o.location.z < -39]:
            for c in o.children_recursive:
                bpy.data.objects.remove(c, do_unlink=True)
            bpy.data.objects.remove(o, do_unlink=True)
        rows, low = sources[model]
        pts = []
        for o, M in rows:
            n = len(o.data.vertices)
            co = np.empty(n * 3, np.float32)
            o.data.vertices.foreach_get("co", co)
            co = np.c_[co.reshape(-1, 3), np.ones(n)] @ np.array(M).T
            pts.append(co[:, :3])
        P = np.vstack(pts)
        P = P[np.isfinite(P).all(1)]
        P[:, 2] -= low
        return P

    def build_rack(models):
        """A multi-guitar floor rack as real ones hold them: side by side like books, each instrument's face toward its
        neighbour (and toward the rack's front end), its edge toward the room; the lower edge of the body in a padded slot
        of the cradle, the neck in a padded yoke on the top bar, each leaning back in its own plane toward the wall."""
        import numpy as np
        rk = ST.get("rack") or MK.get("rack", {})
        RX, RY = rk.get("pos", (1.66, 3.62))               # local +X (the rack's length, where the faces look) toward the
        RYAW = -90.0 + rk.get("turn", RACK_TURN)           # front of the room; local +Y (the lean) toward the wall
        n_slots, gap = rk.get("slots", 5), 0.055
        yb, zc = 0.0, 0.060                                # the body's lowest point rests here, in its slot
        zn, rp = 0.70, 0.022                               # the top bar: height and padded radius
        lean0 = radians(13.0)
        # each instrument turned a quarter about its own upright: its face (-Y) to the rack's +X, its width along +Y
        shapes = []
        for m in models:                                   # (None: that slot empty; the catalogue renders one slot at a time)
            if m is None:
                shapes.append(None)
                continue
            P = shape_of(m)
            Q = np.c_[-P[:, 1], P[:, 0], P[:, 2]]
            shapes.append((m, Q, float(Q[:, 0].max() - Q[:, 0].min())))
        def lay(Q, th):                                     # tilt back by th in its own plane, lowest point to (yb, zc)
            c, s_ = math.cos(th), math.sin(th)
            wy, wz = Q[:, 1] * c + Q[:, 2] * s_, -Q[:, 1] * s_ + Q[:, 2] * c
            k = int(np.argmin(wz))
            return wy - wy[k] + yb, wz - wz[k] + zc, k
        # the slot's width: the widest body's lower edge (about its neck's line) inside the cradle's posts, and no two
        # instruments closer than gap
        def low_half(Q):                                    # about the middle of the body's lower edge
            wy, wz, k = lay(Q, lean0)
            lo = wz < zc + 0.025
            xm = float(Q[lo, 0].min() + Q[lo, 0].max()) / 2
            return float(np.abs(Q[lo, 0] - xm).max()), float(xm - Q[:, 0].min()), float(Q[:, 0].max() - xm)
        every = [m for m in ("strat", "lespaul", "es335", "acoustic", "pbass", "pjbass") if m in RS["models"].LIBRARY]
        allq = {sh[0]: sh[1] for sh in shapes if sh is not None}
        for m in every:                                    # the slots fit every instrument the app can store, not only these
            if m not in allq:
                P = shape_of(m)
                allq[m] = np.c_[-P[:, 1], P[:, 0], P[:, 2]]
        halves = [low_half(Q) for Q in allq.values()]
        print("RACK SLOT SIZES: " + ", ".join("%s edge %.3f, sides %.3f/%.3f" % (m, *low_half(Q)) for m, Q in allq.items()), flush=True)
        pitch = max([0.12] + [2 * (h[0] + 0.022) for h in halves] + [max(h[1] for h in halves) + max(h[2] for h in halves) + 0.02])
        L = (n_slots - 1) * pitch + 0.14
        # the bar's place, the same whatever stands in the rack: where a typical guitar's neck (a Strat's) meets it when
        # it leans lean0
        ref = allq.get("strat", next(iter(allq.values())) if allq else None)
        def reach(Q, th):                                   # how far back along the bar's line the instrument reaches
            wy, wz, k = lay(Q, th)
            band = np.abs(wz - zn) < rp
            return float((wy[band] + np.sqrt(rp ** 2 - (wz[band] - zn) ** 2)).max()) if band.any() else -9.0
        yn = reach(ref, lean0) if ref is not None else 0.17
        yf, yk = -0.24, yn + 0.14
        cy_ = (yf + yk) / 2
        a_ = radians(RYAW)
        claim("floor rack", RX - cy_ * math.sin(a_), RY + cy_ * math.cos(a_), L + 0.04, yk - yf + 0.02, RYAW, 0, zn + 0.1)
        pad = pbr("solo_rack_pad", (0.012, 0.012, 0.013), rough=0.9)
        report, spans = [], []
        with group("solo_rack", (RX, RY, 0.0), (0, 0, a_)):
            for sx in (-1, 1):                              # end frames: a floor foot across the rack, an upright, a brace
                x = sx * L / 2
                tube((x, yf, 0.018), (x, yk, 0.018), 0.013, metal)
                for yy in (yf, yk):
                    cyl(0.018, 0.016, (x, yy, 0.008), m=rubber, seg=20)
                tube((x, yk - 0.05, 0.03), (x, yn, zn), 0.013, metal)
                tube((x, yf + 0.06, 0.03), (x, yb + 0.04, zc - 0.012), 0.011, metal)
            tube((-L / 2, yb, zc - 0.030), (L / 2, yb, zc - 0.030), 0.013, metal)     # the cradle's bar
            box((L - 0.04, 0.11, 0.022), (0, yb, zc - 0.011), m=pad, bev=0.008, name="rack_cradle")
            tube((-L / 2, yn, zn), (L / 2, yn, zn), 0.013, metal)                    # the top bar
            tube((-L / 2 + 0.02, yn, zn), (L / 2 - 0.02, yn, zn), rp, pad)
            xs = [(i - (n_slots - 1) / 2) * pitch for i in range(n_slots)]
            for i, x in enumerate(xs):
                # the cradle's dividers: a padded post either side of the slot, short, so only the body's edge goes between them
                for sx in (-1, 1):
                    px_ = x + sx * pitch / 2
                    if abs(px_) < L / 2 - 0.03:
                        tube((px_, yb - 0.045, zc + 0.010), (px_, yb + 0.045, zc + 0.010), 0.012, pad)
            necks = {}
            for i, sh in enumerate(shapes):
                if i >= n_slots:
                    break
                if sh is None:
                    continue
                m, Q, thick = sh
                x = xs[n_slots - 1 - i]                     # the first in the list at the front end
                # its lower edge sits in the cradle's trough, which lets it stand up to 3 cm forward or back; at what lean,
                # nearest 13 degrees, does its neck rest on the bar with the edge inside the trough
                th, shift = None, 0.0
                for d in sorted(range(4, 26), key=lambda a: abs(a - 13)):
                    s_ = yn - reach(Q, radians(d))
                    if abs(s_) <= 0.03:
                        th, shift = radians(d), s_
                        break
                if th is None:
                    raise SystemExit("SOLO ROOM: %s cannot rest in the rack (bar too near or too far at every lean)" % m)
                wy, wz, k = lay(Q, th)
                wy = wy + shift
                lo = wz < zc + 0.025
                xmid = float(Q[lo, 0].min() + Q[lo, 0].max()) / 2         # the body's lower edge in the middle of its slot
                wx = Q[:, 0] - xmid + x
                spans.append((m, float(wx.min()), float(wx.max())))
                inside = int((((wy - yn) ** 2 + (wz - zn) ** 2) < (rp - 0.002) ** 2).sum())
                neck = (np.abs(wz - zn) < 0.04) & (wy > yn - rp - 0.06)
                nx0, nx1 = (float(wx[neck].min()), float(wx[neck].max())) if neck.any() else (x, x)
                low_pts = wz < zc + 0.025
                dx = float(np.abs(wx[low_pts] - x).max()) if low_pts.any() else 0
                dd = np.sqrt((wy - yn) ** 2 + (wz - zn) ** 2)
                kc = int(np.argmin(dd))
                report.append("%s rests on the bar at %.2f of its length (%.4f from its padding), its edge %.3f m from the trough's middle" % (m, float(Q[kc, 2] / Q[:, 2].max()), float(dd[kc] - rp), shift))
                report.append("%s: leans %.1f deg, thickness %.3f, neck half width %.3f in a yoke of half width 0.020, "
                              "%d points inside the bar, edge in the slot within %.3f of its middle (posts at %.3f)"
                              % (m, math.degrees(th), thick, (nx1 - nx0) / 2, inside, dx, pitch / 2 - 0.012))
                necks[x] = (nx0 + nx1) / 2
                Qk = Q[k]
                with group("solo_rack_slot", (x - xmid, yb + shift, zc), (-th, 0, 0)):
                    instrument(m, (0.0, -float(Qk[1]), -float(Qk[2])), (0, 0, radians(90)), None)
            for x in xs:                                    # the yoke on the top bar: two padded prongs either side of the neck
                for sx in (-1, 1):
                    px_ = necks.get(x, x) + sx * 0.030
                    tube((px_, yn - 0.004, zn + 0.010), (px_, yn - 0.050, zn + 0.060), 0.010, pad)
        # where each slot is in the room (slot 1 the front end), for the catalogue's draw order and its checks
        RACK_INFO.update(length=L, pitch=pitch, centre=(RX - cy_ * math.sin(a_), RY + cy_ * math.cos(a_), 0.0),
                         slots=[(RX + x * math.cos(a_) - yb * math.sin(a_), RY + x * math.sin(a_) + yb * math.cos(a_), 0.40)
                                for x in reversed(xs)])
        spans.sort(key=lambda t: t[1])
        for (a, a0, a1), (b, b0, b1) in zip(spans, spans[1:]):
            report.append("between %s and %s: %.3f m clear" % (a, b, b0 - a1))
        report.append("rack %.2f m long, %d slots %.3f apart, bar at y %.3f" % (L, n_slots, pitch, yn))
        print("RACK:\n  " + "\n  ".join(report), flush=True)

    # ---------------------------------------------------------------- the room's own studio pieces (always there)
    # a gobo in the back left corner, angled toward the place: fabric in a wooden frame on two feet
    if MK.get("gobo"):
     gx, gy, gyaw, gw, gh = MK["gobo"]
     light_fabric = dark
     claim("gobo", gx, gy, gw, 0.42, gyaw, 0, gh + 0.1)
     with group("solo_gobo", (gx, gy, 0.0), (0, 0, radians(gyaw))):
         box((gw - 0.06, 0.09, gh - 0.06), (0, 0, 0.12 + gh / 2), m=light_fabric, bev=0.012, name="gobo_fabric")
         for sx in (-1, 1):
             box((0.035, 0.10, gh), (sx * (gw / 2 - 0.0175), 0, 0.12 + gh / 2), m=frame_m, bev=0.004, name="gobo_frame")
             box((0.05, 0.40, 0.05), (sx * (gw / 2 - 0.08), 0, 0.025), m=metal, bev=0.006, name="gobo_foot")
             tube((sx * (gw / 2 - 0.08), 0, 0.05), (sx * (gw / 2 - 0.08), 0, 0.14), 0.012, metal)
         for zz in (0.12, 0.12 + gh):
             box((gw, 0.10, 0.035), (0, 0, zz), m=frame_m, bev=0.004, name="gobo_frame")

    # a tall floor lamp in the corner behind it: a warm practical
    lamp = MK.get("lamp")
    lx, ly = lamp if lamp else (0.0, -50.0)
    if lamp:
        claim("floor lamp", lx, ly, 0.30, 0.30, 0, 0, 1.75)
    shade = pbr("solo_shade", (0.55, 0.36, 0.17), rough=0.8, emission=(1.0, 0.55, 0.22), strength=2.4)
    with group("solo_lamp", (lx, ly, 0.0)):
        cyl(0.14, 0.025, (0, 0, 0.0125), m=metal, seg=48, bev=0.006)
        tube((0, 0, 0.02), (0, 0, 1.48), 0.011, brass)
        cyl(0.21, 0.26, (0, 0, 1.55), m=shade, r2=0.17, seg=56, cap=False)
    ld = bpy.data.lights.new("solo_lamp_bulb", "POINT")
    ld.energy, ld.color, ld.shadow_soft_size = 28.0, (1.0, 0.56, 0.26), 0.06
    lo = bpy.data.objects.new("solo_lamp_bulb", ld)
    scene.collection.objects.link(lo)
    lo.location = (lx, ly, 1.52)
    lo.visible_camera = False
    if not lamp:
        for o in [o for o in bpy.data.objects if o.name.startswith("solo_lamp")]:
            o.hide_render = True

    # a cable run: trunking along the foot of the back and side walls, and a wall plate on the back wall
    trunk_m = pbr("solo_trunking", (0.03, 0.03, 0.032), rough=0.5)
    wall = depth - (0.12 if MODE != "slats" else 0.05)
    if MK.get("trunking", MODE != "none"):
        box((2 * hw - 0.02, 0.05, 0.035), (0, wall - 0.025, 0.0175), m=trunk_m, bev=0.004, name="solo_trunking")
        for sg in (-1, 1):
            box((0.05, depth - 0.4, 0.035), (sg * (hw - T - 0.025), depth / 2 + 0.15, 0.0175), m=trunk_m, bev=0.004, name="solo_trunking")
        with group("solo_wallplate", (1.30, wall - 0.002, 0.30), (radians(90), 0, 0)):
            box((0.14, 0.11, 0.012), (0, 0, -0.004), m=steel, bev=0.002)
            for k in range(3):
                cyl(0.012, 0.004, ((k - 1) * 0.04, 0.0, 0.004), m=RS["mat_black_metal"](), seg=24)
        tube((1.30, wall - 0.03, 0.24), (1.30, wall - 0.03, 0.035), 0.012, trunk_m)

    # ---------------------------------------------------------------- the player's gear that is not live (owner, 2026-12-15):
    # only what the player has; nothing at all when they have nothing else
    stored = stored or {}
    # (A2, 2026-12-16: each storage piece and each stool is also a builder of its own, returned to the caller, so the
    # catalogue can render one at a time: art/stage_catalogue.py, rooms with "places")
    walls = [(w["pos"], w.get("yaw", -90)) for w in ST["wall"]] if ST.get("wall") else \
        [(p_, -90) for p_ in MK.get("wall", [[lwall + 0.30, 3.78]])]

    def store_keys(n_):
        """the keyboard, when the player has one and it is not live: against the left wall, under the absorbers"""
        (kx, ky), kyaw = walls[n_]
        claim("keyboard %d" % (n_ + 1), kx, ky, 1.45, 0.55, kyaw, 0, 1.1)
        with group("solo_keys", (kx, ky, 0.0), (0, 0, radians(kyaw))):     # -90: its front toward +X; 180: toward the camera
            G["builder"]("keys")()

    cases_turns = rnd.getstate()          # (the cases' turns the same at every build)

    def store_cases():
        """the kit, when the player has one and it is not live: three drum cases stacked by the wall, the cymbal bag
        leaning on them"""
        rnd.setstate(cases_turns)
        dx_, cy = ST["cases"]["pos"] if ST.get("cases") else MK.get("cases", (rwall - 0.30, 4.78))
        bx_, by_, byaw = (ST.get("cases") or {}).get("bag", (-0.42, 0.0, -90))     # the cymbal bag, from the cases' centre
        drum_case(dx_, cy, 0.0, 0.27, 0.46, "black", "drum_case_a")
        drum_case(dx_ + 0.01, cy, 0.475, 0.215, 0.36, "black", "drum_case_b")
        drum_case(dx_ - 0.01, cy - 0.01, 0.85, 0.17, 0.20, "black", "drum_case_c")
        with group("solo_cymbal_bag", (dx_ + bx_, cy + by_, 0.0), (radians(78), 0, radians(byaw))):
            cyl(0.30, 0.07, (0, 0.30, 0.0), (0, 0, 0), m=covering["black"], seg=72, bev=0.02)
            torus(0.30, 0.006, (0, 0.30, 0.0), m=edge, seg=72, rseg=8)
            box((0.10, 0.025, 0.02), (0, 0.61, 0.03), m=web, bev=0.005)
        claim("cymbal bag", dx_ + bx_, cy + by_, 0.26, 0.62, byaw + 90, 0, 0.62)

    stools = (R.get("places") or {}).get("stools") or R.get("stools") or {}     # (A3: the Big room's, with no "places")

    def stool_at(st, live_):
        """a stool at a guitar or bass place (owner, 2026-12-15): beside the stand, on the outside. (A1: the stool is the
        spot <place>.stool of the room file's "places", where it stands in the room; the mock-up's offsets from the stand
        if absent.) Checked against everything that can stand at the other places, and what is live at its own."""
        sid = st["id"] + ".stand"
        stools = (R.get("places") or {}).get("stools") or R.get("stools") or {}     # (read at each call: A3's probe moves it)
        if st["id"] in stools:
            (x_, y_), yaw_ = stools[st["id"]]["pos"], stools[st["id"]]["yaw"]
        elif st["id"] in MK.get("stools", {}):
            ax, dy, yaw = MK["stools"][st["id"]][:3]       # ax: away from the room's middle line (negative: toward it)
            sp = next(x for x in st["spots"] if x["id"] == sid)
            sgn = 1 if sp["pos"][0] > 0.05 else -1
            x_, y_, yaw_ = sp["pos"][0] + sgn * ax, sp["pos"][1] + dy, -sgn * yaw
        else:
            return False
        mine = ["the place (%s)" % x["id"] for x in st["spots"] if x["id"] not in live_]
        claim("stool at " + st["id"], x_, y_, 0.44, 0.44, 0, 0, 0.8, ignore=mine)
        player_stool(G, x_, y_, yaw_)
        return True

    for n_ in range(min(len(walls), int(stored.get("keys", 0)))):
        store_keys(n_)
    if stored.get("cases"):
        store_cases()
    # the player's other guitars and basses on the floor rack, each in its own model and finish; none when there are none;
    # beyond the slots, the first ones
    rack = list(stored.get("rack", []))[:(ST.get("rack") or MK.get("rack", {})).get("slots", 5)]
    if rack:
        build_rack(rack)
    for st in R["stations"]:
        if st["id"] + ".stand" in live and not os.environ.get("LIVEROOM_STOOL_PROBE"):   # (A3: the probe places them itself)
            stool_at(st, live)

    session_light(MK.get("light"), R, scene, box, pbr)
    for o in bpy.data.objects if MODE != "none" else []:   # no mirror image of the big soft lights in lacquer and chrome
        if o.name.startswith("cloudfill") or (o.name.startswith("track") and (o.type == "LIGHT" or "_lens" in o.name)):
            o.visible_glossy = False                        # (the Big room: its light as its plate was rendered)
    if MK.get("cloud"):                   # (A3: the Small room's cloud read as a dark slab at the top of the picture)
        cl = pbr("solo_cloud", tuple(MK["cloud"]), rough=0.95)
        for o in bpy.data.objects:
            if o.type == "MESH" and o.name.startswith("cloud") and "cable" not in o.name:
                o.data.materials.clear()
                o.data.materials.append(cl)
    import room_styles                   # a style mock-up (owner, 2026-12-16): the shell re-dressed, the floor plan untouched
    if room_styles.chosen(R):
        room_styles.apply(room_styles.chosen(R), R, scene, RS, claim, MK)
    print("SOLO ROOM: %d pieces on the floor, none in another" % len(taken), flush=True)
    import lookdev
    lookdev.strip_logos()
    patch_pictures()
    n_taken = len(taken)

    def forget():
        """Back to the room as furnished: what the builders claimed since is let go (the caller removes the objects)."""
        del taken[n_taken:]

    def keep():
        """What the builders claimed since stays claimed from now on (A3's stool probe: the storage area's outlines)."""
        nonlocal n_taken
        n_taken = len(taken)

    return dict(rack=build_rack, rack_info=RACK_INFO, keys=store_keys, walls=walls, cases=store_cases, stool=stool_at,
                forget=forget, keep=keep, slots=(ST.get("rack") or MK.get("rack", {})).get("slots", 5))


RACK_INFO = {}


def session_light(L, R, scene, box, pbr):
    """Working light for a session (owner, 2026-12-15: "They're so dark"): a warm linear light in a slot along the top
    of each wall, washing the walls and filling the room; the cloud's fill, the downlights and the track spots raised by
    the given gains. L: {"cove": watts per metre, "coveKelvin": k, "cloud": gain, "down": gain, "track": gain,
    "sconce": gain}; None leaves the light as it was."""
    if not L:
        return
    D, W, H = R["room"]["depth"], R["room"]["width"], R["room"]["height"]
    hw, T = W / 2, R["room"]["treatment"]
    col = {2700: (1.0, 0.64, 0.33), 3000: (1.0, 0.70, 0.42), 3500: (1.0, 0.76, 0.54)}[L.get("coveKelvin", 3000)]
    glow = pbr("solo_cove_glow", (1.0, 0.85, 0.6), rough=0.5, emission=(1.0, 0.80, 0.55), strength=6.0)
    gains = {"cloudfill": L.get("cloud", 1.0), "downlight": L.get("down", 1.0), "track": L.get("track", 1.0),
             "sconce": L.get("sconce", 1.0)}
    for o in bpy.data.objects:
        if o.type == "LIGHT":
            for k, g in gains.items():
                if o.name.startswith(k):
                    o.data.energy *= g
    wpm = L.get("cove", 0.0)
    if wpm <= 0:
        return
    # name, the light's centre, its size, its turn (toward its wall), where the glowing slot runs
    runs = [("left", (-hw + T + 0.18, D / 2), (0.16, D - 0.6), (0, radians(35), 0), (-hw + T + 0.02, D / 2), (0.03, D - 0.3)),
            ("right", (hw - T - 0.18, D / 2), (0.16, D - 0.6), (0, radians(-35), 0), (hw - T - 0.02, D / 2), (0.03, D - 0.3)),
            ("back", (0, D - 0.30), (W - 0.6, 0.16), (radians(35), 0, 0), (0, D - 0.14), (W - 0.4, 0.03)),
            ("front", (0, T + 0.18), (W - 0.6, 0.16), (radians(-35), 0, 0), (0, T + 0.02), (W - 0.4, 0.03))]
    for name, (cx, cy), (sx, sy), rot, (gx, gy), (gw, gd) in runs:
        ld = bpy.data.lights.new("cove_" + name, "AREA")
        ld.shape, ld.size, ld.size_y = "RECTANGLE", sx, sy
        ld.energy, ld.color = wpm * max(sx, sy), col
        o = bpy.data.objects.new("cove_" + name, ld)
        scene.collection.objects.link(o)
        o.location, o.rotation_euler = (cx, cy, H - 0.10), rot
        o.visible_camera = False
        box((gw, gd, 0.025), (gx, gy, H - 0.03), m=glow, name="cove_slot")


def _pixels(im):
    import numpy as np
    W, H = im.size
    px = np.empty(W * H * 4, np.float32)
    im.pixels.foreach_get(px)
    return px.reshape(H, W, 4)


def _fill_rows(a, hit):
    """Each masked pixel of each row: the row's unmasked pixels either side, interpolated (as lookdev.strip_logos does)."""
    import numpy as np
    for r in range(a.shape[0]):
        ok, bad = np.flatnonzero(~hit[r]), np.flatnonzero(hit[r])
        if len(bad) and len(ok):
            for c in range(3):
                a[r, bad, c] = np.interp(bad, ok, a[r, ok, c])


def _grow(hit, n):
    for _ in range(n):
        g = hit.copy()
        g[1:] |= hit[:-1]; g[:-1] |= hit[1:]; g[:, 1:] |= hit[:, :-1]; g[:, :-1] |= hit[:, 1:]
        hit = g
    return hit


def patch_pictures():
    """Two fixes to downloaded pictures, made in memory at build time (the files are untouched):
    the rug photograph's gap: the carpet was photographed in two pieces, and near one end the white backdrop shows
    between them (a pale line across the rug); and the semi-hollow guitar's tailpiece and pickup covers, whose maker's
    and patent lettering is in its metal/roughness and normal pictures, not in its colour."""
    done = set()
    for m in bpy.data.materials:
        if not m.node_tree:
            continue
        base = m.name.split(".")[0]
        for n in m.node_tree.nodes:
            if n.type != "TEX_IMAGE" or n.image is None or n.image.name in done:
                continue
            im = n.image
            name = (im.filepath or im.name).lower()
            if base.startswith("rug_") and "carpet" in name and im.size[0] == 1920:
                px = _pixels(im)
                top = px[::-1]
                a = top[2360:2774, 925:1010, :3]
                hit = _grow(a.sum(2) > 2.25, 3)            # the white backdrop, and its soft edge
                _fill_rows(a, hit)
            elif base == "Material_003_1001" and im.size[0] == 4096:
                px = _pixels(im)
                top = px[::-1]
                links = [l for l in m.node_tree.links if l.from_node == n]
                to_normal = any(l.to_node.type == "NORMAL_MAP" for l in links)
                to_colour = any(l.to_socket.name == "Base Color" for l in links)
                if to_normal:                               # the pickup covers' embossed name: copy the plain ridges down over it
                    top[3810:3985, 1288:1388, :] = top[3800:3801, 1288:1388, :]
                elif not to_colour and im.colorspace_settings.name == "Non-Color":   # metal/roughness: the patent plate's lettering
                    a = top[3736:4081, 950:1190, :3]
                    hit = _grow(a[:, :, 0] < 0.55, 2)       # the plate is magenta (red high); the letters are not; nor the rim
                    rim = (a[:, :, 0] > 0.55) & (a[:, :, 1] > 0.45)
                    hit &= ~rim
                    _fill_rows(a, hit)
                else:
                    continue
            else:
                continue
            im.pixels.foreach_set(px.ravel())
            im.update()
            if im.packed_file is None:                   # a picture read from disk: the render would read the file again
                im.pack()
            done.add(im.name)
            print("PATCHED %s (%s)" % (im.name, base), flush=True)


def player_stool(G, x, y, yaw=0.0):
    """A studio bar stool for a guitarist or bassist, beside the stand. Part of the player's place in the mock-up (a real
    version would make it one of the guitar and bass place's items, drawn with them)."""
    RS = G["RS"]
    cyl, tube, torus, group, pbr = (RS[k] for k in ("cyl", "tube", "torus", "group", "pbr"))
    metal, leather = RS["mat_black_metal"](), RS["mat_leather"]()
    with group("solo_player_stool", (x, y, 0.0), (0, 0, radians(yaw))):
        cyl(0.18, 0.075, (0, 0, 0.735), m=leather, seg=56, bev=0.025)
        cyl(0.11, 0.03, (0, 0, 0.69), m=metal, seg=40, bev=0.005)
        tube((0, 0, 0.30), (0, 0, 0.69), 0.022, RS["mat_chrome"]())
        for k in range(4):
            a = pi / 4 + k * pi / 2
            tube((0.05 * cos(a), 0.05 * sin(a), 0.32), (0.24 * cos(a), 0.24 * sin(a), 0.0), 0.012, metal)
            cyl(0.016, 0.012, (0.24 * cos(a), 0.24 * sin(a), 0.006), m=RS["mat_rubber"](), seg=20)
        torus(0.165, 0.009, (0, 0, 0.27), m=RS["mat_chrome"](), seg=48, rseg=8)

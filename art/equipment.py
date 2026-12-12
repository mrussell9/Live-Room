"""The equipment room's furniture (art/stage/equipment.json; 2026-12-10): a full, lived-in store of instruments behind the
rug where the app draws a player's own gear. Scenery only, baked into the plate.

    equipment.furnish(B, G, scene)      # after art/lookdev.py's apply(), before anything is rendered

Every instrument is one of the models in Assets/models (art/items.json has their licences), repeated, some in other
colours; amps are the plain ones of art/amp_shapes.py in other
coverings; racks, shelves, cases, loose drums, microphones and coiled cables are our own
shapes, with no names on them. Built from a fixed seed. It must read as scenery, not as a choice (the beginner review, 2026-12-10): no instrument in the finish
the sidebar offers, kinds it does not have among them, dark, and out of focus (equipment.json). Nothing may stand in anything else: every piece has an outline on
its floor or shelf, and furnish() stops if two of them meet. Imports bpy: a build tool in art/, never part of the app.
"""
import bpy, math, random
from math import radians, pi, sin, cos
from mathutils import Vector


def furnish(B, G, scene):
    RS, R = G["RS"], B["R"]
    box, cyl, tube, sphere, torus, group, pbr = (RS[k] for k in ("box", "cyl", "tube", "sphere", "torus", "group", "pbr"))
    rnd = random.Random(7)
    depth = R["room"]["depth"]
    wall = depth - 0.05                                             # the face of the back wall's cladding
    metal, rubber, chrome, steel = RS["mat_black_metal"](), RS["mat_rubber"](), RS["mat_chrome"](), RS["mat_steel"]()
    wood = bpy.data.materials.get("dado") or bpy.data.materials["riser"]
    oak = bpy.data.materials["slat"]
    foam = pbr("eq_foam", (0.015, 0.015, 0.016), rough=0.95)
    covering = {k: RS["mat_covering"]("eq_case_" + k, c, 700, 0.3) for k, c in
                dict(black=(0.014, 0.014, 0.015), brown=(0.10, 0.045, 0.02), tweed=(0.36, 0.25, 0.12), blue=(0.02, 0.035, 0.07), grey=(0.07, 0.07, 0.075)).items()}
    edge = pbr("eq_edge", (0.45, 0.45, 0.47), rough=0.35, metallic=1.0)
    brass = pbr("eq_brass", (0.55, 0.38, 0.14), rough=0.35, metallic=1.0)

    # ---------------------------------------------------------------- the back wall: the live room's own pieces off, slats across
    for o in list(scene.objects):
        if o.name.startswith(("qrd_", "booth_", "rec_sign", "slats_back", "cloth_back", "dado_back", "trap_", "stagebox", "wallplate_back", "lead_multicore")) or \
                (o.parent is not None and o.parent.name.startswith(("stagebox", "wallplate_back", "xlr_socket")) and o.matrix_world.translation.y > 6):
            o.hide_render = True
    hw = R["room"]["width"] / 2
    sl, dz = R["room"]["slats"], R["room"]["dado"]["z"][1]
    box((2 * hw, 0.04, 3.3), (0, depth - 0.02, 1.65), m=bpy.data.materials.get("black_cloth") or foam, name="eq_backing")
    box((2 * hw, 0.05, dz), (0, depth - 0.045, dz / 2), m=wood, name="eq_dado")
    box((2 * hw, 0.065, 0.03), (0, depth - 0.05, dz + 0.015), m=wood, bev=0.004, name="eq_dado_cap")
    pitch = sl["width"] + sl["gap"]
    o = box((sl["width"], sl["depth"], 3.0 - dz - 0.05), (-hw + pitch / 2, depth - 0.05, (3.0 + dz + 0.05) / 2), m=oak, name="eq_slats")
    mod = o.modifiers.new("array", "ARRAY")
    mod.count, mod.use_relative_offset, mod.use_constant_offset = int(2 * hw / pitch), False, True
    mod.constant_offset_displace = (pitch, 0, 0)
    box((2 * hw, 0.03, 0.3), (0, depth - 0.05, 3.15), m=wood, name="eq_head")

    # ---------------------------------------------------------------- outlines, so that nothing stands in anything
    taken = []

    def claim(name, x, y, w, d, yaw=0.0, z0=0.0, z1=3.0):
        import pedals
        P = pedals.ccw(pedals.rect(x, y, w, d, yaw))
        for n2, Q, a0, a1 in taken:
            if z0 < a1 - 1e-4 and a0 < z1 - 1e-4 and pedals.overlap(P, Q):
                raise SystemExit("EQUIPMENT ROOM: %s stands in %s" % (name, n2))
        taken.append((name, P, z0, z1))

    # ---------------------------------------------------------------- instruments: one import of each, then linked copies
    sources = {}

    def instrument(model, loc, rot, tint, size=1.0):
        """A copy of an instrument (its neck up, its front toward -Y) at loc. tint: (hue shift, saturation, value) of its
        whole finish, for another colour of the same guitar."""
        if model not in sources:
            before = set(bpy.data.objects)
            with group("eq_source_" + model, (0, 0, -20)) as g:
                RS["models"].load(model, RS["PARENTS"][-1])
            bpy.context.view_layer.update()
            root = [o for o in bpy.data.objects if o not in before and o.parent is None][0]
            rows = [(o, root.matrix_world.inverted() @ o.matrix_world) for o in root.children_recursive if o.type == "MESH" and not o.hide_render]
            low = min((M @ Vector(c)).z for o, M in rows for c in o.bound_box)
            sources[model] = (rows, low)
            for o, _ in rows:
                o.hide_render = True
        rows, low = sources[model]
        with group("eq_%s" % model, loc, rot) as parent:
            parent.scale = (size,) * 3
            for src, M in rows:
                c = src.copy()                                       # the mesh itself is shared
                c.hide_render = False
                scene.collection.objects.link(c)
                c.parent = parent
                c.matrix_parent_inverse.identity()
                T = M.copy()
                T.translation.z -= low
                c.matrix_basis = T
                if tint:
                    for s in c.material_slots:
                        s.link = "OBJECT"
                        s.material = tinted(src.data.materials[min(len(src.data.materials) - 1, list(c.material_slots).index(s))], tint, parent, RS["models"].LIBRARY[model]["length"])

    def tinted(m, t, frame, length):
        """The same material with the body in another colour; the neck and headstock keep their wood. frame: the
        instrument's own axes (its neck up Z). t: hue shift, saturation, value, and for a white one a colour to multiply."""
        c = m.copy()
        c.name = m.name + "~eq"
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
        dim.inputs["Color2"].default_value = (0.5, 0.5, 0.5, 1)                # the necks darker too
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

    # (hue shift, saturation, value): none is a finish that a player can choose
    GREEN, TEAL, BLUE, WINE, BLACK, SMOKE, OLIVE = (0.24, 0.8, 0.55), (0.40, 0.8, 0.6), (0.52, 0.7, 0.65), (-0.08, 0.9, 0.4), (0.0, 0.15, 0.22), (0.0, 0.1, 0.5), (0.10, 0.7, 0.5)

    def banjo(loc, rot):
        """Our own: a round body with a drum's head and hoop, a slim neck and a small headstock. Its foot at loc."""
        dark = pbr("eq_banjo_wood", (0.07, 0.028, 0.012), rough=0.35, clearcoat=0.4)
        with group("eq_banjo", loc, rot):
            cyl(0.140, 0.065, (0, 0, 0.145), (radians(90), 0, 0), dark, seg=72)
            cyl(0.136, 0.004, (0, -0.034, 0.145), (radians(90), 0, 0), pbr("eq_banjo_head", (0.17, 0.145, 0.105), rough=0.7), seg=72)
            torus(0.139, 0.006, (0, -0.033, 0.145), (radians(90), 0, 0), chrome, seg=72, rseg=8)
            for i in range(16):
                a = 2 * pi * i / 16
                tube((0.147 * cos(a), -0.030, 0.145 + 0.147 * sin(a)), (0.147 * cos(a), 0.026, 0.145 + 0.147 * sin(a)), 0.0035, chrome, seg=8)
            box((0.046, 0.026, 0.50), (0, -0.016, 0.52), m=dark, bev=0.007)
            box((0.044, 0.005, 0.49), (0, -0.031, 0.52), m=pbr("eq_banjo_board", (0.015, 0.011, 0.009), rough=0.5), bev=0.001)
            box((0.085, 0.016, 0.15), (0, -0.010, 0.84), (radians(-8), 0, 0), dark, bev=0.010)
            for sx in (-1, 1):
                for k in range(2):
                    tube((sx * 0.040, -0.008, 0.81 + k * 0.05), (sx * 0.062, -0.008, 0.81 + k * 0.05), 0.0045, chrome, seg=10)
            for k in range(4):
                tube(((k - 1.5) * 0.009, -0.040, 0.06), ((k - 1.5) * 0.008, -0.036, 0.78), 0.0006, chrome, seg=6)
            box((0.05, 0.010, 0.008), (0, -0.041, 0.10), m=dark, bev=0.001)

    PINE, RUST = (0.0, 1.0, 1.0, (0.035, 0.085, 0.06)), (0.0, 1.0, 1.0, (0.16, 0.05, 0.02))            # for the white bass

    # along the wall, hung by their necks from a wooden rail
    rail_z = 2.46
    box((4.30, 0.035, 0.12), (0, wall - 0.035, rail_z), m=wood, bev=0.006, name="eq_rail")
    hung = [("es335", GREEN), ("strat", TEAL), ("banjo", None), ("pjbass", BLUE), ("acoustic", WINE), ("small", SMOKE),
            ("lespaul", BLACK), ("acoustic", BLACK), ("es335", BLACK), ("strat", OLIVE)]
    for i, (m, t) in enumerate(hung):
        x = (i - (len(hung) - 1) / 2) * 0.425
        L = {"banjo": 0.915, "small": 0.64}.get(m) or RS["models"].LIBRARY[m]["length"]
        neck = rail_z - 0.015                                         # the fork holds the neck just under the headstock
        z = neck - L * 0.845
        yaw = radians(rnd.uniform(-5, 5))
        y = wall - 0.145
        if m == "banjo":
            banjo((x, y, z), (0, 0, yaw))
        elif m == "small":                                            # a small-bodied acoustic, dark
            instrument("acoustic", (x, y, z), (0, 0, yaw), t, L / RS["models"].LIBRARY["acoustic"]["length"])
        else:
            instrument(m, (x, y, z), (0, 0, yaw), t)
        claim("hung %s %d" % (m, i), x, y, 0.40 if m != "acoustic" else 0.41, 0.14, 0, z, z + L)
        cyl(0.022, 0.012, (x, wall - 0.058, rail_z), (radians(90), 0, 0), metal, seg=24)
        tube((x, wall - 0.055, rail_z), (x, y + 0.045, rail_z), 0.006, metal)
        tube((x - 0.035, y + 0.045, rail_z), (x + 0.035, y + 0.045, rail_z), 0.006, metal)
        for sx in (-1, 1):
            tube((x + sx * 0.035, y + 0.045, rail_z), (x + sx * 0.035, y - 0.045, rail_z + 0.004), 0.009, foam)

    # cables on pegs at the left
    box((1.30, 0.035, 0.10), (-3.02, wall - 0.035, 2.16), m=wood, bev=0.006, name="eq_pegs")
    for i in range(6):
        x, r_ = -3.02 + (i - 2.5) * 0.215, 0.088 + 0.012 * rnd.random()
        claim("coil %d" % i, x, wall - 0.12, 0.205, 0.10, 0, 1.7, 2.2)
        tube((x, wall - 0.05, 2.17), (x, wall - 0.17, 2.185), 0.007, metal)
        coil(RS, rubber, (x, wall - 0.115, 2.172 - r_), r_, rnd, flat=False)

    # on the floor in front of it, two long racks side by side, every guitar turned the same way
    turn = radians(-34)
    racks = [(-0.90, [("strat", BLACK), ("pjbass", WINE), ("lespaul", GREEN), ("strat", BLUE), ("es335", OLIVE), ("pbass", PINE)]),
             (1.14, [("lespaul", WINE), ("strat", GREEN), ("pbass", RUST), ("es335", BLUE), ("strat", WINE), ("pjbass", BLACK)])]
    ry = 6.72
    for k, (rx, row) in enumerate(racks):
        w = 1.94
        claim("rack %d" % k, rx, ry, w, 0.46, 0, 0, 1.3)
        for yy, zz in ((-0.20, 0.07), (0.16, 0.07)):
            tube((rx - w / 2 + 0.02, ry + yy, zz), (rx + w / 2 - 0.02, ry + yy, zz), 0.012, metal)
        for yy in (-0.12, 0.02):
            tube((rx - w / 2 + 0.03, ry + yy, 0.092), (rx + w / 2 - 0.03, ry + yy, 0.092), 0.020, foam)
        for yy in (-0.12, 0.02):
            for sx in (-1, 1):
                tube((rx + sx * (w / 2 - 0.02), ry + yy, 0.07), (rx + sx * (w / 2 - 0.02), ry + yy, 0.10), 0.008, metal)
        tube((rx - w / 2 + 0.02, ry + 0.17, 0.76), (rx + w / 2 - 0.02, ry + 0.17, 0.76), 0.012, metal)
        tube((rx - w / 2 + 0.04, ry + 0.17, 0.76), (rx + w / 2 - 0.04, ry + 0.17, 0.76), 0.019, foam)
        for sx in (-1, 1):
            x = rx + sx * (w / 2 - 0.02)
            tube((x, ry - 0.20, 0.07), (x, ry + 0.16, 0.07), 0.012, metal)
            tube((x, ry + 0.16, 0.07), (x, ry + 0.17, 0.76), 0.012, metal)
            for yy in (-0.20, 0.16):
                tube((x, ry + yy, 0.07), (x, ry + yy, 0.0), 0.012, metal)
                cyl(0.016, 0.014, (x, ry + yy, 0.007), m=rubber, seg=20)
        n = len(row)
        for i, (m, t) in enumerate(row):
            x = rx + (i - (n - 1) / 2) * 0.30
            lean = radians(-9)
            instrument(m, (x, ry - 0.06, 0.112), (lean, 0, turn + radians(rnd.uniform(-2, 2))), t)

    # ---------------------------------------------------------------- amps, stacked at the left
    def amp(item, cover, x, y, z, yaw, w, d, h):
        """One of our plain amps, in a covering that no amp a player can choose has."""
        claim(item, x, y, w, d, yaw, z, z + h)
        with group("eq_amp_" + item, (x, y, z), (0, 0, radians(yaw))) as g:
            G["builder"](item)()
        n = 0
        for o in g.children_recursive:
            for slot in getattr(o, "material_slots", []):
                if slot.material and slot.material.name.split(".")[0].startswith("amp2_cover_black"):
                    slot.link = "OBJECT"
                    slot.material = covering[cover]
                    n += 1
        print("EQUIPMENT ROOM: %s in %s (%d parts)" % (item, cover, n))

    def trunk(x, y, z, w, d, h, yaw=0, cover="black", name="trunk"):
        """A road case: panels between metal edges, ball corners, two butterfly latches and a sprung handle."""
        claim(name, x, y, w, d, yaw, z, z + h)
        with group("eq_" + name, (x, y, z), (0, 0, radians(yaw))):
            m = covering[cover]
            box((w - 0.012, d - 0.012, h - 0.012), (0, 0, h / 2), m=m, name="trunk_body")
            lid = h * 0.72
            for zz in (0.011, lid, h - 0.011):
                for sy in (-1, 1):
                    box((w, 0.005, 0.022), (0, sy * (d / 2 - 0.0025), zz), m=edge, bev=0.001)
                for sx in (-1, 1):
                    box((0.005, d, 0.022), (sx * (w / 2 - 0.0025), 0, zz), m=edge, bev=0.001)
            for sx in (-1, 1):
                for sy in (-1, 1):
                    box((0.022, 0.005, h), (sx * (w / 2 - 0.011), sy * (d / 2 - 0.0025), h / 2), m=edge, bev=0.001)
                    for zz in (0.018, h - 0.018):
                        sphere(0.021, (sx * (w / 2 - 0.010), sy * (d / 2 - 0.010), zz), edge)
            for sx in (-1, 1):
                box((0.085, 0.006, 0.105), (sx * w * 0.27, -d / 2 - 0.001, lid), m=edge, bev=0.002)
                box((0.065, 0.008, 0.085), (sx * w * 0.27, -d / 2 - 0.001, lid), m=metal, bev=0.002)
                cyl(0.016, 0.006, (sx * w * 0.27, -d / 2 - 0.007, lid), (radians(90), 0, 0), edge, seg=24)
            box((0.16, 0.006, 0.08), (0, -d / 2 - 0.001, h * 0.36), m=metal, bev=0.002)
            tube((-0.05, -d / 2 - 0.012, h * 0.36), (0.05, -d / 2 - 0.012, h * 0.36), 0.007, rubber)

    amp("plain_basscab", "blue", -3.44, 7.16, 0.0, 4, 0.66, 0.46, 0.75)
    amp("plain_combo", "tweed", -3.44, 7.16, 0.752, 2, 0.60, 0.30, 0.52)
    amp("plain_basscab", "brown", -2.70, 7.18, 0.0, -2, 0.64, 0.42, 0.75)
    trunk(-3.30, 6.36, 0.0, 0.86, 0.52, 0.46, 5, "black", "trunk_a")
    trunk(-3.36, 6.38, 0.485, 0.62, 0.42, 0.34, -4, "grey", "trunk_b")
    amp("plain_combo", "blue", -2.46, 6.42, 0.0, -8, 0.60, 0.32, 0.52)

    # ---------------------------------------------------------------- the shelves at the right
    sx0, sx1, sy0, sy1 = 2.22, 3.86, 7.02, 7.50
    claim("shelves", (sx0 + sx1) / 2, (sy0 + sy1) / 2, sx1 - sx0, sy1 - sy0, 0, 0.0, 2.6)
    levels = [0.14, 0.72, 1.22, 1.66, 2.14]
    for x in (sx0 + 0.02, (sx0 + sx1) / 2, sx1 - 0.02):
        for y in (sy0 + 0.02, sy1 - 0.02):
            box((0.035, 0.035, 2.45), (x, y, 1.225), m=metal, bev=0.002, name="upright")
    for z in levels:
        box((sx1 - sx0, sy1 - sy0, 0.028), ((sx0 + sx1) / 2, (sy0 + sy1) / 2, z - 0.014), m=oak, bev=0.003, name="shelf")
        for y in (sy0 + 0.003, sy1 - 0.003):
            box((sx1 - sx0, 0.02, 0.05), ((sx0 + sx1) / 2, y, z - 0.045), m=metal, bev=0.002, name="shelf_beam")
    shelf = []                                                         # (x0, x1, z) taken on the shelves

    def on_shelf(x, w, z, what):
        assert sx0 + 0.03 < x - w / 2 and x + w / 2 < sx1 - 0.03, what
        for a, b, zz in shelf:
            assert zz != z or x + w / 2 <= a + 1e-6 or b <= x - w / 2 + 1e-6, "%s stands in its neighbour" % what
        shelf.append((x - w / 2, x + w / 2, z))

    head, hoop = RS["mat_head"](), chrome
    shells = [pbr("eq_shell_red", (0.16, 0.012, 0.012), rough=0.2, clearcoat=0.8), pbr("eq_shell_amber", (0.34, 0.15, 0.04), rough=0.25, clearcoat=0.8),
              pbr("eq_shell_black", (0.012, 0.012, 0.014), rough=0.2, clearcoat=0.8), pbr("eq_shell_cream", (0.55, 0.48, 0.36), rough=0.3, clearcoat=0.6),
              pbr("eq_shell_steel", (0.6, 0.6, 0.62), rough=0.22, metallic=1.0), pbr("eq_shell_green", (0.02, 0.07, 0.05), rough=0.2, clearcoat=0.8)]

    def drum(x, y, z, r, h, shell, lugs=8, upright=True, yaw=0.0):
        """A loose drum: a shell, two hoops, heads, lugs and their rods. upright=False: lying on its side, head to the room."""
        rot = (0, 0, yaw) if upright else (radians(90), 0, yaw)
        with group("eq_drum", (x, y, z + (h / 2 if upright else r + 0.006)), rot):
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

    def drum_case(x, y, z, r, h, cover, name, shelf_=False):
        """A round case: a body and a deeper lid, a webbing strap over the top with a buckle, a handle."""
        if not shelf_:
            claim(name, x, y, 2 * r + 0.02, 2 * r + 0.02, 0, z, z + h)
        m = covering[cover]
        with group("eq_" + name, (x, y, z), (0, 0, radians(rnd.uniform(-25, 25)))):
            cyl(r - 0.006, h * 0.62, (0, 0, h * 0.31), m=m, seg=72, bev=0.004)
            cyl(r, h * 0.42, (0, 0, h * 0.79), m=m, seg=72, bev=0.008)
            torus(r + 0.001, 0.004, (0, 0, h * 0.585), m=m, seg=72, rseg=8)
            web = pbr("eq_web", (0.035, 0.033, 0.03), rough=0.9)
            box((0.038, 2 * r + 0.012, 0.004), (0, 0, h + 0.002), m=web, bev=0.001)
            for sy in (-1, 1):
                box((0.038, 0.004, h * 0.94), (0, sy * (r + 0.004), h * 0.53), m=web, bev=0.001)
            box((0.052, 0.008, 0.04), (0, -r - 0.007, h * 0.5), m=steel, bev=0.003)
            torus(0.045, 0.008, (0, 0, h + 0.006), (radians(90), 0, 0), m=covering["black"], seg=32, rseg=8)

    z = levels[0]
    for x, r, h, c in ((2.50, 0.185, 0.36, "black"), (2.885, 0.165, 0.30, "brown"), (3.25, 0.17, 0.40, "grey"), (3.62, 0.17, 0.33, "black")):
        on_shelf(x, 2 * r, z, "drum case")
        drum_case(x, 7.26, z, r, h, c, "drum_case", True)
    z = levels[1]
    for x, r, h, s in ((2.46, 0.178, 0.14, 4), (2.86, 0.178, 0.165, 0), (3.28, 0.155, 0.24, 1), (3.64, 0.14, 0.22, 3)):
        on_shelf(x, 2 * r + 0.02, z, "drum")
        drum(x, 7.26, z, r, h, shells[s], 10 if r > 0.17 else 6, yaw=rnd.uniform(0, 1))
    drum(2.46, 7.26, z + 0.148, 0.178, 0.13, shells[2], 10, yaw=0.3)      # one snare on another

    grid = pbr("eq_mic_grille", (0.42, 0.42, 0.43), rough=0.45, metallic=1.0)
    bump_ = grid.node_tree.nodes.new("ShaderNodeBump")
    ch = grid.node_tree.nodes.new("ShaderNodeTexChecker")
    ch.inputs["Scale"].default_value = 420
    bump_.inputs["Strength"].default_value, bump_.inputs["Distance"].default_value = 0.6, 0.0006
    grid.node_tree.links.new(ch.outputs["Fac"], bump_.inputs["Height"])
    grid.node_tree.links.new(bump_.outputs["Normal"], grid.node_tree.nodes["Principled BSDF"].inputs["Normal"])
    body = pbr("eq_mic_body", (0.03, 0.03, 0.032), rough=0.4, metallic=0.6)
    silver = pbr("eq_mic_silver", (0.5, 0.5, 0.5), rough=0.35, metallic=1.0)

    def hand_mic(x, y, z):
        """Standing in a foam block, grille up."""
        with group("eq_mic", (x, y, z), (0, 0, rnd.uniform(0, 6))):
            cyl(0.011, 0.11, (0, 0, 0.06), m=body, r2=0.017, seg=28)
            cyl(0.0185, 0.03, (0, 0, 0.128), m=body, r2=0.021, seg=28)
            torus(0.0235, 0.0022, (0, 0, 0.147), m=silver, seg=32, rseg=8)
            sphere(0.0255, (0, 0, 0.157), grid, (1, 1, 1.05))

    def studio_mic(x, y, z, big):
        with group("eq_mic", (x, y, z), (0, 0, rnd.uniform(-0.5, 0.5))):
            r, h = (0.026, 0.10) if big else (0.010, 0.10)
            cyl(r, h, (0, 0, h / 2 + 0.004), m=silver if big else body, seg=36, bev=0.002)
            cyl(r * 0.96, h * (0.62 if big else 0.2), (0, 0, h * (1.33 if big else 1.12)), m=grid, seg=36, bev=0.004)
            torus(r * 0.98, 0.0016, (0, 0, h + 0.005), m=silver, seg=36, rseg=8)

    z = levels[2]
    for x, w, kind in ((2.62, 0.62, "hand"), (3.36, 0.66, "studio")):
        on_shelf(x, w, z, "microphones")
        box((w, 0.26, 0.035), (x, 7.22, z + 0.0175), m=foam, bev=0.006, name="mic_tray")
        if kind == "hand":
            for j in range(2):
                for i in range(6):
                    hand_mic(x + (i - 2.5) * 0.095 + (0.02 if j else 0), 7.17 + j * 0.11, z + 0.020)
        else:
            for i in range(5):
                studio_mic(x - 0.25 + i * 0.12, 7.25, z + 0.033, True)
            for i in range(5):
                studio_mic(x - 0.21 + i * 0.11, 7.15, z + 0.033, False)
    z = levels[3]
    for x, w, h, c in ((2.50, 0.42, 0.14, "tweed"), (2.97, 0.38, 0.11, "grey")):       # small cases for them
        on_shelf(x, w, z, "small case")
        small_case(RS, covering[c], edge, x, 7.24, z, w, 0.30, h)
    small_case(RS, covering["black"], edge, 2.50, 7.25, z + 0.145, 0.36, 0.26, 0.12)
    on_shelf(3.50, 0.50, z, "cables")
    for i, (dx, r) in enumerate(((-0.12, 0.105), (0.12, 0.10))):                   # coils lying flat, two deep
        for j in range(2):
            coil(RS, rubber, (3.50 + dx, 7.24, z + 0.016 + j * 0.034), r, rnd, flat=True)
    z = levels[4]
    on_shelf(2.62, 0.66, z, "case on top")
    small_case(RS, covering["brown"], brass, 2.62, 7.25, z, 0.64, 0.36, 0.19)
    on_shelf(3.40, 0.74, z, "case on top")
    small_case(RS, covering["black"], edge, 3.40, 7.25, z, 0.72, 0.38, 0.16)

    # in front of the shelves: a bass drum on its side, drum cases stacked, a trunk
    bx, by = 2.62, 6.48
    claim("bass drum", bx, by, 0.62, 0.50)
    drum(bx, by, 0.0, 0.28, 0.42, shells[5], 10, upright=False, yaw=radians(12))
    for s in (-1, 1):                                                  # two chocks keep it from rolling
        a = radians(12)
        x, y = bx + s * 0.115 * cos(a), by + s * 0.115 * sin(a)
        box((0.06, 0.30, 0.028), (x + s * 0.045 * cos(a), y, 0.014), (0, 0, a), m=foam, bev=0.006, name="chock")
    drum_case(3.36, 6.50, 0.0, 0.265, 0.44, "black", "drum_case_a")
    drum_case(3.36, 6.50, 0.455, 0.215, 0.38, "grey", "drum_case_b")
    drum_case(3.37, 6.49, 0.85, 0.185, 0.22, "brown", "drum_case_c")

    # congas in front of the racks: kinds no player here has
    def conga(x, y, r, h, shell):
        claim("conga", x, y, 2 * r + 0.03, 2 * r + 0.03)
        with group("eq_conga", (x, y, 0), (0, 0, rnd.uniform(0, 6))):
            cyl(r * 0.80, h * 0.55, (0, 0, h * 0.275 + 0.004), m=shell, r2=r * 1.06, seg=64)
            cyl(r * 1.06, h * 0.42, (0, 0, h * 0.76 + 0.004), m=shell, r2=r * 0.95, seg=64)
            torus(r * 0.81, 0.006, (0, 0, 0.010), m=rubber, seg=64, rseg=8)
            for zz in (0.36, 0.60):
                cyl(r * (1.0 if zz < 0.5 else 1.065), 0.018, (0, 0, h * zz), m=hoop, seg=64, cap=False)
            cyl(r * 0.95, 0.012, (0, 0, h - 0.008), m=pbr("eq_hide", (0.42, 0.32, 0.20), rough=0.6), seg=64, bev=0.004)
            torus(r * 0.975, 0.005, (0, 0, h - 0.030), m=hoop, seg=64, rseg=8)

    conga(-1.72, 6.20, 0.150, 0.74, shells[0])
    conga(1.86, 6.16, 0.160, 0.74, shells[1])
    conga(1.50, 6.24, 0.140, 0.70, shells[5])

    # a guitar case on end between the amps and the racks, leaning on the wall
    guitar_case(RS, covering["tweed"], brass, -2.073, wall - 0.21, rnd, claim, 0)

    for o in bpy.data.objects:                                       # no mirror image of the big soft light in lacquer and chrome
        if o.name.startswith("cloudfill") or (o.name.startswith("track") and (o.type == "LIGHT" or "_lens" in o.name)):    # (version 2: every place has a headstock under a track: lacquer turned to the ceiling mirrors the spots)
            o.visible_glossy = False
    print("EQUIPMENT ROOM: %d pieces on the floor and the wall, %d on the shelves, none in another" % (len(taken), len(shelf)), flush=True)
    import lookdev
    lookdev.strip_logos()


def small_case(RS, cover, edge, x, y, z, w, d, h):
    """A small flat case: two shells, a seam, two latches and a handle toward the room."""
    box, tube, group = RS["box"], RS["tube"], RS["group"]
    with group("eq_small_case", (x, y, z)):
        box((w, d, h * 0.5 - 0.001), (0, 0, h * 0.25), m=cover, bev=0.010)
        box((w, d, h * 0.5 - 0.001), (0, 0, h * 0.75), m=cover, bev=0.010)
        for sx in (-1, 1):
            box((0.034, 0.007, 0.034), (sx * w * 0.32, -d / 2 - 0.002, h * 0.5), m=edge, bev=0.002)
        tube((-0.055, -d / 2 - 0.022, h * 0.46), (0.055, -d / 2 - 0.022, h * 0.46), 0.008, RS["mat_leather"]())
        for sx in (-1, 1):
            tube((sx * 0.055, -d / 2, h * 0.46), (sx * 0.055, -d / 2 - 0.022, h * 0.46), 0.005, edge)


def coil(RS, rubber, loc, r, rnd, flat=True):
    """A cable wound up and tied: both its ends tucked under the tie, so nothing hangs loose."""
    torus, box, group = RS["torus"], RS["box"], RS["group"]
    with group("eq_coil", loc, (0, 0, rnd.uniform(0, 6)) if flat else (radians(90), 0, rnd.uniform(-0.1, 0.1))):
        for k in range(5):
            torus(r - 0.004 * (k % 3), 0.0034, (rnd.uniform(-0.004, 0.004), rnd.uniform(-0.004, 0.004), -0.010 + k * 0.0062), m=rubber, seg=64, rseg=8)
        box((0.030, 0.018, 0.036), (r - 0.004, 0, 0.002), m=RS["pbr"]("eq_tie", (0.05, 0.05, 0.05), rough=0.9), bev=0.004)


def guitar_case(RS, cover, brass, x, y, rnd, claim, i):
    """A hard guitar case standing on its broad end, leaning back on the wall: two shells of the outline of a case, a
    piping between them, latches and a handle down one side."""
    import bmesh
    W, H, D, lean = 0.385, 1.12, 0.13, radians(-6)
    claim("guitar case %d" % i, x, y + 0.04, W, 0.28, 0, 0, 1.15)
    out = []
    for k in range(33):                                              # half the outline, from the bottom's middle to the top's
        t = k / 32
        z = H * t
        if t < 0.36:
            w = W / 2 * min(1.0, (max(0.0, 1 - ((0.10 - min(t, 0.10)) / 0.10) ** 2.4)) ** 0.5 * 0.35 + 0.65)
        else:
            u = min(1.0, (t - 0.36) / 0.22)
            w = W / 2 + (0.092 - W / 2) * (u * u * (3 - 2 * u))
        out.append((w, z))
    ring = [(w, z) for w, z in out] + [(-w, z) for w, z in reversed(out)]

    def shell(y0, y1, inset=0.0):
        bm = bmesh.new()
        a = [bm.verts.new((px * (1 - inset), y0, pz)) for px, pz in ring]
        b = [bm.verts.new((px * (1 - inset), y1, pz)) for px, pz in ring]
        n = len(ring)
        bm.faces.new(a)
        bm.faces.new(b[::-1])
        for k in range(n):
            bm.faces.new((a[k], b[k], b[(k + 1) % n], a[(k + 1) % n]))
        bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
        o = RS["place"](RS["mesh_obj"]("eq_case_shell", bm), (0, 0, 0), (0, 0, 0), cover)
        o = o or bpy.data.objects[[q.name for q in bpy.data.objects if q.name.startswith("eq_case_shell")][-1]]
        mod = o.modifiers.new("bevel", "BEVEL")
        mod.width, mod.segments, mod.limit_method, mod.angle_limit = 0.012, 3, "ANGLE", radians(50)

    with RS["group"]("eq_guitar_case", (x, y, 0.0), (lean, 0, 0)):
        shell(-D / 2, -0.002)
        shell(0.002, D / 2)
        for z in (0.16, 0.42, 0.80):
            w = min(out, key=lambda q: abs(q[1] - z))[0]
            RS["box"]((0.006, 0.030, 0.034), (w + 0.001, 0, z), m=brass, bev=0.002)
        RS["tube"]((out[18][0] + 0.02, 0, 0.52), (out[21][0] + 0.02, 0, 0.64), 0.009, RS["mat_leather"]())

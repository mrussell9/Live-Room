"""Amps at a higher standard (Stage look test, 2026-12-09): every plugin's amp rebuilt from art/render.py's.

    import amps; amps.install(RS, tex_dir)

RS is the namespace art/render.py was run in (its helpers and builders); install() replaces, in RS, the amp builders
(tone_king, nolly_head, nolly_cab through cabinet, darkglass_cab through cabinet) and the parts they share
(coverings, grille cloth, knobs), so every caller of RS gets the new amps. tex_dir holds the Poly Haven CC0 maps
listed in art/stage/lookdev_sources.json (leather grain for tolex, hessian weave for grille cloth).

What changes against render.py:
- tolex: a scanned leather grain (normal and roughness) under the colour, darker crevices, lighter scuffed edges;
- grille cloth: a scanned weave (colour, normal and height), set behind thin piping;
- chrome corner protectors with their screws; screws at handle caps and panel corners; rubber feet;
- knobs with a skirt, a ribbed body and a pointer line; jewel pilot lights with a faceted lens in a chrome bezel;
- cabinets get recessed side handles;
- slight wear everywhere (scuffed edges, a little grime).
No logos or brand names anywhere: name plates stay blank. Proportions and layouts follow each plugin's own pictures
of its amp, used only as reference (nothing traced or used as a texture).
Imports bpy: a build tool in art/, never part of the app.
"""
import bpy, bmesh, math, os
from math import radians
from mathutils import Vector


def install(RS, tex):
    box, cyl, tube, sphere, torus, group, pbr = (RS[k] for k in ("box", "cyl", "tube", "sphere", "torus", "group", "pbr"))
    nodes_of, coords, noise, ramp, cable = (RS[k] for k in ("nodes_of", "coords", "noise", "ramp", "cable"))
    mat_rubber, mat_leather, mat_black_plastic, mat_white_plastic = (RS[k] for k in ("mat_rubber", "mat_leather", "mat_black_plastic", "mat_white_plastic"))
    mat_perforated, valve, place, mesh_obj = (RS[k] for k in ("mat_perforated", "valve", "place", "mesh_obj"))
    own_cable = lambda: RS.get("AMP_OWN_CABLE", True)      # off when a pedalboard's lead runs to the input instead
    images = {}

    def image(name, colour):
        path = os.path.join(tex, name)
        if path not in images:
            im = bpy.data.images.load(path)
            if not colour:
                im.colorspace_settings.name = "Non-Color"
            images[path] = im
        return images[path]

    def tex_node(nt, name, vec, colour=True):
        n = nt.nodes.new("ShaderNodeTexImage")
        n.image = image(name, colour)
        n.projection, n.projection_blend = "BOX", 0.3
        nt.links.new(vec, n.inputs["Vector"])
        return n

    def maprange(nt, sock, a, b, lo=0.0, hi=1.0):
        n = nt.nodes.new("ShaderNodeMapRange")
        n.inputs["From Min"].default_value, n.inputs["From Max"].default_value = lo, hi
        n.inputs["To Min"].default_value, n.inputs["To Max"].default_value = a, b
        nt.links.new(sock, n.inputs["Value"])
        return n.outputs["Result"]

    def mix(nt, kind, fac, a, b):
        n = nt.nodes.new("ShaderNodeMixRGB")
        n.blend_type = kind
        if isinstance(fac, float):
            n.inputs["Fac"].default_value = fac
        else:
            nt.links.new(fac, n.inputs["Fac"])
        for i, s in ((1, a), (2, b)):
            if isinstance(s, tuple):
                n.inputs[i].default_value = (*s, 1)
            else:
                nt.links.new(s, n.inputs[i])
        return n.outputs["Color"]

    def worn(nt, colour_sock, edge=0.2, grime=0.2):
        """Scuffed, lighter edges (where the mesh is convex) and a little grime in the hollows."""
        geo = nt.nodes.new("ShaderNodeNewGeometry")
        bev = nt.nodes.new("ShaderNodeBevel")                 # rounded-edge normal: where it leaves the true normal is an edge
        bev.samples, bev.inputs["Radius"].default_value = 4, 0.006
        dot = nt.nodes.new("ShaderNodeVectorMath")
        dot.operation = "DOT_PRODUCT"
        nt.links.new(bev.outputs["Normal"], dot.inputs[0])
        nt.links.new(geo.outputs["Normal"], dot.inputs[1])
        vec = coords(nt)
        scuff = nt.nodes.new("ShaderNodeMath")
        scuff.operation = "MULTIPLY"
        nt.links.new(maprange(nt, dot.outputs["Value"], 1.0, 0.0, 0.9, 1.0), scuff.inputs[0])
        nt.links.new(maprange(nt, noise(nt, vec, 60, 6).outputs["Fac"], 0.0, 1.0, 0.45, 0.62), scuff.inputs[1])
        edge_amount = nt.nodes.new("ShaderNodeMath")
        edge_amount.operation = "MULTIPLY"
        edge_amount.inputs[1].default_value = edge
        nt.links.new(scuff.outputs[0], edge_amount.inputs[0])
        c = mix(nt, "MIX", edge_amount.outputs[0], colour_sock, (0.2, 0.19, 0.18))
        ao = nt.nodes.new("ShaderNodeAmbientOcclusion")
        ao.inputs["Distance"].default_value = 0.03
        g = maprange(nt, ao.outputs["AO"], 1.0 - grime, 1.0)
        return mix(nt, "MULTIPLY", 1.0, c, g), scuff.outputs[0]

    # ------------------------------------------------------------------ materials
    def mat_covering(name, colour, grain=900, depth=0.35):
        """Tolex: the colour over a scanned leather grain, worn at the edges."""
        if name in bpy.data.materials:
            return bpy.data.materials[name]
        dark = max(colour) < 0.1
        m = pbr(name, colour, rough=0.45, spec=0.5, clearcoat=0.25 if dark else 0.1, cc_rough=0.35)   # vinyl: a soft sheen
        nt, b, new, link = nodes_of(m)
        scale = 1.0 / 0.11 * (grain / 800.0) ** 0.5           # the scan is 0.5 m across; tolex grain is finer
        vec = coords(nt, scale=(scale, scale, scale))
        dif = tex_node(nt, "fabric_leather_02_diff_2k.jpg", vec)
        bw = new("ShaderNodeRGBToBW")
        link(dif.outputs["Color"], bw.inputs["Color"])
        base = mix(nt, "MULTIPLY", 1.0, colour, maprange(nt, bw.outputs["Val"], 0.93, 1.05, 0.05, 0.35))
        col, scuff = worn(nt, base, edge=0.08 if dark else 0.2)
        link(col, b.inputs["Base Color"])
        rough = tex_node(nt, "fabric_leather_02_rough_2k.jpg", vec, False)
        r = maprange(nt, rough.outputs["Color"], 0.3, 0.55)
        link(r, b.inputs["Roughness"])
        nm = new("ShaderNodeNormalMap")
        nm.inputs["Strength"].default_value = 0.8 + depth
        link(tex_node(nt, "fabric_leather_02_nor_gl_2k.jpg", vec, False).outputs["Color"], nm.inputs["Color"])
        link(nm.outputs["Normal"], b.inputs["Normal"])
        return m

    def mat_tolex():
        return mat_covering("tolex", (0.008, 0.008, 0.009), 900, 0.35)

    def mat_croc():
        """The Nolly clean amp's grey-brown covering: a fine, low-contrast pebbled tolex, not stone."""
        if "nolly_pebble" in bpy.data.materials:
            return bpy.data.materials["nolly_pebble"]
        m = mat_covering("nolly_pebble", (0.05, 0.043, 0.038), 1400, 0.3)
        nt, b, new, link = nodes_of(m)
        v = new("ShaderNodeTexVoronoi")
        v.feature = "DISTANCE_TO_EDGE"
        v.inputs["Scale"].default_value = 260
        link(coords(nt), v.inputs["Vector"])
        bump = new("ShaderNodeBump")
        bump.inputs["Strength"].default_value, bump.inputs["Distance"].default_value = 0.35, 0.0004
        link(maprange(nt, v.outputs["Distance"], 0.0, 1.0, 0.0, 0.08), bump.inputs["Height"])
        nm = [n for n in nt.nodes if n.type == "NORMAL_MAP"][0]
        link(nm.outputs["Normal"], bump.inputs["Normal"])
        link(bump.outputs["Normal"], b.inputs["Normal"])
        return m

    def mat_grille(name, dark, light, scale=420):
        """Grille cloth: a scanned open weave (colour, normal, height), in the cloth's two thread colours; a
        coarse stripe where the original cloth is striped (scale under 200)."""
        if name in bpy.data.materials:
            return bpy.data.materials[name]
        m = pbr(name, dark, rough=0.88, spec=0.15, sheen=0.6)
        nt, b, new, link = nodes_of(m)
        s = 1.0 / 0.27 * (2.2 if scale >= 200 else 1.3)      # threads finer than the sacking the scan shows
        vec = coords(nt, scale=(s, s, s))
        dif = tex_node(nt, "hessian_230_diff_2k.jpg", vec)
        bw = new("ShaderNodeRGBToBW")
        link(dif.outputs["Color"], bw.inputs["Color"])
        weave = maprange(nt, bw.outputs["Val"], 0.0, 1.0, 0.12, 0.55)
        if scale < 200:          # striped cloth: wide bands of the light thread
            w = new("ShaderNodeTexWave")
            w.wave_type, w.bands_direction, w.wave_profile = "BANDS", "Z", "SIN"
            w.inputs["Scale"].default_value = scale / 3.0
            link(coords(nt, rot=(0, radians(35), 0)), w.inputs["Vector"])
            both = new("ShaderNodeMath")
            both.operation = "MULTIPLY"
            link(weave, both.inputs[0])
            link(maprange(nt, w.outputs["Fac"], 0.35, 1.6), both.inputs[1])
            weave = both.outputs[0]
        col = mix(nt, "MIX", weave, dark, light)
        col, _ = worn(nt, col, edge=0.1, grime=0.35)
        link(col, b.inputs["Base Color"])
        nm = new("ShaderNodeNormalMap")
        nm.inputs["Strength"].default_value = 1.2
        link(tex_node(nt, "hessian_230_nor_gl_2k.jpg", vec, False).outputs["Color"], nm.inputs["Color"])
        bump = new("ShaderNodeBump")
        bump.inputs["Strength"].default_value = 0.6
        bump.inputs["Distance"].default_value = 0.0008
        link(bw.outputs["Val"], bump.inputs["Height"])
        link(nm.outputs["Normal"], bump.inputs["Normal"])
        link(bump.outputs["Normal"], b.inputs["Normal"])
        link(tex_node(nt, "hessian_230_rough_2k.jpg", vec, False).outputs["Color"], b.inputs["Roughness"])
        return m

    def mat_chrome():
        if "amp_chrome" in bpy.data.materials:
            return bpy.data.materials["amp_chrome"]
        m = pbr("amp_chrome", (0.8, 0.8, 0.82), rough=0.12, metallic=1.0)
        nt, b, new, link = nodes_of(m)
        link(maprange(nt, noise(nt, coords(nt), 120, 4).outputs["Fac"], 0.06, 0.28, 0.4, 0.7), b.inputs["Roughness"])
        return m

    def mat_brushed(name, colour, rough=0.3):
        if name in bpy.data.materials:
            return bpy.data.materials[name]
        m = pbr(name, colour, rough=rough, metallic=1.0, aniso=0.6)
        nt, b, new, link = nodes_of(m)
        n = noise(nt, coords(nt, scale=(1, 400, 400)), 2, 4)
        link(maprange(nt, n.outputs["Fac"], rough * 0.8, rough * 1.25), b.inputs["Roughness"])
        return m

    def mat_black_metal():
        return pbr("amp_black_metal", (0.015, 0.015, 0.017), rough=0.35, metallic=0.85)

    # ------------------------------------------------------------------ parts
    def screw(loc, rot=(radians(90), 0, 0), r=0.0042, m=None):
        """A pan-head screw with its slot, lying on a face whose outward normal is the rotated +Z."""
        with group("screw", loc, rot):
            cyl(r, 0.0024, (0, 0, 0.0012), m=m or mat_chrome(), seg=16, bev=r * 0.45)
            box((r * 1.5, r * 0.28, 0.001), (0, 0, 0.0024), (0, 0, radians(hash(loc) % 180)), m=pbr("screw_slot", (0.01, 0.01, 0.01), rough=0.6))

    FRONT = (radians(90), 0, 0)          # +Z of the screw toward -Y (the amp's front)

    def corner(x, y, z, sx, sy, sz, m=None):
        """A chrome corner protector: a rounded cap over the corner, with a screw on each of its three faces."""
        m = m or mat_chrome()
        a = 0.04
        box((a, a, a), (x - sx * a / 2 + sx * 0.003, y - sy * a / 2 + sy * 0.003, z - sz * a / 2 + sz * 0.003), m=m, bev=0.007)
        o = 0.014
        screw((x + sx * 0.0045, y - sy * o, z - sz * o), (0, sx * radians(90), 0), m=m)
        screw((x - sx * o, y + sy * 0.0045, z - sz * o), (-sy * radians(90), 0, 0), m=m)
        screw((x - sx * o, y - sy * o, z + sz * 0.0045), (0, 0, 0) if sz > 0 else (radians(180), 0, 0), m=m)

    def foot(x, y, z):
        cyl(0.021, 0.018, (x, y, z - 0.009), m=mat_rubber(), seg=32, bev=0.004)
        cyl(0.012, 0.004, (x, y, z - 0.0005), m=mat_chrome(), seg=16)

    def strap_handle(w, x0, z, strap=None):
        """A leather strap handle between two chrome dog-bone caps, each held by two screws."""
        strap = strap or mat_leather()
        cable([(-w / 2, 0, z + 0.008), (-w / 4, 0, z + 0.03), (w / 4, 0, z + 0.03), (w / 2, 0, z + 0.008)], 0.009, strap, name="strap")
        for sx in (-1, 1):
            box((0.05, 0.036, 0.012), (sx * x0, 0, z + 0.006), m=mat_chrome(), bev=0.005, name="handle_cap")
            for dx in (-0.014, 0.014):
                screw((sx * x0 + dx, 0, z + 0.012), (0, 0, 0))

    def recessed_handle(x, sx, z, d):
        """A cab's side handle: a black plastic dish let into the side, a bar across it."""
        cup = pbr("handle_dish", (0.012, 0.012, 0.013), rough=0.45)
        box((0.012, 0.11, 0.24), (x + sx * 0.003, 0, z), m=cup, bev=0.008)
        box((0.008, 0.05, 0.16), (x + sx * 0.009, 0, z), m=pbr("handle_hollow", (0.002, 0.002, 0.002), rough=0.8))
        tube((x + sx * 0.012, 0, z - 0.07), (x + sx * 0.012, 0, z + 0.07), 0.009, cup, seg=12)
        for dz in (-0.1, 0.1):
            for dy in (-0.04, 0.04):
                screw((x + sx * 0.0095, dy, z + dz), (0, sx * radians(90), 0), r=0.0035, m=mat_black_metal())

    def pointer_knob(loc, colour):
        """A chicken-head knob: skirt, ribbed body, a tapered pointer with a white line, turned its own way."""
        x, y, z = loc
        turn = radians(-140 + (hash((round(x, 3), round(z, 3))) % 280))
        with group("knob", (x, y, z), (0, turn, 0)):
            cyl(0.0125, 0.004, (0, -0.002, 0), (radians(90), 0, 0), colour, seg=40, bev=0.001)
            cyl(0.0095, 0.012, (0, -0.010, 0), (radians(90), 0, 0), colour, r2=0.0085, seg=24, bev=0.0012)
            box((0.009, 0.012, 0.032), (0, -0.012, 0.006), m=colour, bev=0.0035)
            box((0.0016, 0.001, 0.02), (0, -0.0183, 0.011), m=pbr("knob_line", (0.85, 0.85, 0.82), rough=0.4))

    def round_knob(loc, colour):
        """A round knob: a knurled skirt (faceted), a smooth cap with a bright insert, a pointer line."""
        x, y, z = loc
        turn = radians(-140 + (hash((round(x, 3), round(z, 3))) % 280))
        with group("knob", (x, y, z), (0, turn, 0)):
            cyl(0.0135, 0.006, (0, -0.003, 0), (radians(90), 0, 0), colour, seg=36, bev=0.0008)
            cyl(0.0118, 0.012, (0, -0.012, 0), (radians(90), 0, 0), colour, r2=0.0108, seg=18, bev=0.0006)
            cyl(0.0075, 0.0015, (0, -0.0182, 0), (radians(90), 0, 0), mat_brushed("knob_insert", (0.75, 0.74, 0.72), 0.25), seg=32)
            box((0.0014, 0.001, 0.007), (0, -0.0186, 0.0075), m=pbr("knob_line", (0.85, 0.85, 0.82), rough=0.4))

    def jewel(loc, colour=(1.0, 0.25, 0.05), strength=6.0):
        """A jewel pilot light: a faceted glass lens glowing in a chrome bezel."""
        x, y, z = loc
        torus(0.012, 0.003, (x, y - 0.002, z), (radians(90), 0, 0), mat_chrome(), seg=32, rseg=8)
        cyl(0.012, 0.004, (x, y + 0.001, z), (radians(90), 0, 0), mat_chrome(), seg=32)
        bm = bmesh.new()
        bmesh.ops.create_icosphere(bm, subdivisions=1, radius=0.009)
        lens = place(mesh_obj("jewel", bm), (x, y - 0.004, z), (0, 0, 0),
                     pbr("jewel_%.2f_%.2f" % colour[:2], tuple(c * 0.6 for c in colour), rough=0.05, spec=0.8, emission=colour, strength=strength))
        lens.scale = (1, 0.6, 1)
        for p in lens.data.polygons:
            p.use_smooth = False

    def toggle(x, y, z):
        cyl(0.0065, 0.004, (x, y - 0.002, z), (radians(90), 0, 0), mat_chrome(), seg=6)        # the nut
        cyl(0.004, 0.003, (x, y - 0.005, z), (radians(90), 0, 0), mat_chrome(), seg=16)
        tube((x, y - 0.005, z), (x, y - 0.019, z + 0.006), 0.0019, mat_chrome(), seg=10)
        sphere(0.0026, (x, y - 0.019, z + 0.006), mat_chrome())

    def jack(x, y, z):
        cyl(0.009, 0.004, (x, y - 0.002, z), (radians(90), 0, 0), mat_chrome(), seg=6, name="amp_input")
        cyl(0.0065, 0.006, (x, y - 0.006, z), (radians(90), 0, 0), mat_chrome(), seg=20)

    # ------------------------------------------------------------------ cabinets
    def cabinet(w, h, d, grille, loc, piping=True, name="cab", shell=None, corners=None, speakers=0):
        """A speaker cabinet: tolex shell, the grille cloth on a baffle set back inside it, piping, chrome
        corners with screws, recessed side handles, rubber feet; speakers behind see-through grilles."""
        tol = shell or mat_tolex()
        t = 0.022
        with group(name, loc):
            box((w, d, t), (0, 0, h - t / 2), m=tol, bev=0.01)
            box((w, d, t), (0, 0, t / 2 + 0.02), m=tol, bev=0.01)
            for sx in (-1, 1):
                box((t, d, h - 0.02), (sx * (w - t) / 2, 0, h / 2 + 0.01), m=tol, bev=0.01)
            box((w - t, t, h - t), (0, d / 2 - t / 2, h / 2 + 0.01), m=tol)
            box((w - 2 * t, 0.012, h - 2 * t - 0.02), (0, -d / 2 + 0.03, h / 2 + 0.01), m=grille, name="grille")
            if piping:
                pm = pbr("piping", (0.72, 0.68, 0.56), rough=0.35, sheen=0.2)
                x0, z0, z1, y = (w - 2 * t) / 2 - 0.003, t + 0.023, h - t - 0.003, -d / 2 + 0.024
                for a, b in (((-x0, y, z0), (x0, y, z0)), ((-x0, y, z1), (x0, y, z1)), ((-x0, y, z0), (-x0, y, z1)), ((x0, y, z0), (x0, y, z1))):
                    tube(a, b, 0.0035, pm, seg=10)
            if speakers:
                dark = pbr("speaker_cone", (0.05, 0.05, 0.055), rough=0.65, sheen=0.3)
                box((w - 2 * t, 0.01, h - 2 * t - 0.02), (0, -d / 2 + 0.075, h / 2 + 0.01), m=pbr("baffle", (0.006, 0.006, 0.006), rough=0.9), name="baffle")
                radius = min((w - 2 * t) / speakers, h - 2 * t) * 0.44
                for i in range(speakers):
                    cx = (i - (speakers - 1) / 2) * (w - 2 * t) / speakers
                    cyl(radius, 0.03, (cx, -d / 2 + 0.058, h / 2 + 0.01), (radians(90), 0, 0), dark, r2=radius * 0.3, seg=64, name="cone")
                    torus(radius, 0.008, (cx, -d / 2 + 0.046, h / 2 + 0.01), (radians(90), 0, 0), pbr("surround", (0.1, 0.1, 0.1), rough=0.4), seg=64)
                    sphere(radius * 0.3, (cx, -d / 2 + 0.07, h / 2 + 0.01), pbr("dust_cap", (0.09, 0.09, 0.095), rough=0.35), (1, 0.35, 1))
                    for k in range(8):        # the frame's mounting screws
                        a = k * math.pi / 4
                        screw((cx + (radius + 0.012) * math.cos(a), -d / 2 + 0.069, h / 2 + 0.01 + (radius + 0.012) * math.sin(a)), FRONT, r=0.004, m=mat_black_metal())
            cm = corners
            if cm is not None:
                for sx in (-1, 1):
                    for sz, z in ((-1, 0.02), (1, h)) if not RS.get("CAB_UNDER") else ((-1, 0.02),):
                        for sy, y in ((-1, -d / 2), (1, d / 2)):
                            corner(sx * w / 2, y, z, sx, sy, sz, cm)
            if h > 0.4:
                for sx in (-1, 1):
                    recessed_handle(sx * w / 2, sx, h * 0.62, d)
            for sx in (-1, 1):
                for y in (-d / 2 + 0.06, d / 2 - 0.06):
                    foot(sx * (w / 2 - 0.07), y, 0.02)

    # ------------------------------------------------------------------ Archetype Nolly's heads
    NOLLY = RS["NOLLY"]

    def nolly_head(kind):
        spec = NOLLY[kind]
        w, h, d, t = spec["width"], spec["height"], 0.23, 0.018
        chrome, black = mat_chrome(), mat_black_metal()
        shell = {"clean": mat_croc(),
                 "crunch": mat_covering("cream_covering", (0.62, 0.58, 0.5), 700, 0.25),
                 "rhythm": mat_covering("black_covering", (0.014, 0.014, 0.015), 600, 0.5),
                 "lead": mat_brushed("black_chassis", (0.03, 0.03, 0.032), 0.4)}[kind]
        panel = {"clean": mat_brushed("panel_grey", (0.12, 0.12, 0.125), 0.35),
                 "crunch": mat_brushed("panel_dark", (0.03, 0.03, 0.032), 0.35),
                 "rhythm": pbr("panel_cream", (0.66, 0.62, 0.53), rough=0.45),
                 "lead": mat_brushed("panel_black", (0.025, 0.025, 0.027), 0.3)}[kind]
        corner_m = {"clean": black, "crunch": chrome, "rhythm": chrome, "lead": None}[kind]
        panel_h = h * (0.3 if kind != "lead" else 0.34)
        front = -d / 2

        with group("nolly_head_" + kind, (0, 0, 0.022)):
            soften = 0.01 if kind != "lead" else 0.003
            box((w, d, t), (0, 0, h - t / 2), m=shell, bev=soften)
            box((w, d, t), (0, 0, t / 2), m=shell, bev=soften)
            for sx in (-1, 1):
                box((t, d, h), (sx * (w - t) / 2, 0, h / 2), m=shell, bev=soften)
            box((w - t, t, h - t), (0, d / 2 - t / 2, h / 2), m=shell)

            box((w - 2 * t, 0.012, panel_h), (0, front + 0.024, t + panel_h / 2), m=panel, bev=0.001, name="panel")
            knob_z, y = t + panel_h * 0.46, front + 0.018
            for sx in (-1, 1):                       # the panel's four screws
                for zz in (t + 0.008, t + panel_h - 0.008):
                    screw((sx * (w / 2 - t - 0.01), y, zz), FRONT, r=0.0032)
            count = spec["knobs"]
            x0, x1 = -w * 0.27, w * 0.26
            for i in range(count):
                x = x0 + (x1 - x0) * i / (count - 1)
                if kind == "lead":
                    round_knob((x, y, knob_z), pbr("knob_black_metal", (0.03, 0.03, 0.032), rough=0.3, metallic=0.9))
                else:
                    pointer_knob((x, y, knob_z), mat_white_plastic() if kind == "clean" else mat_black_plastic())
            if spec["toggle"]:
                toggle(x0 - 0.045, y, knob_z)
            jack_x = -w / 2 + t + 0.035
            jack(jack_x, y, knob_z)
            if own_cable():           # a lead hanging from the input, running away behind the stack
                cable([(jack_x, y - 0.012, knob_z), (jack_x - 0.03, y - 0.04, knob_z - 0.02), (-w / 2 - 0.05, y - 0.06, -0.25), (-w / 2 - 0.07, y - 0.05, -0.49), (-w / 2 - 0.08, 0.1, -0.505), (-w / 2 - 0.06, 0.4, -0.505)], 0.004, mat_rubber())
            jewel((w * 0.3, y, knob_z), (1.0, 0.12, 0.04), 5.0)
            box((0.022, 0.008, 0.032), (w * 0.37, y - 0.002, knob_z), m=mat_black_plastic(), bev=0.002, name="rocker")
            box((0.028, 0.006, 0.038), (w * 0.37, y + 0.001, knob_z), m=mat_black_plastic(), bev=0.002)

            upper_h, upper_z = h - 2 * t - panel_h, t + panel_h + (h - 2 * t - panel_h) / 2
            if kind == "clean":
                box((w - 2 * t, 0.012, upper_h), (0, front + 0.03, upper_z), m=shell, name="face")
            else:
                grille = {"crunch": lambda: mat_perforated("grille_white", (0.75, 0.74, 0.7), "triangles", 13, metallic=0.2, rough=0.5),
                          "rhythm": lambda: mat_perforated("grille_black", (0.02, 0.02, 0.021), "triangles", 13, metallic=0.6),
                          "lead": lambda: mat_perforated("mesh_black", (0.022, 0.022, 0.024), "dots", 32, metallic=0.8)}[kind]()
                box((w - 2 * t, 0.003, upper_h), (0, front + 0.02, upper_z), m=grille, name="grille")
                box((w - 2 * t, 0.004, upper_h), (0, d / 2 - t - 0.004, upper_z), m=pbr("chassis_back", (0.01, 0.01, 0.01), rough=0.9), name="liner")
                box((w - 2 * t, d - 2 * t - 0.03, 0.006), (0, 0.012, t + panel_h + 0.003), m=mat_brushed("chassis", (0.45, 0.45, 0.46), 0.35), name="chassis")
                base = t + panel_h + 0.006
                for i in range(4):
                    valve(((i - 1.5) * w * 0.13, -0.01, base), upper_h * 0.8, 0.02)
                for i in range(3):
                    valve(((i - 1) * w * 0.13 + (0.2 * w if kind != "lead" else 0), 0.045, base), upper_h * 0.5, 0.011)

            if kind == "lead":
                for sx in (-1, 1):
                    tube((sx * 0.12, 0, h), (sx * 0.12, 0, h + 0.05), 0.005, chrome, seg=12)
                    cyl(0.011, 0.004, (sx * 0.12, 0, h + 0.002), m=chrome, seg=20)
                tube((-0.12, 0, h + 0.05), (0.12, 0, h + 0.05), 0.005, chrome, seg=12)
            else:
                strap = {"clean": mat_leather(), "crunch": pbr("tan_leather", (0.3, 0.13, 0.06), rough=0.5, sheen=0.2), "rhythm": mat_leather()}[kind]
                strap_handle(0.24, 0.13, h, strap)

            if corner_m is not None:
                for sx in (-1, 1):
                    for sz, z in ((1, h),):           # the bottom ones would clash with the cab's
                        for sy, cy in ((-1, front), (1, d / 2)):
                            corner(sx * w / 2, cy, z, sx, sy, sz, corner_m)
            for sx in (-1, 1):
                for cy in (front + 0.05, d / 2 - 0.05):
                    foot(sx * (w / 2 - 0.09), cy, 0.0)

    def nolly_cab(kind):
        shell = {"clean": mat_croc(),
                 "crunch": mat_covering("cream_covering", (0.62, 0.58, 0.5), 700, 0.25),
                 "rhythm": mat_covering("black_covering", (0.014, 0.014, 0.015), 600, 0.5),
                 "lead": mat_covering("black_covering", (0.014, 0.014, 0.015), 600, 0.5)}[kind]
        if kind == "crunch":
            cabinet(0.74, 0.5, 0.34, mat_grille("grille_weave", (0.03, 0.03, 0.032), (0.3, 0.3, 0.31), scale=70), (0, 0, 0), piping=True,
                    shell=shell, corners=mat_chrome())
        elif kind == "rhythm":
            cabinet(0.74, 0.5, 0.34, mat_grille("grille_black_cloth", (0.004, 0.004, 0.005), (0.03, 0.03, 0.033)), (0, 0, 0), piping=False,
                    shell=shell, corners=mat_chrome())
        else:
            cabinet(0.74, 0.5, 0.34, mat_perforated("cab_mesh", (0.02, 0.02, 0.022), "dots", 24, metallic=0.8), (0, 0, 0), piping=False,
                    shell=shell, corners=mat_black_metal() if kind == "clean" else None, speakers=2)

    # ------------------------------------------------------------------ the Tone King-style combo
    TONE_KING = RS["TONE_KING"]

    def tone_king(colour):
        spec = TONE_KING[colour]
        w, h, d, t = 0.6, 0.5, 0.26, 0.02
        shell = mat_covering("tk_shell_" + colour, spec["shell"], 800, 0.3)
        frame = mat_covering("tk_frame", (0.5, 0.47, 0.39), 800, 0.3)
        panel = mat_brushed("tk_panel_" + colour, spec["panel"], 0.32)
        cloth = mat_grille("tk_cloth_" + colour, spec["cloth"][0], spec["cloth"][1], scale=150)
        cream = pbr("tk_knob", (0.72, 0.68, 0.52), rough=0.3, clearcoat=0.3)
        front = -d / 2
        panel_h, panel_z = 0.075, h - t - 0.012 - 0.0375

        with group("tone_king_" + colour, (0, 0, 0.02)):
            box((w, d, t), (0, 0, h - t / 2), m=shell, bev=0.014)
            box((w, d, t), (0, 0, t / 2), m=shell, bev=0.014)
            for sx in (-1, 1):
                box((t, d, h), (sx * (w - t) / 2, 0, h / 2), m=shell, bev=0.014)
            box((w - t, t, h - t), (0, d / 2 - t / 2, h / 2), m=shell)

            box((w - 2 * t - 0.012, 0.01, panel_h), (0, front + 0.02, panel_z), m=panel, bev=0.002, name="panel")
            y = front + 0.014
            for sx in (-1, 1):
                for zz in (panel_z - panel_h / 2 + 0.008, panel_z + panel_h / 2 - 0.008):
                    screw((sx * (w / 2 - t - 0.014), y, zz), FRONT, r=0.003)
            for x in (-0.2, -0.165, -0.13, -0.06, -0.025, 0.01, 0.06, 0.11, 0.145):
                pointer_knob((x, y, panel_z - 0.004), cream)
            toggle(-0.095, y, panel_z)
            jewel((0.245, y, panel_z), (1.0, 0.55, 0.12), 4.0)
            box((0.07, 0.002, 0.014), (0.195, y - 0.001, panel_z + 0.006), m=pbr("tk_plate", (0.75, 0.72, 0.62), rough=0.4), name="blank_plate")
            jack_x = -0.255
            jack(jack_x, y, panel_z)
            if own_cable():           # a lead hanging from the input and running away behind the combo
                cable([(jack_x, y - 0.012, panel_z), (jack_x, y - 0.045, panel_z - 0.06), (jack_x - 0.01, y - 0.055, 0.1), (jack_x - 0.04, y - 0.07, -0.016), (jack_x - 0.07, 0.0, -0.017), (jack_x - 0.05, d / 2 + 0.25, -0.017)], 0.004, mat_rubber())

            top, bottom, side = panel_z - panel_h / 2 - 0.004, t, 0.045
            fy = front + 0.016
            box((w - 2 * t, 0.014, 0.03), (0, fy, top - 0.015), m=frame, bev=0.005)
            box((w - 2 * t, 0.014, 0.035), (0, fy, bottom + 0.0175), m=frame, bev=0.005)
            for sx in (-1, 1):
                box((side, 0.014, top - bottom - 0.065), (sx * (w / 2 - t - side / 2), fy, (top - 0.03 + bottom + 0.035) / 2), m=frame, bev=0.005)
            gw, gh, gz = w - 2 * t - 2 * side + 0.01, top - bottom - 0.055, (top + bottom) / 2
            box((gw, 0.01, gh), (0, fy + 0.008, gz), m=cloth, name="grille")
            pm = pbr("tk_piping", (0.78, 0.7, 0.48), rough=0.3, metallic=0.4)     # gold piping round the cloth
            xg, zg0, zg1, yp = gw / 2 - 0.004, gz - gh / 2 + 0.004, gz + gh / 2 - 0.004, fy - 0.006
            for a, b in (((-xg, yp, zg0), (xg, yp, zg0)), ((-xg, yp, zg1), (xg, yp, zg1)), ((-xg, yp, zg0), (-xg, yp, zg1)), ((xg, yp, zg0), (xg, yp, zg1))):
                tube(a, b, 0.003, pm, seg=10)

            strap_handle(0.2, 0.115, h)
            for sx in (-1, 1):
                for cy in (front + 0.05, d / 2 - 0.05):
                    foot(sx * (w / 2 - 0.07), cy, 0.0)

    # the bass cabinets keep render.py's layout (speakers, medallion without a name) in the new cabinet, with brushed
    # steel corners; render.py's chrome and steel stay as they are for everything that is not an amp
    old_darkglass_cab = RS["darkglass_cab"]

    def darkglass_cab(kind):
        saved = RS["mat_steel"]
        RS["mat_steel"] = lambda: mat_brushed("amp_steel", (0.55, 0.55, 0.57), 0.3)
        old_cabinet = RS["cabinet"]
        calls = []

        def stacked(*a, **k):          # the 2x10 pair: the lower cab's top corners would clash with the upper's
            RS["CAB_UNDER"] = kind == "2x10" and not calls
            calls.append(1)
            try:
                old_cabinet(*a, **k)
            finally:
                RS["CAB_UNDER"] = False
        RS["cabinet"] = stacked
        try:
            old_darkglass_cab(kind)
        finally:
            RS["mat_steel"] = saved
            RS["cabinet"] = old_cabinet
        # a jack plate low on the left side, near the front: the input and a parallel output (the bass's lead
        # comes to it from the preamp pedal on the floor)
        w, d = (0.66, 0.40) if kind == "8x10" else (0.62, 0.36)
        x, y = -w / 2, -d / 2 + 0.1
        box((0.004, 0.07, 0.115), (x - 0.002, y, 0.26), m=mat_black_metal(), bev=0.001, name="jack_plate")
        for sy in (-1, 1):
            for sz in (-1, 1):
                screw((x - 0.004, y + sy * 0.027, 0.26 + sz * 0.048), (0, radians(-90), 0), r=0.0028)
        for k, z in enumerate((0.282, 0.238)):
            cyl(0.0095, 0.004, (x - 0.006, y, z), (0, radians(-90), 0), mat_chrome(), seg=6, name="amp_input" if k == 0 else "amp_jack")
            cyl(0.0068, 0.006, (x - 0.004, y, z), (0, radians(-90), 0), mat_chrome(), seg=20)

    def darkglass_pedal(kind):
        """The preamp pedal, about twice life size, leaning back on a block on the cabinet (as render.py stands it):
        a brushed enclosure, a face plate held by four screws, eight skirted knobs with pointer lines, mini toggles,
        two LEDs in bezels, two footswitches on hex nuts, jacks on the sides. The face carries no lettering."""
        w, d, h = 0.26, 0.2, 0.066
        lean = radians(64)
        body = mat_brushed("dgp_body", (0.62, 0.62, 0.64), 0.22)
        face = (pbr("dgp_face_black", (0.014, 0.014, 0.016), rough=0.38, metallic=0.5) if kind == "b7k"
                else mat_brushed("dgp_face_silver", (0.6, 0.6, 0.61), 0.28))
        knob = pbr("dgp_knob", (0.012, 0.012, 0.013), rough=0.3, spec=0.6)
        chrome = mat_chrome()
        line = pbr("knob_line", (0.85, 0.85, 0.82), rough=0.4)
        top = h * 0.74
        box((w * 0.7, 0.06, d * math.sin(lean) * 0.55), (0, d * math.cos(lean) * 0.5 + 0.05, d * math.sin(lean) * 0.275), m=mat_black_metal(), bev=0.004, name="rest")
        with group("dg_pedal_" + kind, (0, 0, d / 2 * math.sin(lean) + 0.004), (lean, 0, 0)):
            box((w, d, top), (0, 0, top / 2), m=body, bev=0.012, name="body")
            box((w - 0.016, d - 0.016, 0.004), (0, 0, top + 0.002), m=face, bev=0.0015, name="face")
            for sx in (-1, 1):
                for sy in (-1, 1):
                    screw((sx * (w / 2 - 0.016), sy * (d / 2 - 0.016), top + 0.004), (0, 0, 0), r=0.0045)
                cyl(0.011, 0.016, (sx * (w / 2 + 0.002), 0.03, top * 0.5), (0, radians(90), 0), chrome, seg=6)   # side jacks
                cyl(0.0075, 0.02, (sx * (w / 2 + 0.006), 0.03, top * 0.5), (0, radians(90), 0), chrome, seg=20)
            for row, y in enumerate((0.058, 0.004)):
                for i, x in enumerate((-0.09, -0.032, 0.032, 0.09)):
                    turn = radians(-130 + ((i * 97 + row * 61) % 260))
                    with group("knob", (x, y, top + 0.004), (0, 0, turn)):
                        cyl(0.024, 0.004, (0, 0, 0.002), m=knob, seg=40, bev=0.001)
                        cyl(0.019, 0.02, (0, 0, 0.014), m=knob, r2=0.017, seg=24, bev=0.0015)
                        box((0.0028, 0.013, 0.0012), (0, 0.007, 0.0242), m=line)
            for sx in (-1, 1):
                for y in (0.036, -0.014):
                    cyl(0.0075, 0.004, (sx * 0.061, y, top + 0.006), m=chrome, seg=6)
                    tube((sx * 0.061, y, top + 0.006), (sx * 0.061, y + 0.005, top + 0.02), 0.0022, chrome, seg=10)
                    sphere(0.003, (sx * 0.061, y + 0.005, top + 0.02), chrome)
                torus(0.0075, 0.0018, (sx * 0.09, -0.038, top + 0.0045), m=chrome, seg=24, rseg=6)
                sphere(0.0055, (sx * 0.09, -0.038, top + 0.005), pbr("dgp_led", (0.1, 0.25, 1.0), rough=0.08, emission=(0.2, 0.4, 1.0), strength=3.0), (1, 1, 0.6))
                cyl(0.022, 0.006, (sx * 0.09, -0.07, top + 0.007), m=chrome, seg=6, bev=0.001)
                cyl(0.015, 0.012, (sx * 0.09, -0.07, top + 0.016), m=chrome, seg=32, bev=0.003)
                cyl(0.011, 0.006, (sx * 0.09, -0.07, top + 0.025), m=chrome, seg=32, bev=0.003)

    RS.update(darkglass_pedal=darkglass_pedal, amp_screw=screw, amp_chrome=mat_chrome, amp_brushed=mat_brushed, amp_black_metal=mat_black_metal)
    RS.update(mat_covering=mat_covering, mat_tolex=mat_tolex, mat_grille=mat_grille, cabinet=cabinet,
              pointer_knob=pointer_knob, round_knob=round_knob, nolly_head=nolly_head, nolly_cab=nolly_cab, tone_king=tone_king,
              darkglass_cab=darkglass_cab)
    if os.environ.get("LIVEROOM_NEW_AMPS", "1") != "0":       # the amps as their plugins show them (the owner's yes, 2026-12-10); 0: the ones before
        import amp_shapes
        amp_shapes.install(RS)
    return RS

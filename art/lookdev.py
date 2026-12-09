"""The Stage look test (2026-12-09): the study room pushed toward photoreal, applied by art/stage_study.py when
LIVEROOM_LOOKDEV names the folder of Poly Haven CC0 maps (art/stage/lookdev_sources.json; build-art/lookdev/polyhaven).

    import lookdev; lookdev.apply(B, G, scene); ...; lookdev.per_view(scene, cam, view)

- surfaces: scanned maps (colour, roughness, normal; the floor's height as bump) box-projected in world space on the
  room's untextured meshes, each scan's own average colour divided out and the study's colour put back, so the
  palette stays the study's and the scan brings grain, pores and weave;
- wear: a little grime where surfaces meet (ambient occlusion) and a slow, uneven darkening low on the walls;
- the rugs get a pile (the linen's normal, fine) and lose their print's flat sheen;
- lighting: an interior HDRI as a low fill (no sun), warmer fixtures, a brighter wash on the walls;
- camera: depth of field focused on the kit, a soft vignette in the compositor, Filmic tuned;
- lived-in details, all our own geometry: floor cables from the instruments to the amps, a pedalboard at guitar 1,
  headphones hung on the singer's mic stand, a set list taped to the floor (lines, no words), a glass on a coaster.
Imports bpy: a build tool in art/, never part of the app.
"""
import bpy, bmesh, math, os
import numpy as np
from math import radians, sin, cos
from mathutils import Vector

ROOM_TEX = os.path.join(os.path.dirname(os.path.dirname(os.path.abspath(__file__))), "Assets", "room")


def apply(B, G, scene, tex):
    RS = G["RS"]
    box, cyl, tube, sphere, torus, group, pbr, cable = (RS[k] for k in ("box", "cyl", "tube", "sphere", "torus", "group", "pbr", "cable"))
    R = B["R"]
    images = {}

    def image(path, colour):
        if path not in images:
            im = bpy.data.images.load(path)
            if not colour:
                im.colorspace_settings.name = "Non-Color"
            images[path] = im
        return images[path]

    def mean_linear(path):
        im = image(path, True)
        px = np.empty(im.size[0] * im.size[1] * 4, np.float32)
        im.pixels.foreach_get(px)
        rgb = px.reshape(-1, 4)[::7, :3]
        if im.is_float or im.colorspace_settings.name != "sRGB":
            return rgb.mean(0)
        lin = np.where(rgb <= 0.04045, rgb / 12.92, ((rgb + 0.055) / 1.055) ** 2.4)
        return lin.mean(0)

    def surface(name, diff, rough, nor, metres, colour, rough_range=(0.4, 0.8), normal=1.0, disp=None, rot=0.0,
                sheen=0.0, grime=0.35, low_wall=False, sat=1.0, dust=0.0, vary=0.0, ao_dist=0.25):
        """Rebuild material `name` on the scan: diff/rough/nor are paths; metres is the scan's width in the room."""
        if name not in bpy.data.materials:
            print("LOOKDEV: no material", name)
            return None
        m = bpy.data.materials[name]
        nt = m.node_tree
        nt.nodes.clear()
        new, link = nt.nodes.new, nt.links.new
        out = new("ShaderNodeOutputMaterial")
        b = new("ShaderNodeBsdfPrincipled")
        link(b.outputs["BSDF"], out.inputs["Surface"])
        geo = new("ShaderNodeNewGeometry")
        mp = new("ShaderNodeMapping")
        mp.inputs["Scale"].default_value = (1 / metres,) * 3
        mp.inputs["Rotation"].default_value = (0, 0, radians(rot))
        link(geo.outputs["Position"], mp.inputs["Vector"])
        vec = mp.outputs["Vector"]

        def tex(path, colour):
            n = new("ShaderNodeTexImage")
            n.image = image(path, colour)
            n.projection, n.projection_blend = "BOX", 0.25
            link(vec, n.inputs["Vector"])
            return n.outputs["Color"]

        mean = mean_linear(diff)
        gain = [c / max(mv, 1e-4) for c, mv in zip(colour, mean)]
        col = tex(diff, True)
        if sat != 1.0:
            hs = new("ShaderNodeHueSaturation")
            hs.inputs["Saturation"].default_value = sat
            link(col, hs.inputs["Color"])
            col = hs.outputs["Color"]
        mul = new("ShaderNodeMixRGB")
        mul.blend_type, mul.inputs["Fac"].default_value = "MULTIPLY", 1.0
        link(col, mul.inputs[1])
        mul.inputs[2].default_value = (*gain, 1)
        col = mul.outputs["Color"]
        # grime: darker where surfaces meet, and (walls) low down, unevenly
        ao = new("ShaderNodeAmbientOcclusion")
        ao.inputs["Distance"].default_value = ao_dist
        g = new("ShaderNodeMapRange")
        g.inputs["To Min"].default_value, g.inputs["To Max"].default_value = 1 - grime, 1.0
        link(ao.outputs["AO"], g.inputs["Value"])
        dirt = g.outputs["Result"]
        if low_wall:
            sep = new("ShaderNodeSeparateXYZ")
            link(geo.outputs["Position"], sep.inputs["Vector"])
            lw = new("ShaderNodeMapRange")
            lw.inputs["From Min"].default_value, lw.inputs["From Max"].default_value = 0.0, 0.9
            lw.inputs["To Min"].default_value, lw.inputs["To Max"].default_value = 0.8, 1.0
            link(sep.outputs["Z"], lw.inputs["Value"])
            nz = new("ShaderNodeTexNoise")
            nz.inputs["Scale"].default_value = 1.3
            link(geo.outputs["Position"], nz.inputs["Vector"])
            both = new("ShaderNodeMath")
            both.operation = "MULTIPLY"
            link(lw.outputs["Result"], both.inputs[0])
            nr = new("ShaderNodeMapRange")
            nr.inputs["To Min"].default_value = 0.9
            link(nz.outputs["Fac"], nr.inputs["Value"])
            link(nr.outputs["Result"], both.inputs[1])
            d2 = new("ShaderNodeMath")
            d2.operation = "MULTIPLY"
            link(dirt, d2.inputs[0])
            link(both.outputs[0], d2.inputs[1])
            dirt = d2.outputs[0]
        if vary:                  # each panel its own slightly different dye lot
            oi = new("ShaderNodeObjectInfo")
            hs2 = new("ShaderNodeHueSaturation")
            vr = new("ShaderNodeMapRange")
            vr.inputs["To Min"].default_value, vr.inputs["To Max"].default_value = 1 - vary, 1 + vary
            link(oi.outputs["Random"], vr.inputs["Value"])
            link(vr.outputs["Result"], hs2.inputs["Value"])
            hr = new("ShaderNodeMapRange")
            hr.inputs["To Min"].default_value, hr.inputs["To Max"].default_value = 0.5 - vary * 0.08, 0.5 + vary * 0.08
            link(oi.outputs["Random"], hr.inputs["Value"])
            link(hr.outputs["Result"], hs2.inputs["Hue"])
            link(col, hs2.inputs["Color"])
            col = hs2.outputs["Color"]
        gm = new("ShaderNodeMixRGB")
        gm.blend_type, gm.inputs["Fac"].default_value = "MULTIPLY", 1.0
        link(col, gm.inputs[1])
        link(dirt, gm.inputs[2])
        final = gm.outputs["Color"]
        if dust:                  # pale dust gathered where things stand on the floor, patchy
            ao2 = new("ShaderNodeAmbientOcclusion")
            ao2.inputs["Distance"].default_value = 0.12
            inv = new("ShaderNodeMapRange")
            inv.inputs["From Min"].default_value, inv.inputs["From Max"].default_value = 1.0, 0.55
            link(ao2.outputs["AO"], inv.inputs["Value"])
            nz2 = new("ShaderNodeTexNoise")
            nz2.inputs["Scale"].default_value, nz2.inputs["Detail"].default_value = 9.0, 8.0
            link(geo.outputs["Position"], nz2.inputs["Vector"])
            fm = new("ShaderNodeMath")
            fm.operation = "MULTIPLY"
            link(inv.outputs["Result"], fm.inputs[0])
            link(nz2.outputs["Fac"], fm.inputs[1])
            fm2 = new("ShaderNodeMath")
            fm2.operation = "MULTIPLY"
            fm2.inputs[1].default_value = dust
            link(fm.outputs[0], fm2.inputs[0])
            dm = new("ShaderNodeMixRGB")
            link(fm2.outputs[0], dm.inputs["Fac"])
            link(final, dm.inputs[1])
            dm.inputs[2].default_value = (0.2, 0.18, 0.15, 1)
            final = dm.outputs["Color"]
        link(final, b.inputs["Base Color"])
        if rough:
            rr = new("ShaderNodeMapRange")
            rr.inputs["To Min"].default_value, rr.inputs["To Max"].default_value = rough_range
            link(tex(rough, False), rr.inputs["Value"])
            link(rr.outputs["Result"], b.inputs["Roughness"])
        else:
            b.inputs["Roughness"].default_value = sum(rough_range) / 2
        nrm = None
        if nor:
            nm = new("ShaderNodeNormalMap")
            nm.inputs["Strength"].default_value = normal
            link(tex(nor, False), nm.inputs["Color"])
            nrm = nm.outputs["Normal"]
        if disp:
            bp = new("ShaderNodeBump")
            bp.inputs["Strength"].default_value, bp.inputs["Distance"].default_value = 0.4, 0.002
            link(tex(disp, False), bp.inputs["Height"])
            if nrm:
                link(nrm, bp.inputs["Normal"])
            nrm = bp.outputs["Normal"]
        if nrm:
            link(nrm, b.inputs["Normal"])
        b.inputs["Specular"].default_value = 0.4
        b.inputs["Sheen"].default_value = sheen
        return m

    P = lambda n, k: os.path.join(tex, "%s_%s_2k.jpg" % (n, k))
    A = lambda n, k: os.path.join(ROOM_TEX, n, k + ".jpg")
    C = R.get("colours", {})
    col = lambda k, d: tuple(C[k][0]) if k in C and isinstance(C[k][0], list) else (tuple(C[k]) if k in C and len(C[k]) == 3 else d)

    surface("floor", P("wood_floor", "diff"), P("wood_floor", "rough"), P("wood_floor", "nor_gl"), 1.7, (0.30, 0.165, 0.075),
            (0.3, 0.55), 0.8, disp=P("wood_floor", "disp"), grime=0.6, sat=1.1, rot=90,
            dust=0.55, ao_dist=0.18)
    surface("slat", P("oak_veneer_01", "diff"), P("oak_veneer_01", "rough"), P("oak_veneer_01", "nor_gl"), 1.83, col("slat", (0.58, 0.39, 0.2)),
            (0.42, 0.6), 0.6, grime=0.4)
    surface("qrd", P("oak_veneer_01", "diff"), P("oak_veneer_01", "rough"), P("oak_veneer_01", "nor_gl"), 1.83, col("qrd", (0.46, 0.31, 0.17)),
            (0.45, 0.62), 0.6, grime=0.5)
    for name, c in (("dado", col("dado", (0.17, 0.075, 0.04))), ("door", (0.2, 0.1, 0.05)), ("riser", (0.16, 0.08, 0.04))):
        surface(name, P("sapele_veneer", "diff"), P("sapele_veneer", "rough"), P("sapele_veneer", "nor_gl"), 0.5, c, (0.3, 0.5), 0.5, grime=0.3)
    surface("plaster", A("white_plaster_02", "diffuse"), A("white_plaster_02", "rough"), A("white_plaster_02", "normal"), 2.0,
            col("plaster", (0.34, 0.25, 0.17)), (0.75, 0.95), 0.5, grime=0.35, low_wall=True)
    surface("ceiling", A("dark_wooden_planks", "diffuse"), A("dark_wooden_planks", "rough"), A("dark_wooden_planks", "normal"), 2.4,
            col("ceiling", (0.13, 0.075, 0.04)), (0.55, 0.8), 0.6, grime=0.2)
    for name in [m.name for m in bpy.data.materials if m.name.startswith("fabric_")]:
        c = tuple(bpy.data.materials[name].node_tree.nodes["Principled BSDF"].inputs["Base Color"].default_value[:3]) \
            if "Principled BSDF" in bpy.data.materials[name].node_tree.nodes else (0.24, 0.03, 0.025)
        surface(name, P("rough_linen", "diff"), P("rough_linen", "rough"), P("rough_linen", "nor_gl"), 0.45, c, (0.85, 1.0), 1.0, sheen=0.15, grime=0.2)
    for name, c, v in (("panel_charcoal", (0.075, 0.042, 0.026), 0.18), ("panel_oatmeal", (0.11, 0.06, 0.034), 0.18),
                       ("black_cloth", (0.02, 0.018, 0.016), 0.0), ("cloud", (0.16, 0.085, 0.045), 0.12)):
        surface(name, P("rough_linen", "diff"), P("rough_linen", "rough"), P("rough_linen", "nor_gl"), 0.3, c, (0.85, 1.0), 1.4, sheen=0.05, grime=0.25, vary=v)

    # rugs: crop the photo's pale border, a little thickness and unevenness, and pile without sheen
    for o in [o for o in bpy.data.objects if o.name.startswith("rug.") and o.type == "MESH"]:
        for n in o.active_material.node_tree.nodes:
            if n.type == "MAPPING":
                n.inputs["Location"].default_value[0], n.inputs["Location"].default_value[1] = 0.085, 0.08
                n.inputs["Scale"].default_value[0], n.inputs["Scale"].default_value[1] = 0.83, 0.84
        o.scale.z = 0.7
        sd = o.modifiers.new("sub", "SUBSURF")
        sd.subdivision_type, sd.levels, sd.render_levels = "SIMPLE", 6, 6
        tx = bpy.data.textures.new("rug_wave_" + o.name, "CLOUDS")
        tx.noise_scale = 0.35
        dp = o.modifiers.new("uneven", "DISPLACE")
        dp.texture, dp.texture_coords, dp.direction, dp.strength, dp.mid_level = tx, "GLOBAL", "Z", 0.006, 0.2
    lin_n = image(P("rough_linen", "nor_gl"), False)
    for m in bpy.data.materials:
        if not m.name.startswith("rug_"):
            continue
        nt = m.node_tree
        b = next(n for n in nt.nodes if n.type == "BSDF_PRINCIPLED")
        b.inputs["Roughness"].default_value, b.inputs["Specular"].default_value, b.inputs["Sheen"].default_value = 1.0, 0.25, 1.0
        geo = nt.nodes.new("ShaderNodeNewGeometry")
        mp = nt.nodes.new("ShaderNodeMapping")
        mp.inputs["Scale"].default_value = (1 / 0.12,) * 3
        nt.links.new(geo.outputs["Position"], mp.inputs["Vector"])
        t = nt.nodes.new("ShaderNodeTexImage")
        t.image = lin_n
        nt.links.new(mp.outputs["Vector"], t.inputs["Vector"])
        nm = nt.nodes.new("ShaderNodeNormalMap")
        nm.inputs["Strength"].default_value = 1.5
        nt.links.new(t.outputs["Color"], nm.inputs["Color"])
        nt.links.new(nm.outputs["Normal"], b.inputs["Normal"])

    # ---------------------------------------------------------------- lighting
    w = scene.world
    w.use_nodes = True
    wn = w.node_tree
    wn.nodes.clear()
    env = wn.nodes.new("ShaderNodeTexEnvironment")
    env.image = bpy.data.images.load(os.path.join(tex, "comfy_cafe_2k.hdr"))
    bg = wn.nodes.new("ShaderNodeBackground")
    bg.inputs["Strength"].default_value = float(os.environ.get("LOOKDEV_HDRI", "0.12"))
    wo = wn.nodes.new("ShaderNodeOutputWorld")
    wn.links.new(env.outputs["Color"], bg.inputs["Color"])
    wn.links.new(bg.outputs["Background"], wo.inputs["Surface"])
    gain = float(os.environ.get("LOOKDEV_LIGHT", "1.0"))
    # pools on the players and the kit, little else: the clouds and the wall wash only a glow, the sconces a warm
    # local pool on their wall, the track spot that lit the floor near the camera dimmed so the front falls off
    mult = {"cloudfill": 0.15, "wallwash": float(os.environ.get("LOOKDEV_WASH", "0.12")), "sconce": 1.2, "track": float(os.environ.get("LOOKDEV_TRACK", "2.6")),
            "boothpendant": 1.0, "windowfill": 0.0}
    for o in scene.objects:
        if o.type != "LIGHT":
            continue
        k = next((k for k in mult if o.name.lower().startswith(k)), None)
        f = mult.get(k, 1.0)
        if o.name == "track1_3":       # aimed at the floor in front of the band
            f = 0.2
        if o.name in ("track0_3", "track1_2"):    # the two on the kit: the brightest pool in the room
            f *= 1.4
        o.data.energy *= gain * f
        if o.data.type == "SPOT" and o.name.startswith("track"):
            o.data.spot_size, o.data.spot_blend = radians(30), 0.5
        o.data.use_shadow = True
        if o.data.type in ("SPOT", "POINT"):
            o.data.shadow_soft_size = max(o.data.shadow_soft_size, 0.06)
    scene.view_settings.view_transform = "Filmic"
    scene.view_settings.look = os.environ.get("LOOKDEV_LOOK", "Medium High Contrast")
    scene.view_settings.exposure = float(os.environ.get("LOOKDEV_EXPOSURE", str(scene.view_settings.exposure)))
    scene.cycles.max_bounces, scene.cycles.diffuse_bounces, scene.cycles.glossy_bounces = 8, 4, 4
    scene.cycles.sample_clamp_indirect = 8.0
    scene.cycles.blur_glossy = 0.6

    # vignette: an ellipse mask, blurred, multiplied in softly
    scene.use_nodes = True
    scene.render.use_compositing = True
    ct = scene.node_tree
    ct.nodes.clear()
    rl = ct.nodes.new("CompositorNodeRLayers")
    rl.layer = bpy.context.view_layer.name
    em = ct.nodes.new("CompositorNodeEllipseMask")
    em.width, em.height = 1.15, 1.1
    bl = ct.nodes.new("CompositorNodeBlur")
    bl.filter_type, bl.use_relative, bl.factor_x, bl.factor_y = "FAST_GAUSS", True, 35, 35
    ct.links.new(em.outputs["Mask"], bl.inputs["Image"])
    mr = ct.nodes.new("CompositorNodeMapRange")
    mr.inputs["To Min"].default_value, mr.inputs["To Max"].default_value = 0.6, 1.0
    ct.links.new(bl.outputs["Image"], mr.inputs["Value"])
    mx = ct.nodes.new("CompositorNodeMixRGB")
    mx.blend_type = "MULTIPLY"
    ct.links.new(rl.outputs["Image"], mx.inputs[1])
    ct.links.new(mr.outputs["Value"], mx.inputs[2])
    co = ct.nodes.new("CompositorNodeComposite")
    ct.links.new(mx.outputs["Image"], co.inputs["Image"])

    # ---------------------------------------------------------------- lived-in details
    SP = B["SPOT"]
    black, rubber = RS["mat_black_metal"](), RS["mat_rubber"]()

    def at(spot, fwd, side=0.0):
        """A floor point `fwd` metres in front of a spot and `side` to its right (its own frame)."""
        x, y, z = SP[spot]["pos"]
        a = radians(SP[spot].get("yaw", 0))
        f, r = Vector((sin(a), -cos(a), 0)), Vector((cos(a), sin(a), 0))
        p = Vector((x, y, 0)) + f * fwd + r * side
        return p

    import pedals

    def floor_cable(points, r=0.0035, m=None):          # lying on the floor, or on a rug where it crosses one
        cable([(p.x, p.y, pedals.ground(p.x, p.y, r)) if isinstance(p, Vector) else p for p in points], r, m or rubber, name="floor_cable")

    # leads: the pedalboards (art/pedals.py, placed by stage_study.py) lay the instrument leads; here the mic and keys,
    # with some slack
    v = at("v1.mic", 0.0)
    floor_cable([v + Vector((0.12, 0.0, 0)), v + Vector((0.42, 0.22, 0)), v + Vector((0.5, 0.75, 0)), v + Vector((0.78, 1.05, 0)),
                 Vector((-1.05, 4.75, 0)), Vector((-0.75, 5.0, 0))], 0.003)
    k = at("k1.keys", 0.0)
    floor_cable([k + Vector((0.0, 0.25, 0)), k + Vector((0.35, 0.42, 0)), k + Vector((0.3, 0.75, 0)), Vector((2.9, 6.6, 0)), Vector((3.6, 7.2, 0))], 0.003)

    strip_logos()

    # headphones hung on the singer's mic stand: a band over the clutch, a cup each side
    vx, vy = SP["v1.mic"]["pos"][:2]
    hp = pbr("headphones", (0.02, 0.02, 0.022), rough=0.45)
    pad = pbr("headphone_pad", (0.025, 0.024, 0.023), rough=0.7, sheen=0.5)
    with group("headphones", (vx, vy, 0.98), (0, 0, radians(SP["v1.mic"].get("yaw", 0) + 90))):
        bm = bmesh.new()
        bmesh.ops.create_circle(bm, segments=24, radius=0.09)
        torus(0.09, 0.011, (0, 0, 0), (radians(90), 0, 0), hp, seg=48, rseg=10)
        for sx in (-1, 1):
            cyl(0.045, 0.03, (sx * 0.095, 0, -0.06), (0, radians(90), 0), hp, seg=40, bev=0.008)
            cyl(0.04, 0.02, (sx * 0.075, 0, -0.06), (0, radians(90), 0), pad, seg=40, bev=0.008)
        bm.free()
        cable([(0.11, 0, -0.08), (0.14, 0.02, -0.3), (0.05, 0.05, -0.7), (0.1, 0.1, -0.97)], 0.002, rubber, name="hp_cable")

    # a set list taped to the floor in front of the singer: a sheet with lines of dark bars, never words
    s = at("v1.mic", 0.45, 0.15)
    paper = pbr("paper", (0.55, 0.53, 0.48), rough=0.85)
    ink = pbr("ink", (0.12, 0.12, 0.13), rough=0.6)
    tape = pbr("tape", (0.55, 0.52, 0.45), rough=0.5)
    with group("setlist", (s.x, s.y, 0.0), (0, 0, radians(SP["v1.mic"].get("yaw", 0) + 8))):
        box((0.21, 0.297, 0.0008), (0, 0, 0.0124), m=paper)
        rng = np.random.default_rng(7)
        for i in range(11):                 # each line a few word-length dashes
            x = -0.085
            for _ in range(int(2 + rng.random() * 3)):
                ln = 0.012 + rng.random() * 0.03
                box((ln, 0.0035, 0.0003), (x + ln / 2, 0.12 - i * 0.022, 0.013), m=ink)
                x += ln + 0.008
        for sx, sy in ((-1, -1), (1, -1), (-1, 1), (1, 1)):
            box((0.05, 0.02, 0.0004), (sx * 0.1, sy * 0.145, 0.0131), (0, 0, radians(sx * sy * 35)), m=tape)

    # a glass on a cork coaster on the riser, by the drummer's left foot
    rx, ry = R["riser"]["centre"]
    rz = R["riser"]["size"][2]
    gx, gy = rx - R["riser"]["size"][0] / 2 + 0.18, ry - R["riser"]["size"][1] / 2 + 0.2
    cyl(0.048, 0.005, (gx, gy, rz + 0.0025), m=pbr("cork", (0.35, 0.22, 0.12), rough=0.85), seg=40, bev=0.001)
    glass = bpy.data.materials.new("drink_glass")
    glass.use_nodes = True
    gb = glass.node_tree.nodes["Principled BSDF"]
    gb.inputs["Transmission"].default_value, gb.inputs["Roughness"].default_value, gb.inputs["IOR"].default_value = 1.0, 0.03, 1.5
    cyl(0.036, 0.12, (gx, gy, rz + 0.065), m=glass, r2=0.031, seg=48, cap=True)
    beer = pbr("drink", (0.45, 0.2, 0.03), rough=0.1)
    bb = beer.node_tree.nodes["Principled BSDF"]
    bb.inputs["Transmission"].default_value, bb.inputs["IOR"].default_value = 0.85, 1.33
    cyl(0.032, 0.07, (gx, gy, rz + 0.044), m=beer, r2=0.029, seg=48)


# where the makers' names are painted on the downloaded guitars' colour maps: (material, map size, x0, y0, x1, y1),
# in pixels from the top left. Each area is filled with its own background colour wherever it differs from it.
LOGOS = [("stratLow", 4096, 240, 2632, 580, 2760, 0.18),          # headstock: the maker's script, the model name, country
         ("NeckMaterial", 2048, 362, 1515, 448, 1800, 0.09),       # bass headstock: script and model name (faint print)
         ("MainBake", 2048, 1555, 640, 1712, 960, 0.18),           # Les Paul headstock face: the maker's and model's names
         ("SmallbitsBake", 2048, 1610, 45, 1900, 178, 0.18)]       # its truss-rod cover: the model's name


def strip_logos():
    done = set()
    for m in bpy.data.materials:
        base = m.name.split(".")[0]
        spots = [L for L in LOGOS if L[0] == base]
        if not spots or not m.node_tree:
            continue
        bsdf = next((n for n in m.node_tree.nodes if n.type == "BSDF_PRINCIPLED"), None)
        if not bsdf or not bsdf.inputs["Base Color"].is_linked:
            continue
        node = bsdf.inputs["Base Color"].links[0].from_node
        while node.type != "TEX_IMAGE" and node.inputs and any(i.is_linked for i in node.inputs):
            node = next(i for i in node.inputs if i.is_linked).links[0].from_node
        if node.type != "TEX_IMAGE" or node.image is None or node.image.name in done:
            continue
        im = node.image
        W, H = im.size
        px = np.empty(W * H * 4, np.float32)
        im.pixels.foreach_get(px)
        px = px.reshape(H, W, 4)
        for _, size, x0, y0, x1, y1, thr in spots:
            if W != size:
                continue
            r0, r1 = H - y1, H - y0                     # Blender's rows run from the bottom
            area = px[r0:r1, x0:x1, :3]
            med = np.median(area.reshape(-1, 3), axis=0)
            diff = np.abs(area - med).sum(axis=2) > thr
            m2 = diff.copy()                              # grow the mask a little to take the soft edges
            for dy in (-2, -1, 1, 2):
                m2 |= np.roll(diff, dy, 0)
            for dx in (-2, -1, 1, 2):
                m2 |= np.roll(diff, dx, 1)
            keep = area[~m2]
            fill = keep.mean(0) if len(keep) else med
            noise = (np.random.default_rng(3).random(area.shape[:2] + (1,)) - 0.5) * 0.02
            area[m2] = (fill + noise[m2]).clip(0, 1)
            px[r0:r1, x0:x1, :3] = area
            print("LOGO: cleared %d px in %s (%s)" % (int(m2.sum()), im.name, base))
        im.pixels.foreach_set(px.ravel())
        im.update()
        done.add(im.name)


def per_view(scene, cam, v, focus=(0.0, 6.0, 0.9), fstop=4.5):
    """Depth of field focused on the kit (or on the view's own "focus" point), at the given f-stop."""
    d = cam.data
    d.dof.use_dof = True
    d.dof.aperture_fstop = v.get("fstop", fstop)
    target = Vector(v.get("focus", focus))
    fwd = Vector((0, 0, -1))
    fwd.rotate(cam.rotation_euler)
    d.dof.focus_distance = max(0.3, (target - Vector(cam.location)).dot(fwd))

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
  headphones hung on the singer's mic stand, a glass on a coaster; a wall box behind the singer and a stage box behind the
  riser, where the mic, headphone, keys and overhead leads end (art/pedals.py lays every lead as one checked chain).
Imports bpy: a build tool in art/, never part of the app.
"""
import json, bpy, bmesh, math, os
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
        mul.name = "lr_tiled"     # the scan in this surface's colour, before grime and dye lots (read by the live export, removed 2026-12-15)
        m["lr_surface"] = json.dumps(dict(diff=diff, rough=rough, nor=nor, disp=disp, metres=metres, colour=list(colour), mean=[float(c) for c in mean],
                                          roughRange=list(rough_range), normal=normal, rot=rot, sat=sat))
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

    # plain rugs: a slate-blue, low-pile, worn rug of our own (no photograph): mottled, faded in patches, a slightly
    # darker band round the edge, a fine weave
    hes_n = image(P("hessian_230", "nor_gl"), False)
    for g in R["rugs"]:
        o = bpy.data.objects.get(g["id"])
        if not g.get("plain") or o is None:
            continue
        m = bpy.data.materials.new("rugplain_" + g["id"])
        m.use_nodes = True
        nt = m.node_tree
        new, link = nt.nodes.new, nt.links.new
        b = nt.nodes["Principled BSDF"]
        b.inputs["Roughness"].default_value, b.inputs["Specular"].default_value, b.inputs["Sheen"].default_value = 1.0, 0.2, 0.9
        geo, tc = new("ShaderNodeNewGeometry"), new("ShaderNodeTexCoord")
        n1 = new("ShaderNodeTexNoise")
        n1.inputs["Scale"].default_value, n1.inputs["Detail"].default_value, n1.inputs["Roughness"].default_value = 1.6, 6.0, 0.6
        seed = (sum(map(ord, g["id"])) % 97) * 1.37                  # each rug its own wear
        n1.noise_dimensions = "4D"
        n1.inputs["W"].default_value = seed
        link(geo.outputs["Position"], n1.inputs["Vector"])
        n2 = new("ShaderNodeTexNoise")                         # small worn flecks
        n2.inputs["Scale"].default_value, n2.inputs["Detail"].default_value = 38.0, 4.0
        n2.noise_dimensions = "4D"
        n2.inputs["W"].default_value = seed * 0.7
        link(geo.outputs["Position"], n2.inputs["Vector"])
        r1 = new("ShaderNodeValToRGB")
        r1.color_ramp.elements[0].position, r1.color_ramp.elements[1].position = 0.35, 0.72
        r1.color_ramp.elements[0].color = (0.034, 0.072, 0.170, 1)          # bluer than it looks: the warm lamps take most of it away
        r1.color_ramp.elements[1].color = (0.068, 0.130, 0.280, 1)
        link(n1.outputs["Fac"], r1.inputs["Fac"])
        fl = new("ShaderNodeMath"); fl.operation = "GREATER_THAN"; fl.inputs[1].default_value = 0.66
        link(n2.outputs["Fac"], fl.inputs[0])
        mx = new("ShaderNodeMixRGB"); mx.blend_type = "MIX"; mx.inputs["Fac"].default_value = 0.25
        mx.inputs["Color2"].default_value = (0.13, 0.16, 0.23, 1)
        f2 = new("ShaderNodeMath"); f2.operation = "MULTIPLY"; f2.inputs[1].default_value = 0.35
        link(fl.outputs[0], f2.inputs[0]); link(f2.outputs[0], mx.inputs["Fac"])
        link(r1.outputs["Color"], mx.inputs["Color1"])
        # the edge band, from the box's own 0..1 coordinates
        sep = new("ShaderNodeSeparateXYZ"); link(tc.outputs["Generated"], sep.inputs["Vector"])
        ex, ey = g["size"][0], g["size"][1]
        edge = None
        for comp, size in (("X", ex), ("Y", ey)):
            a = new("ShaderNodeMath"); a.operation = "SUBTRACT"; a.inputs[1].default_value = 0.5
            link(sep.outputs[comp], a.inputs[0])
            ab = new("ShaderNodeMath"); ab.operation = "ABSOLUTE"; link(a.outputs[0], ab.inputs[0])
            gt = new("ShaderNodeMath"); gt.operation = "GREATER_THAN"; gt.inputs[1].default_value = 0.5 - 0.07 / size
            link(ab.outputs[0], gt.inputs[0])
            if edge is None:
                edge = gt
            else:
                mxm = new("ShaderNodeMath"); mxm.operation = "MAXIMUM"; link(edge.outputs[0], mxm.inputs[0]); link(gt.outputs[0], mxm.inputs[1]); edge = mxm
        dk = new("ShaderNodeMixRGB"); dk.blend_type = "MULTIPLY"
        dk.inputs["Color2"].default_value = (0.7, 0.72, 0.78, 1)
        link(edge.outputs[0], dk.inputs["Fac"]); link(mx.outputs["Color"], dk.inputs["Color1"])
        link(dk.outputs["Color"], b.inputs["Base Color"])
        mp = new("ShaderNodeMapping"); mp.inputs["Scale"].default_value = (1 / 0.09,) * 3
        link(geo.outputs["Position"], mp.inputs["Vector"])
        t = new("ShaderNodeTexImage"); t.image = hes_n; link(mp.outputs["Vector"], t.inputs["Vector"])
        nm = new("ShaderNodeNormalMap"); nm.inputs["Strength"].default_value = 0.9
        link(t.outputs["Color"], nm.inputs["Color"]); link(nm.outputs["Normal"], b.inputs["Normal"])
        o.data.materials.clear()
        o.data.materials.append(m)

    # ---------------------------------------------------------------- lighting
    w = scene.world
    w.use_nodes = True
    wn = w.node_tree
    wn.nodes.clear()
    env = wn.nodes.new("ShaderNodeTexEnvironment")
    env.image = bpy.data.images.load(os.path.join(tex, "comfy_cafe_2k.hdr"))
    bg = wn.nodes.new("ShaderNodeBackground")
    bg.inputs["Strength"].default_value = float(os.environ.get("LOOKDEV_HDRI", "0.03"))
    wo = wn.nodes.new("ShaderNodeOutputWorld")
    wn.links.new(env.outputs["Color"], bg.inputs["Color"])
    wn.links.new(bg.outputs["Background"], wo.inputs["Surface"])
    gain = float(os.environ.get("LOOKDEV_LIGHT", "1.0"))
    # pools on the players and the kit, little else: the clouds and the wall wash only a glow, the sconces a warm
    # local pool on their wall, the track spot that lit the floor near the camera dimmed so the front falls off
    SCONCE = float(os.environ.get("LOOKDEV_SCONCE", "3.5"))      # each wash spot, times the old bulb
    DOWN = float(os.environ.get("LOOKDEV_DOWN", "60"))            # watts per downlight
    CEIL = float(os.environ.get("LOOKDEV_CEIL", "120"))           # watts, the ceiling fill
    mult = {"cloudfill": 0.15, "wallwash": float(os.environ.get("LOOKDEV_WASH", "0.3")), "sconce": 1.2, "track": float(os.environ.get("LOOKDEV_TRACK", "2.6")),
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
            j = o.name.split(".")[0][5:].split("_") if k == "track" else ()
            if len(j) == 2:            # a fixture of the study may ask for softer shadows (its lamp's radius, metres)
                o.data.shadow_soft_size = max(o.data.shadow_soft_size, R["lights"]["tracks"][int(j[0])]["fixtures"][int(j[1])].get("soft", 0.0))

    # the sconces wash their wall up and down (as in the owner's reference): a dark bronze cylinder on a small plate,
    # open at both ends, with a spot up and a spot down close to the wall in place of the bare glowing box and its bulb
    bronze = pbr("sconce_bronze", (0.03, 0.022, 0.016), rough=0.35, metallic=0.8)
    glow = pbr("sconce_glow", (1.0, 0.8, 0.55), rough=0.5, emission=(1.0, 0.72, 0.42), strength=25.0)
    for o in [o for o in scene.objects if o.name.startswith("sconce") and o.type == "MESH"]:
        o.hide_render = True
        c = o.matrix_world @ (sum((Vector(v) for v in o.bound_box), Vector()) / 8)      # the box's verts are in room space
        sg = 1 if c.x > 0 else -1
        wall_x = c.x + sg * 0.06
        fx = wall_x - sg * 0.075
        box((0.012, 0.08, 0.14), (wall_x - sg * 0.006, c.y, c.z), m=bronze, bev=0.003)
        tube((wall_x - sg * 0.012, c.y, c.z), (fx, c.y, c.z), 0.012, bronze)
        cyl(0.045, 0.24, (fx, c.y, c.z), m=bronze, seg=40, cap=False)
        cyl(0.043, 0.24, (fx, c.y, c.z), m=bronze, seg=40, cap=False)
        for sz in (-1, 1):
            cyl(0.04, 0.002, (fx, c.y, c.z + sz * 0.1), m=glow, seg=32)
        lt = next((l for l in scene.objects if l.type == "LIGHT" and l.name.startswith("sconce") and abs(l.location.y - c.y) < 0.05
                   and (l.location.x > 0) == (c.x > 0)), None)
        if lt is None:
            continue
        e = lt.data.energy
        lt.data.energy = 0.0
        for sz in (-1, 1):
            ld = bpy.data.lights.new("sconce_wash", "SPOT")
            ld.energy, ld.color, ld.shadow_soft_size = e * SCONCE * (0.6 if sz > 0 else 1.0), lt.data.color, 0.02
            ld.spot_size, ld.spot_blend = radians(34 if sz > 0 else 50), 0.4
            sl = bpy.data.objects.new("sconce_wash", ld)
            scene.collection.objects.link(sl)
            sl.location = (fx, c.y, c.z + sz * 0.11)
            # the up-light leans a little into the wall, so it washes the wall up to the ceiling and does not throw a
            # loose pool onto the ceiling itself
            sl.rotation_euler = (radians(180), radians(sg * 10), 0) if sz > 0 else (0, 0, 0)
            sl.visible_camera = False

    # recessed downlights in the ceiling over the zones by the walls and behind the kit (as in the owner's photos),
    # and a soft fill that lights the ceiling itself
    def ceiling_at(x, y):
        bpy.context.view_layer.update()
        hit, loc, *_ = scene.ray_cast(bpy.context.evaluated_depsgraph_get(), Vector((x, y, 2.5)), Vector((0, 0, 1)), distance=3.0)
        return loc.z if hit else R["room"]["height"]
    trim = pbr("downlight_trim", (0.5, 0.48, 0.45), rough=0.35, metallic=0.6)
    lens = pbr("downlight_lens", (1.0, 0.85, 0.65), rough=0.4, emission=(1.0, 0.78, 0.5), strength=30.0)
    for x, y in R["lights"].get("downlights", []):
        zc = ceiling_at(x, y)
        torus(0.05, 0.007, (x, y, zc - 0.004), m=trim, seg=32, rseg=6)
        cyl(0.046, 0.004, (x, y, zc - 0.002), m=lens, seg=32)
        ld = bpy.data.lights.new("downlight", "SPOT")
        ld.energy, ld.color, ld.shadow_soft_size = DOWN, (1.0, 0.78, 0.55), 0.04
        ld.spot_size, ld.spot_blend = radians(70), 0.6
        dl = bpy.data.objects.new("downlight", ld)
        scene.collection.objects.link(dl)
        dl.location = (x, y, zc - 0.03)
        dl.visible_camera = False
    ld = bpy.data.lights.new("ceilingfill", "AREA")
    ld.shape, ld.size, ld.size_y = "RECTANGLE", R["room"]["width"] - 1.0, R["room"]["depth"] - 1.0
    ld.energy, ld.color = CEIL, (1.0, 0.8, 0.6)
    cf = bpy.data.objects.new("ceilingfill", ld)
    scene.collection.objects.link(cf)
    cf.location = (0.0, R["room"]["depth"] / 2, 2.9)
    cf.rotation_euler = (radians(180), 0, 0)            # facing up
    cf.visible_camera = False
    scene.view_settings.view_transform = "Filmic"
    scene.view_settings.look = os.environ.get("LOOKDEV_LOOK", "Medium High Contrast")
    scene.view_settings.exposure = float(os.environ.get("LOOKDEV_EXPOSURE", "-1.0"))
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

    # ---------------------------------------------------------------- where the room's leads go
    # a wall box at skirting height on the left wall, behind the singer: three XLR sockets and two headphone sockets;
    # a floor stage box behind the riser for the drum mics and the keys, its multicore into a plate on the back wall
    def wall_at(origin, direction):
        bpy.context.view_layer.update()
        hit, loc, *_ = scene.ray_cast(bpy.context.evaluated_depsgraph_get(), Vector(origin), Vector(direction), distance=3.0)
        return loc if hit else None

    steel = pbr("box_steel", (0.035, 0.035, 0.038), rough=0.4, metallic=0.7)
    socket_dark = pbr("socket_dark", (0.008, 0.008, 0.008), rough=0.6)
    chrome = RS["amp_chrome"]()

    def xlr_socket(loc, rot, name):
        """A panel XLR socket facing the rotated +Z: a chrome ring, a dark insert, a latch tab. Returns its marker."""
        with group("xlr_socket", loc, rot):
            torus(0.0115, 0.0018, (0, 0, 0.001), m=chrome, seg=32, rseg=6)
            cyl(0.0105, 0.003, (0, 0, -0.0005), m=socket_dark, seg=32)
            box((0.006, 0.003, 0.0015), (0, 0.014, 0.0008), m=chrome, bev=0.0004)
            return pedals.marker(RS, name, (0, 0, 0.001))

    def phone_socket(loc, rot, name):
        with group("phone_socket", loc, rot):
            cyl(0.0085, 0.002, (0, 0, 0.001), m=chrome, seg=6)
            cyl(0.006, 0.004, (0, 0, 0.003), m=chrome, seg=20)
            return pedals.marker(RS, name, (0, 0, 0.005))

    WB = R.get("wallBox", {"y": 2.3, "z": 0.21})
    walls = {}
    for side in (-1, 1):                    # one each side, behind the front middle places (the right one mirrors the left)
        hit = wall_at((3.0 * side, WB["y"], WB["z"]), (side, 0, 0))
        wx = hit.x if hit else 3.98 * side
        wall = walls[side] = {}
        with group("wallbox", (wx, WB["y"], WB["z"]), (0, radians(-90 * side), 0)):       # its +Z out of the wall
            box((0.12, 0.17, 0.02), (0, 0, 0.01), m=steel, bev=0.003, name="wallbox_plate")
            for sx in (-1, 1):
                for sy in (-1, 1):
                    RS["amp_screw"]((sx * 0.048, sy * 0.073, 0.02), (0, 0, 0), r=0.0026)
            for k, yy in enumerate((-0.045, 0.0, 0.045)):
                wall["xlr%d" % k] = xlr_socket((-0.022, yy, 0.02), (0, 0, 0), "wall_xlr%d" % k)
            wall["phones"] = phone_socket((0.03, -0.045, 0.02), (0, 0, 0), "wall_phones")
            wall["phones2"] = phone_socket((0.03, 0.0, 0.02), (0, 0, 0), "wall_phones2")

    SBX = R.get("stageBox", {"x": -0.35, "fromWall": 0.42})
    hit = wall_at((SBX["x"], 7.2, 0.12), (0, 1, 0))
    wy = hit.y if hit else 8.4
    by = wy - SBX["fromWall"]
    stage = {}
    with group("stagebox", (SBX["x"], by, 0.0)):
        box((0.32, 0.16, 0.11), (0, 0, 0.058), m=steel, bev=0.006, name="stagebox_body")
        for sx in (-1, 1):
            tube((sx * 0.1, 0.0, 0.112), (sx * 0.1, 0.0, 0.135), 0.006, steel)
        tube((-0.1, 0.0, 0.135), (0.1, 0.0, 0.135), 0.008, RS["mat_rubber"](), name="stagebox_handle")
        for row, zz in enumerate((0.078, 0.04)):
            for c in range(4):
                stage["s%d" % (row * 4 + c)] = xlr_socket(((c - 1.5) * 0.068, -0.08, zz), (radians(90), 0, 0), "stage_xlr%d" % (row * 4 + c))
        cyl(0.016, 0.02, (0, 0.088, 0.055), (radians(-90), 0, 0), RS["mat_black_metal"](), seg=24)
        stage["multi"] = pedals.marker(RS, "stage_multi", (0, 0.098, 0.055), (radians(-90), 0, 0))
    with group("wallplate_back", (SBX["x"], wy, 0.2), (radians(90), 0, 0)):     # +Z toward the room (-Y)
        box((0.12, 0.12, 0.012), (0, 0, -0.004), m=steel, bev=0.002)
        cyl(0.017, 0.01, (0, 0, 0.004), m=RS["mat_black_metal"](), seg=24)
        stage["wall"] = pedals.marker(RS, "wall_multi", (0, 0, 0.009))
    pedals.lead(RS, "lead_multicore", stage["multi"], stage["wall"],
                [(SBX["x"] + 0.05, by + 0.2), (SBX["x"] + 0.03, wy - 0.12)], r=0.009, kind_a="none", kind_b="none")

    # a floor box at the foot of the riser, between the two singers, for their microphones and headphones
    FB, centre = R.get("floorBox"), {}
    if FB:
        with group("floorbox", (FB["x"], FB["y"], 0.0)):
            box((0.30, 0.10, 0.075), (0, 0, 0.0415), m=steel, bev=0.006, name="floorbox_body")
            for name, x, make in (("mic-1", -0.105, xlr_socket), ("phones-1", -0.04, phone_socket), ("phones1", 0.04, phone_socket), ("mic1", 0.105, xlr_socket)):
                centre[name] = make((x, -0.05, 0.04), (radians(90), 0, 0), "floor_" + name)

    def floor_below(j, out=0.1):
        """The floor point a lead from jack j comes down to, `out` metres in front of it."""
        J, n = pedals.jack_of(j)
        h = Vector((n.x, n.y, 0))
        h = h.normalized() if h.length > 1e-3 else Vector((0, -1, 0))
        return (J + h * out).to_2d()

    def world(top, *p):
        return tuple(top.matrix_world @ Vector(p))

    def flat(top, x, y):
        return (top.matrix_world @ Vector((x, y, 0))).to_2d()

    bpy.context.view_layer.update()
    tops = {o.name: o for o in bpy.data.objects if o.parent is None}
    # the vocal mics at the front middle places: the model's own lead runs into the stand's base, so it goes; ours
    # leaves the mic's connector, hangs to the floor behind the stand, goes round the base and away to the wall box on
    # its side. Front middle right's route is the mirror of Front middle left's. Headphones hang on each stand.
    hp = pbr("headphones", (0.02, 0.02, 0.022), rough=0.45)
    pad = pbr("headphone_pad", (0.025, 0.024, 0.023), rough=0.7, sheen=0.5)
    def mic_leads(sid, mic):
        """The lead, and the headphones with theirs, of the microphone standing at a front middle place."""
        spot, side = sid + ".mic", -1 if sid == "v1" else 1
        wall = walls[side]
        m = -side                                         # +1 on the left (the route as drawn), -1 mirrored
        lw = lambda x, y, z: world(mic, x * m, y, z)
        lf = lambda x, y: flat(mic, x * m, y)
        for o in mic.children_recursive:
            if o.name.startswith("wire"):
                o.hide_render = o.hide_viewport = True
        n = Vector((0, 0.905, -0.425)).normalized()
        RS["PARENTS"].append(mic)
        mj = pedals.marker(RS, "mic_out", (0, 0.159, 1.476), n.to_track_quat("Z", "Y").to_euler())
        RS["PARENTS"].pop()
        # from the stand straight back up the middle of the floor to the box, never over the rugs; without a box, round
        # the base and away to the wall on its own side
        back = lambda pts: [(FB["x"] + side * x, y) for x, y in pts]
        pedals.lead(RS, "lead_mic", mj, centre["mic%d" % side],
                    [lw(0, 0.245, 1.3), lw(0.0, 0.275, 0.75), lw(0.0, 0.30, 0.3), lw(0.015, 0.36, 0.075), lf(0.03, 0.47)]
                    + back([(0.235, 3.48), (0.15, 3.85), (0.125, 4.3)]) + [floor_below(centre["mic%d" % side])],
                    kind_a="xlr", kind_b="xlr") if FB else pedals.lead(RS, "lead_mic", mj, wall["xlr1"],
                    [lw(0, 0.245, 1.3), lw(0.0, 0.275, 0.75), lw(0.01, 0.28, 0.25), lf(0.03, 0.3),
                     lf(0.26, 0.2), lf(0.34, -0.08), lf(0.12, -0.36), (2.4 * side, 2.62), (3.3 * side, 2.38), floor_below(wall["xlr1"])],
                    kind_a="xlr", kind_b="xlr")
        vx, vy = SP[spot]["pos"][:2]
        with group("headphones", (vx, vy, 0.98), (0, 0, radians(SP[spot].get("yaw", 0) + 90 * m))):
            torus(0.09, 0.011, (0, 0, 0), (radians(90), 0, 0), hp, seg=48, rseg=10)
            for sx in (-1, 1):
                cyl(0.045, 0.03, (sx * 0.095, 0, -0.06), (0, radians(90), 0), hp, seg=40, bev=0.008)
                cyl(0.04, 0.02, (sx * 0.075, 0, -0.06), (0, radians(90), 0), pad, seg=40, bev=0.008)
            cyl(0.004, 0.012, (0.1 * m, 0.0, -0.1), m=hp, seg=12)
            hj = pedals.marker(RS, "headphone_cord", (0.1 * m, 0.0, -0.106), (radians(180), 0, 0))
        bpy.data.objects[[o.name for o in bpy.data.objects if o.name.startswith("headphones") and o.parent is None][-1]]["station"] = sid
        pedals.lead(RS, "lead_headphones", hj, centre["phones%d" % side],
                    [lw(0.02, 0.11, 0.6), lw(0.045, 0.14, 0.27), lw(0.075, 0.20, 0.07), lf(0.10, 0.30)]
                    + back([(0.25, 3.25), (0.12, 3.62), (0.055, 4.2)]) + [floor_below(centre["phones%d" % side])],
                    r=0.0022, kind_a="none", kind_b="straight") if FB else pedals.lead(RS, "lead_headphones", hj, wall["phones"],
                    [lw(0.02, 0.11, 0.6), lw(0.05, 0.13, 0.2), lf(0.1, 0.25), lf(0.3, 0.13),
                     lf(0.37, -0.11), lf(0.16, -0.42), (2.4 * side, 2.56), (3.3 * side, 2.32), floor_below(wall["phones"])],
                    r=0.0022, kind_a="none", kind_b="straight")

    for sid in ("v1", "v2"):
        mic = tops.get(sid + ".mic_" + R["band"].get(sid + ".mic", ""))
        if mic:
            mic_leads(sid, mic)

    # the keyboard's output: a jack on its back panel, at the end nearest the back wall, to the stage box
    def keys_lead(keys):
        RS["PARENTS"].append(keys)
        cyl(0.008, 0.003, (0.5, 0.1325, 0.63), (radians(-90), 0, 0), chrome, seg=6)
        kj = pedals.marker(RS, "keys_out", (0.5, 0.135, 0.63), (radians(-90), 0, 0))
        RS["PARENTS"].pop()
        k0 = flat(keys, 0.5, 0.3)
        pedals.lead(RS, "lead_keys", kj, stage["s7"],
                    [world(keys, 0.5, 0.2, 0.4), k0, (k0.x - 0.08, k0.y + 0.55), (1.36, 7.28), (0.55, by - 0.32), floor_below(stage["s7"])])

    keys = tops.get("k1.keys_" + R["band"].get("k1.keys", ""))
    if keys:
        keys_lead(keys)

    # the overheads: each mic's lead taped along under its boom, down the pole, off the back of the riser to the box
    before = set(bpy.data.objects)
    rz = R["riser"]
    back_edge = rz["centre"][1] + rz["size"][1] / 2
    for k, f in enumerate([f for f in R["foreground"] if f["kind"] == "overhead"]):
        b, m = Vector(f["base"]), Vector(f["mic"])
        top = b + Vector((0, 0, f.get("pole", 1.75)))
        n = (top - m).normalized()
        oj = pedals.marker(RS, "overhead_%d" % k, tuple(m - Vector((0, 0, 0.024))), n.to_track_quat("Z", "Y").to_euler())
        under = lambda t, sag=0.0: tuple(m + (top - m) * t - Vector((0, 0, 0.022 + sag)))
        side = 1 if b.x < 0 else -1                        # the pole's side away from the kit
        pole = lambda z: (b.x + side * 0.02, b.y + 0.012, z)
        sock = stage["s%d" % (0 if b.x < 0 else 3)]
        sx = sock.matrix_world.translation.x
        pedals.lead(RS, "lead_overhead", oj, sock,
                    [under(0.35, 0.012), under(0.7, 0.012), under(0.95), pole(top.z - 0.1), pole(1.3), pole(0.75),
                     (b.x + side * 0.05, b.y + 0.06, b.z + 0.18), (b.x + side * 0.06, b.y + 0.1, None),
                     *([(b.x + side * 0.07, back_edge - 0.03, None), (b.x + side * 0.072, back_edge + 0.006, rz["size"][2] + 0.008),
                        (b.x + side * 0.075, back_edge + 0.045, rz["size"][2] * 0.5)] if b.z > 0.05 else []),          # (a stand on the riser; else along the floor)
                     (b.x + side * 0.08, back_edge + 0.14), (sx + (0.12 if b.x > 0 else -0.12), by - 0.3),
                     floor_below(sock)], kind_a="xlr", kind_b="xlr")

    # what the catalogue (art/stage_catalogue.py) needs to lay the same leads for one piece of gear at a time
    apply.parts = dict(mic_leads=mic_leads, keys_lead=keys_lead,
                       overheads=[o for o in bpy.data.objects if o not in before or o.name.startswith("oh.d1")])
    strip_logos()

    # a glass on a cork coaster on the riser, by the drummer's left foot (a study's dressing: the catalogue hides it)
    before = set(bpy.data.objects)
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
    apply.parts["dressing"] = [o for o in bpy.data.objects if o not in before]


# where the makers' names are painted on the downloaded guitars' colour maps: (material, map size, x0, y0, x1, y1),
# in pixels from the top left. Each area is filled with its own background colour wherever it differs from it.
# (material, picture size, x0, y0, x1, y1 from the top left, how): "all" replaces the whole area, "dark" and "light" only what
# is that much darker or lighter than the area's own middle colour; filled in along the grain, across or (", up") down the picture.
# The lettering is in the roughness and normal pictures too, so every picture of the material is cleared over the same pixels.
LOGOS = [("stratLow", 4096, 240, 2632, 420, 2700, "dark 0.10"),              # headstock: model name, country
         ("stratLow", 4096, 392, 2648, 570, 2752, "dark 0.10"),              # the maker's script
         ("NeckMaterial", 2048, 374, 1505, 436, 1788, "dark 0.10 up"),       # bass headstock: script and model name
         ("NeckMaterial", 2048, 216, 1658, 244, 1772, "dark 0.10 up"),       # the serial number on its back
         ("MainBake", 2048, 1552, 630, 1718, 952, "all"),                    # single-cutaway headstock: the maker's and model's names
         ("SmallbitsBake", 2048, 1610, 45, 1910, 182, "all"),                # its truss-rod cover
         ("SmallbitsBake", 2048, 800, 752, 858, 908, "all"),                 # the tuners' maker
         ("Material_003_1001", 4096, 1056, 3500, 1316, 3680, "all"),         # semi-hollow headstock: the maker's name
         ("Material_003_1001", 4096, 1106, 3220, 1236, 3424, "all"),         # and its inlay
         ("Material_003_1001", 4096, 34, 2950, 126, 3545, "all"),            # the plate by the tailpiece
         ("Material_003_1001", 4096, 3700, 3532, 3796, 3652, "all"),         # the label inside
         ("KeyboardMaterial", 2048, 500, 830, 538, 950, "all"),              # the keyboard's maker
         ("KeyboardMaterial", 2048, 1400, 705, 1492, 1048, "all"),           # and again, only embossed (normal map), on its back panel
         ("Material_003_1001", 4096, 400, 2560, 630, 2760, "all"),           # semi-hollow: country and serial number, back of the headstock
         ("Material", 2048, 1018, 16, 1130, 68, "light 0.10"),               # white bass: a name scratched on the headstock's back
         ("Material", 2048, 84, 208, 192, 254, "light 0.10")]                # and on its front


def strip_logos():
    done, mask = set(), {}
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
        if node.type != "TEX_IMAGE" or node.image is None:
            continue
        colour = node.image
        rest = [n.image for n in m.node_tree.nodes if n.type == "TEX_IMAGE" and n.image is not None and n.image != colour]
        for im in [colour] + rest:                         # the colour first: it says where the letters are
            if im.name in done:
                continue
            W, H = im.size
            px = np.empty(W * H * 4, np.float32)
            im.pixels.foreach_get(px)
            px = px.reshape(H, W, 4)
            top = px[::-1]                                # Blender's rows run from the bottom
            count = 0
            for L in spots:
                _, size, x0, y0, x1, y1, how = L
                if colour.size[0] != size:
                    continue
                k = W / size
                a = top[round(y0 * k):round(y1 * k), round(x0 * k):round(x1 * k), :3]
                if how == "all":
                    hit = np.ones(a.shape[:2], bool)
                    hit[:2], hit[-2:], hit[:, :2], hit[:, -2:] = False, False, False, False
                elif im is colour:
                    away = (a - np.median(a.reshape(-1, 3), axis=0)).sum(2)
                    hit = (away > float(how.split()[1])) if how.startswith("light") else (away < -float(how.split()[1]))
                    for _ in range(3 if size < 4096 else 5):                 # the soft edges too
                        g = hit.copy()
                        g[1:] |= hit[:-1]; g[:-1] |= hit[1:]; g[:, 1:] |= hit[:, :-1]; g[:, :-1] |= hit[:, 1:]
                        hit = g
                    mask[L] = hit
                else:
                    if L not in mask:
                        continue
                    h0 = mask[L]
                    hit = h0[(np.arange(a.shape[0]) * h0.shape[0] // a.shape[0])][:, (np.arange(a.shape[1]) * h0.shape[1] // a.shape[1])]
                b, h = (a.transpose(1, 0, 2), hit.T) if how.endswith("up") else (a, hit)
                grain = np.random.default_rng(3).normal(0, 0.006 if im is colour else 0.0, b.shape[:2] + (1,))
                good = b[~h]
                for r in range(b.shape[0]):
                    ok = np.flatnonzero(~h[r])
                    bad = np.flatnonzero(h[r])
                    if len(bad):
                        for c in range(3):
                            b[r, bad, c] = np.interp(bad, ok, b[r, ok, c]) if len(ok) else np.median(good[:, c])
                        b[r, bad] = (b[r, bad] + grain[r, bad]).clip(0, 1)
                count += int(hit.sum())
            done.add(im.name)
            if count:
                im.pixels.foreach_set(px.ravel())
                im.update()
                print("LOGO: cleared %d px in %s (%s)" % (count, im.name, base))


def per_view(scene, cam, v, focus=(0.0, 6.0, 0.9), fstop=4.5):
    """Depth of field focused on the kit (or on the view's own "focus" point), at the given f-stop."""
    d = cam.data
    d.dof.use_dof = True
    d.dof.aperture_fstop = v.get("fstop", fstop)
    target = Vector(v.get("focus", focus))
    fwd = Vector((0, 0, -1))
    fwd.rotate(cam.rotation_euler)
    d.dof.focus_distance = max(0.3, (target - Vector(cam.location)).dot(fwd))

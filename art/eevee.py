"""Real-time look test (2026-12-09): the study room in Blender's Eevee (3.6), as a rough stand-in for what a live 3D
engine can reach with our room, gear and materials. Opt-in from art/stage_study.py (LIVEROOM_EEVEE=1); the pictures
get an "_eevee" suffix. Not part of any catalogue.

What it does, as a game engine would: soft shadows and contact shadows on every lamp, screen-space reflections and
ambient occlusion, and baked light: one irradiance volume over the whole room (diffuse bounce) and reflection cubemaps
(one for the room, one per arm of the horseshoe, one over the kit). The bake is static: it is right for the room as
built and wrong for gear that moves or is swapped afterwards.
"""
import bpy, time
from math import radians


def probe(kind, name, loc, scale, **kw):
    bpy.ops.object.lightprobe_add(type=kind, location=loc)
    o = bpy.context.active_object
    o.name = name
    o.scale = scale
    for k, v in kw.items():
        setattr(o.data, k, v)
    return o


def setup(scene, R, samples=64):
    """Switch the scene to Eevee, add the probes, bake. Returns the bake time in seconds."""
    scene.render.engine = "BLENDER_EEVEE"
    ee = scene.eevee
    ee.taa_render_samples = samples
    ee.use_soft_shadows = True
    ee.shadow_cube_size = "2048"
    ee.shadow_cascade_size = "4096"
    ee.use_shadow_high_bitdepth = True
    ee.light_threshold = 0.005
    ee.use_ssr = True
    ee.use_ssr_refraction = True
    ee.use_ssr_halfres = False
    ee.ssr_thickness = 0.1
    ee.ssr_max_roughness = 0.6
    ee.use_gtao = True
    ee.gtao_distance = 0.6
    ee.gtao_factor = 1.0
    ee.use_bloom = False
    ee.gi_diffuse_bounces = 3
    ee.gi_cubemap_resolution = "512"
    ee.gi_visibility_resolution = "16"
    ee.gi_irradiance_smoothing = 0.1
    ee.gi_filter_quality = 2.0
    for o in scene.objects:
        if o.type == "LIGHT":
            o.data.use_shadow = True
            o.data.use_contact_shadow = True
            o.data.contact_shadow_distance = 0.15
            o.data.contact_shadow_thickness = 0.02
            o.data.shadow_buffer_bias = 0.02
    for m in bpy.data.materials:                        # glass and the drink: Eevee needs blend modes for see-through
        if m.use_nodes and any(n.type == "BSDF_PRINCIPLED" and n.inputs["Transmission"].default_value > 0.5 for n in m.node_tree.nodes):
            m.blend_method = "BLEND"
            m.use_screen_refraction = True
            m.show_transparent_back = False
    rm = R["room"]
    uf = rm["usableFloor"]
    cx, cy = (uf["x"][0] + uf["x"][1]) / 2, (uf["y"][0] + uf["y"][1]) / 2
    hx, hy = (uf["x"][1] - uf["x"][0]) / 2 + 0.1, (uf["y"][1] - uf["y"][0]) / 2 + 0.1
    hz = rm["height"] / 2
    probe("GRID", "irradiance_room", (cx, cy, hz), (hx, hy, hz - 0.02),
          grid_resolution_x=14, grid_resolution_y=15, grid_resolution_z=7, falloff=0.5)
    probe("CUBEMAP", "cubemap_room", (cx, cy, 1.6), (1, 1, 1), influence_distance=7.5, falloff=0.3)
    for x in (-2.7, 2.7):                                # each arm of the horseshoe: the rugs and the rigs
        probe("CUBEMAP", "cubemap_arm", (x, 4.3, 1.1), (1, 1, 1), influence_distance=2.6, falloff=0.4)
    rz = R["riser"]
    probe("CUBEMAP", "cubemap_kit", (rz["centre"][0], rz["centre"][1] - 0.4, 1.3), (1, 1, 1), influence_distance=1.8, falloff=0.4)
    bpy.context.view_layer.update()
    t = time.time()
    bpy.ops.scene.light_cache_bake()
    return time.time() - t

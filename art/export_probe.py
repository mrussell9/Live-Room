"""What exporting the study's room and gear to a live 3D engine would take (2026-12-09). Opt-in from art/stage_study.py
(LIVEROOM_EXPORT_TEST=<out dir>, with LIVEROOM_STUDY_BUILD_ONLY=1). Uses only what ships with Blender 3.6: its glTF 2.0
exporter (io_scene_gltf2) and its built-in USD exporter. Nothing is installed.

    1. stats.json: for every top-level piece (room parts by kind, each piece of gear, each board): triangles, objects,
       materials, which materials are procedural (node textures an engine cannot read: they would need baking to
       image maps), which use image maps and how big those are.
    2. One amp and one pedal exported as GLB (glTF binary) and USDC, then the GLB read back into a clean scene and
       rendered beside the original under the same light, so what the exporter keeps and drops can be seen.
"""
import bpy, os, json, time
from mathutils import Vector

PROCEDURAL = {"TEX_NOISE", "TEX_VORONOI", "TEX_WAVE", "TEX_MUSGRAVE", "TEX_GRADIENT", "TEX_BRICK", "TEX_CHECKER",
              "TEX_MAGIC", "TEX_WHITE_NOISE", "AMBIENT_OCCLUSION", "BEVEL", "GEOMETRY", "LAYER_WEIGHT", "FRESNEL",
              "NEW_GEOMETRY", "TEX_COORD", "ATTRIBUTE", "VERTEX_COLOR", "WIREFRAME"}


def tris(objs, dg):
    n = 0
    for o in objs:
        if o.type not in ("MESH", "CURVE") or o.hide_render:
            continue
        ev = o.evaluated_get(dg)
        try:
            me = ev.to_mesh()
        except RuntimeError:
            continue
        if me is None:
            continue
        me.calc_loop_triangles()
        n += len(me.loop_triangles)
        ev.to_mesh_clear()
    return n


def mat_info(m):
    if not m or not m.use_nodes:
        return {"kind": "plain"}
    kinds = {n.type for n in m.node_tree.nodes}
    imgs = [n.image for n in m.node_tree.nodes if n.type == "TEX_IMAGE" and n.image]
    box = any(n.type == "TEX_IMAGE" and n.projection == "BOX" for n in m.node_tree.nodes)
    proc = sorted(kinds & PROCEDURAL)
    simple = kinds <= {"BSDF_PRINCIPLED", "OUTPUT_MATERIAL", "TEX_IMAGE", "NORMAL_MAP", "MAPPING", "UVMAP", "SEPRGB",
                       "SEPARATE_COLOR", "TEX_COORD"} and not box
    return {"kind": "plain" if kinds <= {"BSDF_PRINCIPLED", "OUTPUT_MATERIAL"} else ("image maps (exports)" if simple else "needs baking"),
            "procedural": proc, "boxProjected": box, "nodes": len(m.node_tree.nodes),
            "images": [[i.name, i.size[0], i.size[1]] for i in imgs]}


def stats(scene):
    dg = bpy.context.evaluated_depsgraph_get()
    tops = [o for o in scene.objects if o.parent is None]
    groups = {}
    for o in tops:
        objs = [o] + list(o.children_recursive)
        if o.get("role") or o.name.startswith(("wall", "floor", "ceiling", "slat", "panel", "cloud", "qrd", "riser", "rug", "dado", "trap", "track", "sconce", "downlight")):
            key = "room"
        elif o.name.startswith("lead") or o.name.startswith("patch"):
            key = "leads"
        else:
            key = o.name
        groups.setdefault(key, []).extend(objs)
    out = {}
    for k, objs in groups.items():
        mats = {}
        for o in objs:
            for sl in getattr(o, "material_slots", []):
                if sl.material:
                    mats[sl.material.name] = mat_info(sl.material)
        t = tris(objs, dg)
        if t:
            out[k] = {"triangles": t, "objects": len(objs), "materials": len(mats),
                      "needBaking": sorted(n for n, i in mats.items() if i["kind"] == "needs baking"),
                      "imageMaps": sorted({"%s %dx%d" % (im[0], im[1], im[2]) for i in mats.values() for im in i.get("images", [])})}
    return out


def export_pair(scene, amp_top, pedal_top, out):
    """The amp and the pedal as GLB and USDC; the GLB read back and rendered beside the originals."""
    keep = [amp_top] + list(amp_top.children_recursive) + [pedal_top] + list(pedal_top.children_recursive)
    res = {}
    for name, top in (("amp", amp_top), ("pedal", pedal_top)):
        bpy.ops.object.select_all(action="DESELECT")
        for o in [top] + list(top.children_recursive):
            o.hide_set(False)
            o.select_set(True)
        bpy.context.view_layer.objects.active = top
        t = time.time()
        glb = os.path.join(out, name + ".glb")
        bpy.ops.export_scene.gltf(filepath=glb, export_format="GLB", use_selection=True, export_apply=True,
                                  export_yup=True, export_image_format="AUTO", export_materials="EXPORT")
        res[name + ".glb"] = {"bytes": os.path.getsize(glb), "seconds": round(time.time() - t, 1)}
        usd = os.path.join(out, name + ".usdc")
        try:
            t = time.time()
            bpy.ops.wm.usd_export(filepath=usd, selected_objects_only=True, export_materials=True, generate_preview_surface=True,
                                  export_textures=True, overwrite_textures=True, relative_paths=True)
            res[name + ".usdc"] = {"bytes": os.path.getsize(usd), "seconds": round(time.time() - t, 1)}
        except Exception as e:                   # noqa: BLE001 (report what the build lacks)
            res[name + ".usdc"] = {"error": str(e)[:300]}

    # read the GLBs back into a clean scene, set them beside the originals and render both under one light
    sc = bpy.data.scenes.new("export_probe")
    for o in keep:
        sc.collection.objects.link(o)
    before = set(bpy.data.objects)
    layer = sc.view_layers[0]
    with bpy.context.temp_override(scene=sc, view_layer=layer):
        for name in ("amp", "pedal"):
            bpy.ops.import_scene.gltf(filepath=os.path.join(out, name + ".glb"))
    imported = [o for o in bpy.data.objects if o not in before]
    for o in imported:
        if o.parent is None:
            o.location.x += 1.0                  # the copy read back stands 1 m to the right of the original
    for o in imported:
        if o.name not in sc.collection.objects and not any(o.name in c.objects for c in sc.collection.children_recursive):
            sc.collection.objects.link(o)
    # frame: the amp and its copy, the pedal and its copy in front of them
    pts = [o.matrix_world @ Vector(c) for o in keep + imported if o.type == "MESH" for c in o.bound_box]
    lo = Vector((min(p.x for p in pts), min(p.y for p in pts), min(p.z for p in pts)))
    hi = Vector((max(p.x for p in pts), max(p.y for p in pts), max(p.z for p in pts)))
    a, b = amp_top.matrix_world.translation, pedal_top.matrix_world.translation
    mid = Vector(((a.x + b.x) / 2 + 0.5, (a.y + b.y) / 2, 0.45))           # between the originals and their copies
    cam = bpy.data.objects.new("probe_cam", bpy.data.cameras.new("probe_cam"))
    sc.collection.objects.link(cam)
    span = max(abs(a.x - b.x) + 1.9, abs(a.y - b.y) + 1.0)
    cam.location = mid + Vector((0, -1.1 * span, 0.55 * span))
    cam.rotation_euler = (Vector(mid) - cam.location).to_track_quat("-Z", "Y").to_euler()
    cam.data.lens = 35
    sc.camera = cam
    for k, (loc, e) in enumerate((((mid.x - 1.5, mid.y - 2.0, mid.z + 2.0), 300), ((mid.x + 2.0, mid.y - 1.0, mid.z + 1.5), 150))):
        ld = bpy.data.lights.new("probe_light%d" % k, "AREA")
        ld.energy, ld.size = e, 1.0
        lo_ = bpy.data.objects.new("probe_light%d" % k, ld)
        lo_.location = loc
        lo_.rotation_euler = (Vector(mid) - Vector(loc)).to_track_quat("-Z", "Y").to_euler()
        sc.collection.objects.link(lo_)
    fl = bpy.data.objects.new("probe_floor", bpy.data.meshes.new("probe_floor"))
    import bmesh
    bm = bmesh.new()
    bmesh.ops.create_grid(bm, x_segments=1, y_segments=1, size=6)
    bm.to_mesh(fl.data)
    fl.location = (mid.x, mid.y, 0.0)
    fl.data.materials.append(bpy.data.materials.get("probe_grey") or bpy.data.materials.new("probe_grey"))
    sc.collection.objects.link(fl)
    w = bpy.data.worlds.new("probe_world")
    w.color = (0.05, 0.05, 0.05)
    sc.world = w
    sc.render.engine = "BLENDER_EEVEE"
    sc.eevee.taa_render_samples = 32
    sc.eevee.use_soft_shadows = True
    sc.eevee.use_ssr = True
    sc.eevee.use_gtao = True
    sc.view_settings.view_transform = "Filmic"
    sc.render.resolution_x, sc.render.resolution_y = 1600, 900
    sc.render.filepath = os.path.join(out, "original_left_glb_right.png")
    with bpy.context.temp_override(scene=sc):
        bpy.ops.render.render(write_still=True, scene=sc.name)
    res["imported"] = {"objects": len(imported), "materials": sorted({sl.material.name for o in imported for sl in getattr(o, "material_slots", []) if sl.material})}
    return res


def run(scene, out, amp_name, pedal_board):
    os.makedirs(out, exist_ok=True)
    report = {"stats": stats(scene)}
    tops = {o.name: o for o in scene.objects if o.parent is None}
    amp = tops[amp_name]
    board = tops[pedal_board]
    pedal = [o for o in board.children_recursive if o.name.startswith("pedal") and not o.name.startswith(("pedals", "pedalboard")) and o.type == "EMPTY"][0]
    mw = pedal.matrix_world.copy()
    pedal.parent = None                        # export it on its own, where it lies
    pedal.matrix_world = mw
    report["export"] = export_pair(scene, amp, pedal, out)
    json.dump(report, open(os.path.join(out, "export_report.json"), "w"), indent=1)
    print("EXPORT PROBE: %s" % json.dumps(report["export"]), flush=True)

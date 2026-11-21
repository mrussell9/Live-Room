"""Imports each downloaded model, prints its size/orientation and renders a thumbnail.

    blender -b -P art/inspect_models.py -- <output folder> <model.glb> ...
"""
import bpy, sys, os
from mathutils import Vector

args = sys.argv[sys.argv.index("--") + 1:]
out_dir, files = args[0], args[1:]

for path in files:
    bpy.ops.wm.read_factory_settings(use_empty=True)
    bpy.ops.import_scene.gltf(filepath=path)
    scene = bpy.context.scene
    meshes = [o for o in scene.objects if o.type == "MESH"]
    lo, hi = Vector((1e9,) * 3), Vector((-1e9,) * 3)
    tris = 0
    for o in meshes:
        tris += sum(len(p.vertices) - 2 for p in o.data.polygons)
        for c in o.bound_box:
            w = o.matrix_world @ Vector(c)
            lo = Vector(map(min, lo, w)); hi = Vector(map(max, hi, w))
    size, centre = hi - lo, (hi + lo) / 2
    name = os.path.splitext(os.path.basename(path))[0]
    print("INFO %s objects=%d tris=%d materials=%d size=(%.3f, %.3f, %.3f) min=(%.3f, %.3f, %.3f)"
          % (name, len(meshes), tris, len(bpy.data.materials), *size, *lo))
    print("NAMES %s %s" % (name, ", ".join(sorted(o.name for o in meshes))[:600]))

    cam_data = bpy.data.cameras.new("cam"); cam = bpy.data.objects.new("cam", cam_data); scene.collection.objects.link(cam)
    d = Vector((0.55, -1.0, 0.45)).normalized()
    cam.location = centre + d * max(size) * 2.3
    cam.rotation_euler = (-d).to_track_quat("-Z", "Y").to_euler()
    cam_data.clip_end = 10000; cam_data.clip_start = max(size) * 0.01
    scene.camera = cam
    sun = bpy.data.objects.new("sun", bpy.data.lights.new("sun", "SUN")); sun.data.energy = 3
    sun.rotation_euler = (0.9, 0.2, 0.6); scene.collection.objects.link(sun)
    world = bpy.data.worlds.new("w"); world.use_nodes = True
    world.node_tree.nodes["Background"].inputs["Color"].default_value = (0.35, 0.35, 0.35, 1); scene.world = world
    scene.render.engine = "CYCLES"; scene.cycles.samples = 24; scene.cycles.use_denoising = True
    prefs = bpy.context.preferences.addons["cycles"].preferences; prefs.compute_device_type = "METAL"; prefs.get_devices()
    for dev in prefs.devices: dev.use = dev.type == "METAL"
    scene.cycles.device = "GPU"
    scene.render.resolution_x = scene.render.resolution_y = 420
    scene.render.filepath = os.path.join(out_dir, name + ".png")
    bpy.ops.render.render(write_still=True)

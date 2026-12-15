"""The built-in amp (Neural Amp Modeler) as it stands in the equipment room: the head on its cab exactly as the Amp page
draws them (art/amp_page.py's head(), cab() and knob(), its materials, cloths and knob styles), for the catalogue items
nam_<head>_<cab> (heads plain, bright, dark, bass; cabs 1x12, 2x12, 4x12, 4x10).

    import nam_amp; nam_amp.stack(RS, "bright", "4x12")     # at the current group, front toward -Y, on the floor

The models are art/amp_page.py's own code, not a copy: its part from the imports up to the page's set (the stage, its
lights and camera, which the room does not use) is run here with the room's RS, so group(), pbr() and the materials are
the room's. As on the Amp page the cab is always the plain look's (black covering, thin salt-and-pepper cloth) and the
head stands 14 mm above it, 10 mm back; the knobs at 5, the ON lamp off. The page's finish() (deeper grain on coverings
and cloths) is applied only to this amp's own materials, so nothing else in the room changes.
Imports bpy: a build tool in art/, never part of the app.
"""
import bpy, os, sys, math, json, time, subprocess
import numpy as np
from math import radians, pi, cos, sin
from mathutils import Vector

HERE = os.path.dirname(os.path.abspath(__file__))
START = "import amp_shapes as A"
END = "# ----------------------------------------------------------------------------- the set: a dark stage"
PAGE = None


def page(RS):
    """art/amp_page.py's models, bound to RS (once)."""
    global PAGE
    if PAGE is None:
        src = open(os.path.join(HERE, "amp_page.py")).read()
        assert src.count(START) == 1 and src.count(END) == 1, "art/amp_page.py's markers moved"
        part = src[src.index(START):src.index(END)]
        from bpy_extras.object_utils import world_to_camera_view
        PAGE = dict(__name__="amp_page_models", __file__=os.path.join(HERE, "amp_page.py"), bpy=bpy, sys=sys, os=os, math=math, json=json,
                    time=time, subprocess=subprocess, np=np, radians=radians, pi=pi, cos=cos, sin=sin, Vector=Vector,
                    world_to_camera_view=world_to_camera_view, HERE=HERE, RS=RS)
        if HERE not in sys.path:
            sys.path.insert(0, HERE)
        exec(compile(part, PAGE["__file__"], "exec"), PAGE)
    return PAGE


def finish(objs):
    """amp_page.finish(), on this amp's materials only: a shared one (the strap's leather) is copied for the amp first."""
    for o in objs:
        for slot in getattr(o, "material_slots", []):
            m = slot.material
            if m is None or not m.use_nodes:
                continue
            want = 2.6 if ("tolex" in m.name or "leather" in m.name) else 1.6 if "cloth" in m.name else None
            if want is None or not any(n.type == "NORMAL_MAP" for n in m.node_tree.nodes):
                continue
            if not m.name.startswith(("amp2_page_", "nam_")):
                name = "nam_" + m.name
                slot.material = bpy.data.materials.get(name) or m.copy()
                slot.material.name = name
                m = slot.material
            for n in m.node_tree.nodes:
                if n.type == "NORMAL_MAP":
                    n.inputs["Strength"].default_value = want


def stack(RS, look, kind):
    P = page(RS)
    A, Shapes = P["A"], P["Shapes"]
    before = set(bpy.data.objects)
    b, S = A.Build(A.Scene(RS)), Shapes(RS)
    P["brushed"](S)
    bulb = P["special_materials"]()
    bulb.node_tree.nodes["Principled BSDF"].inputs["Emission Strength"].default_value = 0.0    # the ON lamp off
    with RS["group"]("nam_" + look + "_" + kind):
        c = P["cab"](b, kind, "plain")
        with RS["group"]("head_on", (0, -.01, c["h"] + .014)):
            hd = P["head"](b, look)
            style = P["HEADS"][look]["knob"]
            for i, x in enumerate(P["KNOB_X"]):
                P["knob"](S, "pageknob%d" % i, (x, hd["y"], hd["zc"]), (radians(90), 0, 0), style)
    bpy.context.view_layer.update()
    finish([o for o in bpy.data.objects if o not in before])

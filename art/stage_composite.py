"""Composites the proof's layers the way the app will, and compares the result with the truth renders.

    /Applications/Blender.app/Contents/Resources/3.6/python/bin/python3.10 art/stage_composite.py <proof dir>

(Plain Python with numpy, which Blender's own Python has; no bpy, no Pillow.) Reads <proof dir>/stage.json and
the files art/render_stage.py wrote. The order is the plan's (section 2.5): the plate, every shadow (black with
the layer as alpha: an exact multiply for a grey shadow), then every beauty from far to near, all on 8-bit
display values. Writes, for each shadow method (ratio, catcher):

    composite_<method>.png          the whole room, composited
    compare_<method>.png            per spot, side by side: composite | truth | difference x4
and truth_full.png (the plate with each spot's truth render pasted in), report.json.
"""
import json, os, sys, time, resource
import numpy as np

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import pngio

D = os.path.abspath(sys.argv[1])
stage = json.load(open(os.path.join(D, "stage.json")))
W, H = stage["master"]
spots = {s["id"]: s for s in stage["spots"]}

t = time.time()
plate = pngio.read(os.path.join(D, "plate.png"))
layers = []
for spot_id, items in stage["layers"].items():
    for item, info in items.items():
        base = os.path.join(D, "layers", spot_id.split(".")[0], spot_id.split(".")[1] + "." + item)
        layers.append(dict(spot=spot_id, item=item, order=spots[spot_id]["order"], box=info["box"], shadowBox=info["shadowBox"],
                           beauty=pngio.read(base + ".png"),
                           shadow={"ratio": pngio.read(base + ".shadow.png"), "catcher": pngio.read(base + ".shadow_catcher.png")}))
decode_seconds = time.time() - t


def composite(method):
    out = plate.astype(np.float32)
    for L in layers:                                                        # every shadow, before any item
        x, y, w, h = L["shadowBox"]
        out[y:y + h, x:x + w] *= (1.0 - L["shadow"][method].astype(np.float32) / 255.0)[..., None]
    for L in sorted(layers, key=lambda L: L["order"]):                     # every beauty, far to near
        x, y, w, h = L["box"]
        b = L["beauty"].astype(np.float32)
        a = b[..., 3:] / 255.0
        out[y:y + h, x:x + w] = b[..., :3] * a + out[y:y + h, x:x + w] * (1.0 - a)
    return np.clip(np.round(out), 0, 255).astype(np.uint8)


truth_full = plate.copy()
for name, info in stage["truth"].items():
    x, y, w, h = info["box"]
    truth_full[y:y + h, x:x + w] = pngio.read(os.path.join(D, "truth", name + ".png"))
pngio.write(os.path.join(D, "truth_full.png"), truth_full)


def stats(d):
    d = d.astype(np.float32)
    return {"mean": round(float(d.mean()), 2), "p99": round(float(np.percentile(d, 99)), 1), "max": int(d.max()),
            "over8": round(float((d > 8).mean() * 100), 2)}


def item_mask(name, box):
    """Inside a spot's truth box: True where a beauty layer is more than half opaque."""
    x0, y0, w0, h0 = box
    m = np.zeros((h0, w0), dtype=bool)
    for L in layers:
        if L["spot"].startswith(name + "."):
            x, y, w, h = L["box"]
            m[y - y0:y - y0 + h, x - x0:x - x0 + w] |= L["beauty"][..., 3] > 127
    return m


report = {"decodeSeconds": round(decode_seconds, 3), "master": [W, H], "methods": {}}
for method in ("ratio", "catcher"):
    t = time.time()
    comp = composite(method)
    seconds = time.time() - t
    pngio.write(os.path.join(D, "composite_%s.png" % method), comp, level=6)
    rows, result = [], {"compositeSeconds": round(seconds, 3)}
    for name, info in stage["truth"].items():
        x, y, w, h = info["box"]
        c, tr = comp[y:y + h, x:x + w], truth_full[y:y + h, x:x + w]
        diff = np.abs(c.astype(np.int16) - tr.astype(np.int16)).max(axis=2)
        empty = pngio.read(os.path.join(D, "truth", name + ".empty.png"))
        noise = np.abs(empty.astype(np.int16) - plate[y:y + h, x:x + w].astype(np.int16)).max(axis=2)
        items = item_mask(name, info["box"])
        result[name] = {"all": stats(diff), "items": stats(diff[items]), "aroundItems": stats(diff[~items]),
                        "noiseFloor": stats(noise)}
        rows.append(np.concatenate([c, tr, np.clip(diff * 4, 0, 255).astype(np.uint8)[..., None].repeat(3, axis=2)], axis=1))
    width = max(r.shape[1] for r in rows)
    sheet = np.concatenate([np.pad(r, ((0, 8), (0, width - r.shape[1]), (0, 0)), constant_values=40) for r in rows], axis=0)
    pngio.write(os.path.join(D, "compare_%s.png" % method), sheet, level=6)
    report["methods"][method] = result

# a point on each item's thinnest part for click checks in the app: the lowest opaque pixel (a stand's foot), master pixels
report["probes"] = {}
for L in layers:
    a = L["beauty"][..., 3] > 127
    y = int(np.nonzero(a.any(axis=1))[0].max())
    x = int(np.nonzero(a[y])[0].min())
    report["probes"]["%s/%s" % (L["spot"], L["item"])] = [L["box"][0] + x + 0.5, L["box"][1] + y + 0.5]

report["peakRSSMB"] = round(resource.getrusage(resource.RUSAGE_SELF).ru_maxrss / 1048576, 1)
json.dump(report, open(os.path.join(D, "report.json"), "w"), indent=1)
print(json.dumps(report, indent=1))

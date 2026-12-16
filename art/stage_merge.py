"""New spots into a copy of a shipped catalogue, lifted as the shipped one was (docs/rooms-plan.md step A3: the Big room's
storage area and stools, rendered as new layers against the shipped catalogue's master, never a new plate).

    /Applications/Blender.app/Contents/MacOS/Blender -b --factory-startup -P art/stage_merge.py -- \
        <raw dir> <master dir> <curves.json> <shipped catalogue> <out dir>

<raw dir>: art/stage_catalogue.py's run of the new spots (its stage.json: spots with their solved draw orders, layers).
<master dir>: the raw catalogue the shipped one was lifted from (its plate16.png: what each shadow darkens).
<curves.json>: the room's view raw and at the shipped catalogue's lift (art/floor_pedals.py's "curves" job).
<out dir>: made a copy of <shipped catalogue> (only what is not there yet, or has changed, is copied), then given the
new spots: every layer of a spot the shipped catalogue does not have, its beauty lifted (art/brighten.py's f, as a
table), its shadow lifted over the unlifted plate (s' = 1 - lum f(P (1 - s)) / lum f(P)), its hit mask as it is; and in
stage.json the spots (their orders from the raw run, which kept the shipped spots' own) and the layers. Nothing of the
shipped catalogue is changed: its files are copied byte for byte and its spots keep their orders (checked).
bpy only to read Blender's 16-bit plate; the rest is numpy. A build tool in art/, never part of the app.
"""
import bpy, sys, os, json, shutil, filecmp
import numpy as np

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import pngio

RAW, MASTER, CURVES, SHIP, OUT = [os.path.abspath(a) for a in sys.argv[sys.argv.index("--") + 1:][:5]]
LUM = np.array([.2126, .7152, .0722])
CV = json.load(open(CURVES))
XR, YR = np.array(CV["raw"]["x"]), np.array(CV["raw"]["y"])
XB, YB = np.array(CV["bright"]["x"]), np.array(CV["bright"]["y"])
_u, _i = np.unique(YR, return_index=True)
LIFT_X, LIFT_Y = _u, YB[_i]
LUT8 = np.interp(np.arange(256) / 255.0, LIFT_X, LIFT_Y)


def u8(a):
    return np.clip(np.round(a * 255.0), 0, 255).astype(np.uint8)


def read16(path):
    im = bpy.data.images.load(path)
    im.colorspace_settings.name = "Non-Color"
    w, h = im.size
    a = np.empty(w * h * 4, np.float32)
    im.pixels.foreach_get(a)
    bpy.data.images.remove(im)
    return a.reshape(h, w, 4)[::-1, :, :3].copy()


# ----------------------------------------------------------------------------- the copy of the shipped catalogue
copied = 0
for root, dirs, files in os.walk(SHIP):
    rel = os.path.relpath(root, SHIP)
    os.makedirs(os.path.join(OUT, rel), exist_ok=True)
    for f in files:
        src, dst = os.path.join(root, f), os.path.join(OUT, rel, f)
        if f == "stage.json" and rel == ".":
            continue
        if not os.path.exists(dst) or not filecmp.cmp(src, dst, shallow=False):
            shutil.copyfile(src, dst)
            copied += 1
S = json.load(open(os.path.join(SHIP, "stage.json")))
A = json.load(open(os.path.join(RAW, "stage.json")))
assert S["master"] == A["master"] and S["safe"] == A["safe"], "another master or safe frame"
have = {s["id"]: s for s in S["spots"]}
raw_spots = {s["id"]: s for s in A["spots"]}
for sid, s in have.items():                    # the raw run kept every shipped spot's own order
    if sid in raw_spots:
        assert raw_spots[sid]["order"] == s["order"], (sid, raw_spots[sid]["order"], s["order"])
new_spots = [s for s in A["spots"] if s["id"] not in have and s["id"] in A["layers"]]
orders = {s["order"] for s in S["spots"]}
for s in new_spots:
    assert s["order"] not in orders, "two spots share a draw order: %s" % s["id"]
    orders.add(s["order"])

# ----------------------------------------------------------------------------- the new layers, lifted
P16 = read16(os.path.join(MASTER, "plate16.png"))
FP16 = np.interp(P16, LIFT_X, LIFT_Y)
n_files = n_bytes = 0
for s in new_spots:
    sid = s["id"]
    os.makedirs(os.path.join(OUT, "layers", sid), exist_ok=True)
    for item, v in A["layers"][sid].items():
        src, dst = os.path.join(RAW, "layers", sid, item), os.path.join(OUT, "layers", sid, item)
        b = pngio.read(src + ".png")
        pngio.write(dst + ".png", np.dstack([u8(LUT8[b[..., :3]]), b[..., 3]]))
        sh = pngio.read(src + ".shadow.png").astype(np.float64) / 255
        x, y, w, h = v["shadowBox"]
        assert sh.shape == (h, w), (sid, item, sh.shape, v["shadowBox"])
        lifted = 1.0 - (np.interp(P16[y:y + h, x:x + w] * (1 - sh)[..., None], LIFT_X, LIFT_Y) * LUM).sum(-1) / np.maximum((FP16[y:y + h, x:x + w] * LUM).sum(-1), 1e-5)
        pngio.write(dst + ".shadow.png", u8(np.clip(lifted, 0, 1)))
        files = [".png", ".shadow.png"]
        if os.path.exists(src + ".hit.png"):
            shutil.copyfile(src + ".hit.png", dst + ".hit.png")
            files.append(".hit.png")
        n_files += len(files)
        n_bytes += sum(os.path.getsize(dst + e) for e in files)
    S["spots"].append(s)
    S["layers"][sid] = A["layers"][sid]
S["spots"].sort(key=lambda s: s["order"])
S["note_a3"] = "A3: %s added by art/stage_merge.py from %s" % (", ".join(s["id"] for s in new_spots), os.path.relpath(RAW, os.path.dirname(HERE)))
json.dump(S, open(os.path.join(OUT, "stage.json.new"), "w"), indent=1)
os.replace(os.path.join(OUT, "stage.json.new"), os.path.join(OUT, "stage.json"))
print("MERGED into %s: %d shipped files copied, %d new spots, %d new files, %.2f MB" % (OUT, copied, len(new_spots), n_files, n_bytes / 1e6), flush=True)

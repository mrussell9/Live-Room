"""A brighter copy of a finished catalogue, without rendering it again (owner, 2026-12-11: "a bit brighter everywhere").

    /Applications/Blender.app/Contents/MacOS/Blender -b --factory-startup -P art/brighten.py -- <catalogue> <out dir> <stops> [study|equipment]

Why it is the same as rendering again with the scene's exposure raised: the pictures are Filmic, Medium High Contrast,
and in Blender 3.6 that view is a curve applied to each colour channel on its own. So raising the exposure by `stops`
maps every displayed value y to f(y) = view(2^stops * view^-1(y)), the same for every pixel and channel. f is read
here from Blender itself (a grey ramp saved at exposure 0 and at `stops`), and checked on random warm colours.

What changes, file by file:
    plate.png, plate@75.png   f of the 16-bit plate (plate16.png), then 8 bits; the 75% one scaled as the catalogue does
    layers/*/*.png            f of each beauty's straight colour; alpha as it was
    layers/*/*.shadow.png     the app multiplies the room by (1 - s). After the lift the room is f(P), and what was P(1 - s)
                              must become f(P(1 - s)): so s' = 1 - lum f(P(1 - s)) / lum f(P), with P the unlifted plate
                              under the shadow
    cutouts/*.png             copied unchanged: the sidebar's small pictures are lit on their own, not by the room
    truth/                    f of each whole-room render, beside the lifted layers put together the app's way, and the
                              difference: the check that the lift and the compositing still agree
    hit masks, floor patches, stage.json, credits.json: copied unchanged (stage.json gains "exposure": stops)
    *.paint.png               the floor pedals' paint layers (art/floor_pedals.py): copied unchanged, the app lifts them
                              with stage.json "pedals" tint (docs/room-pedals-plan.md section 6)
The input catalogue is not touched: it stays the master that new layers are rendered against (its bare room and plate).
"""
import bpy, sys, os, json, shutil
import numpy as np

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import pngio

argv = sys.argv[sys.argv.index("--") + 1:]
SRC, OUT, STOPS = argv[0], argv[1], float(argv[2])
ROOM = argv[3] if len(argv) > 3 else "study"
TMP = os.path.join(OUT, "tmp")
os.makedirs(TMP, exist_ok=True)


# ----------------------------------------------------------------------------- the curve, from Blender's own view
def view_curve(stops):
    """Displayed value at exposure 0 and at `stops` for the same linear grey ramp, and the worst error of applying the
    grey curve per channel to random warm colours (in 1/255)."""
    sc = bpy.context.scene
    vs = sc.view_settings
    vs.view_transform, vs.look = "Filmic", "Medium High Contrast"
    sc.display_settings.display_device = "sRGB"
    st = sc.render.image_settings
    st.file_format, st.color_depth, st.color_mode = "PNG", "16", "RGB"
    n = 8192
    x = 2.0 ** np.linspace(-18, 12, n)
    rng = np.random.default_rng(1)
    colours = 2.0 ** rng.uniform(-10, 3, (n, 3)) * np.array([1.0, 0.7, 0.45])
    px = np.ones((2, n, 4), np.float32)
    px[0, :, :3], px[1, :, :3] = x[:, None], colours
    im = bpy.data.images.new("ramp", n, 2, float_buffer=True)
    im.pixels.foreach_set(px.ravel())
    got = []
    for e in (0.0, stops):
        vs.exposure = e
        path = os.path.join(TMP, "ramp%.3f.png" % e)
        im.save_render(path, scene=sc)
        r = bpy.data.images.load(path)
        r.colorspace_settings.name = "Non-Color"
        got.append(np.array(r.pixels[:], np.float32).reshape(2, n, 4)[..., :3])
        bpy.data.images.remove(r)
    vs.exposure = 0.0
    y0, y1 = got[0][0, :, 0], got[1][0, :, 0]
    u, i = np.unique(y0, return_index=True)
    xs, ys = u, y1[i]
    err = float(np.abs(np.interp(got[0][1], xs, ys) - got[1][1]).max() * 255)
    return xs, ys, err


XS, YS, CURVE_ERR = view_curve(STOPS)
print("CURVE: +%.2f stops; per channel against Blender's own on warm colours: worst %.2f / 255" % (STOPS, CURVE_ERR), flush=True)
LUT8 = np.interp(np.arange(256) / 255.0, XS, YS).astype(np.float32)


def f(a):
    """The lift on display values 0..1 (float)."""
    return np.interp(a, XS, YS).astype(np.float32)


def u8(a):
    return np.clip(np.round(a * 255.0), 0, 255).astype(np.uint8)


def lum(a):
    return a[..., 0] * 0.2126 + a[..., 1] * 0.7152 + a[..., 2] * 0.0722


def read16(path):
    """A 16-bit PNG of Blender's as floats 0..1, top row first."""
    im = bpy.data.images.load(path)
    im.colorspace_settings.name = "Non-Color"
    w, h = im.size
    a = np.empty(w * h * 4, np.float32)
    im.pixels.foreach_get(a)
    bpy.data.images.remove(im)
    return a.reshape(h, w, 4)[::-1, :, :3].copy()


def read_any(path):
    """Any 8-bit PNG (Blender writes filters pngio does not read) as uint8, its own channels; through pngio when it can."""
    try:
        return pngio.read(path)
    except AssertionError:
        pass
    im = bpy.data.images.load(path)
    im.colorspace_settings.name = "Non-Color"
    im.alpha_mode = "STRAIGHT"
    w, h, c = im.size[0], im.size[1], im.channels
    a = np.empty(w * h * 4, np.float32)
    im.pixels.foreach_get(a)
    bpy.data.images.remove(im)
    a = u8(a.reshape(h, w, 4)[::-1])
    return a if c == 4 else a[..., :3]


def smaller(a, w, h):
    """As art/stage_catalogue.py's: a Lanczos-3 scale-down."""
    import math

    def along(a, n):
        m = a.shape[0]
        k = m / n
        c = (np.arange(n) + 0.5) * k - 0.5
        idx = np.floor(c).astype(int)[:, None] + np.arange(-math.ceil(3 * k), math.ceil(3 * k) + 1)[None]
        d = (idx - c[:, None]) / k
        wt = np.where(np.abs(d) < 3, np.sinc(d) * np.sinc(d / 3), 0)
        wt /= wt.sum(1, keepdims=True)
        idx = np.clip(idx, 0, m - 1)
        out = np.zeros((n,) + a.shape[1:], np.float32)
        for j in range(idx.shape[1]):
            out += a[idx[:, j]] * wt[:, j].astype(np.float32).reshape(-1, *([1] * (a.ndim - 1)))
        return out
    return np.clip(along(along(a, h).transpose(1, 0, 2), w).transpose(1, 0, 2), 0, 1)


# ----------------------------------------------------------------------------- the catalogue
J = json.load(open(os.path.join(SRC, "stage.json")))
L = J["layers"]
for name in ("credits.json",):
    shutil.copy(os.path.join(SRC, name), os.path.join(OUT, name))
if os.path.isdir(os.path.join(SRC, "floor")):
    shutil.copytree(os.path.join(SRC, "floor"), os.path.join(OUT, "floor"), dirs_exist_ok=True)

P = read16(os.path.join(SRC, "plate16.png"))            # the unlifted plate: what the shadows were measured on
H, W = P.shape[:2]
FP = f(P)
pngio.write(os.path.join(OUT, "plate.png"), u8(FP))
pngio.write(os.path.join(OUT, "plate@75.png"), u8(smaller(FP, W * 3 // 4, H * 3 // 4)))
print("PLATE lifted: mean %.1f -> %.1f (0-255)" % (P.mean() * 255, FP.mean() * 255), flush=True)

count = 0
SHADOWS_DONE = set()
for spot, items in L.items():
    os.makedirs(os.path.join(OUT, "layers", spot), exist_ok=True)
    for item, v in items.items():
        base_in, base_out = os.path.join(SRC, "layers", spot, item), os.path.join(OUT, "layers", spot, item)
        b = pngio.read(base_in + ".png")
        b[..., :3] = u8(LUT8[b[..., :3]])
        pngio.write(base_out + ".png", b)
        if v.get("paint"):                              # a floor pedal's paint layer: linear light, tinted and curved by the
            shutil.copy(base_in + ".paint.png", base_out + ".paint.png")    # app with stage.json "pedals" (not lifted here)
        sname = v.get("shadow", item + ".shadow.png")   # (a pedal spot's four bodies share one shadow and one hit mask)
        if (spot, sname) not in SHADOWS_DONE:
            SHADOWS_DONE.add((spot, sname))
            s = pngio.read(os.path.join(SRC, "layers", spot, sname)).astype(np.float32) / 255
            x, y, w, h = v["shadowBox"]
            under = P[y:y + h, x:x + w]
            new = 1.0 - lum(f(under * (1.0 - s)[..., None])) / np.maximum(lum(FP[y:y + h, x:x + w]), 1e-5)
            pngio.write(os.path.join(OUT, "layers", spot, sname), u8(np.clip(new, 0, 1)))
        hname = v.get("hit", item + ".hit.png")
        if os.path.exists(os.path.join(SRC, "layers", spot, hname)):
            shutil.copy(os.path.join(SRC, "layers", spot, hname), os.path.join(OUT, "layers", spot, hname))
        count += 1
print("LAYERS lifted: %d" % count, flush=True)

if os.path.isdir(os.path.join(SRC, "cutouts")):       # (not lifted: see the top)
    os.makedirs(os.path.join(OUT, "cutouts"), exist_ok=True)
    for name in sorted(os.listdir(os.path.join(SRC, "cutouts"))):
        if name.endswith(".png"):
            shutil.copy(os.path.join(SRC, "cutouts", name), os.path.join(OUT, "cutouts", name))


# ----------------------------------------------------------------------------- the check against the whole-room renders
def room_json():
    r = json.load(open(os.path.join(HERE, "stage", "equipment.json" if ROOM == "equipment" else "study.json")))
    if "base" in r:
        base = json.load(open(os.path.join(HERE, "stage", r["base"])))
        base.update(r)
        r = base
    return r


def lead_for(amp):
    a = amp.split("_")
    return {"toneking": "lead_toneking", "nolly": "lead_nolly_" + a[1], "darkglass": "lead_darkglass_" + a[1]}.get(a[0])


def band_items(band):
    """As art/stage_catalogue.py's band_items."""
    out = {}
    for spot, item in band.items():
        if item.startswith("darkglass_"):
            out[spot.split(".")[0] + ".board"] = "board_darkglass_" + item.split("_")[2]
            item = "_".join(item.split("_")[:2])
        elif spot.endswith(".amp"):
            out[spot.split(".")[0] + ".board"] = "board_" + item.split("_")[0]
        out[spot] = item
        if spot.endswith(".amp"):
            out[spot.split(".")[0] + ".lead"] = lead_for(item)
    return out


ORDER = {s["id"]: s["order"] for s in J["spots"]}
R = room_json()
results = {}
truth_in = os.path.join(SRC, "truth")
os.makedirs(os.path.join(OUT, "truth"), exist_ok=True)
for name in sorted(J.get("truth", {})):
    path = os.path.join(truth_in, name + ".png")
    if not os.path.exists(path) or name not in R["bands"]:
        continue
    band = band_items(R["bands"][name])
    img = FP.copy()
    for spot, item in band.items():
        x, y, w, h = L[spot][item]["shadowBox"]
        sh = pngio.read(os.path.join(OUT, "layers", spot, item + ".shadow.png")).astype(np.float32) / 255
        img[y:y + h, x:x + w] *= (1 - sh)[..., None]
    for spot, item in sorted(band.items(), key=lambda kv: ORDER[kv[0]]):
        x, y, w, h = L[spot][item]["box"]
        be = pngio.read(os.path.join(OUT, "layers", spot, item + ".png")).astype(np.float32) / 255
        a = be[..., 3:4]
        img[y:y + h, x:x + w] = be[..., :3] * a + img[y:y + h, x:x + w] * (1 - a)
    x, y, w, h = J["safe"]
    comp = u8(img[y:y + h, x:x + w])
    t = read_any(path)[..., :3]
    lifted = u8(LUT8[t])
    d = np.abs(lifted.astype(int) - comp.astype(int)).max(axis=2)
    results[name] = dict(mean=round(float(d.mean()), 2), p99=float(np.percentile(d, 99)), max=int(d.max()), over8=round(float((d > 8).mean() * 100), 2))
    pngio.write(os.path.join(OUT, "truth", name + ".png"), lifted)
    pngio.write(os.path.join(OUT, "truth", name + ".composite.png"), comp)
    pngio.write(os.path.join(OUT, "truth", name + ".diff.png"), np.clip(d * 4, 0, 255).astype(np.uint8))
    print("TRUTH %s lifted: %s; before the lift: %s" % (name, results[name], J["truth"][name]), flush=True)

J["exposure"] = STOPS
J["truth"] = results or J.get("truth", {})
J["liftCheck"] = {"curveWorst": round(CURVE_ERR, 2)}
json.dump(J, open(os.path.join(OUT, "stage.json"), "w"), indent=1)
shutil.rmtree(TMP, ignore_errors=True)
print("BRIGHTEN DONE", flush=True)

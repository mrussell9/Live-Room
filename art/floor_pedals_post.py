"""After art/floor_pedals.py: the paint layers, the tint's truth, the lifted and graded copy the app would read, and a
check sheet of a place with one to six pedals put together as the app would (docs/room-pedals-plan.md sections 6, 12).

    /Applications/Blender.app/Contents/MacOS/Blender -b --factory-startup -P art/floor_pedals_post.py -- \
        <trial dir> <master catalogue> <shipped catalogue> <grade.json> <place>[,<place>...] <out dir for the app's copy>

bpy only to read Blender's 16-bit PNGs (the raw plate, the truth); the rest is numpy. What it does:

1. Paint layers: <item>.paint.png beside each body (R the white reference's light, G its sheen, as luminance in linear
   light / HEADROOM, sRGB-encoded; A the paint's cover), and per layer the light's and the sheen's colour (stage.json
   "lightColour", "sheenColour": rgb with luminance 1). Kept as luminance + one colour because the plan has two channels.
2. The truth at each place given (raw, the catalogue's own exposure, no lift, no grade): truth/<place>.png against the same six pedals and
   chain 6 put together from the plate, the layers' shadows and the tinted bodies; tinted from the exact light (rgb) and
   from the paint layer as shipped (luminance x colour). Mean, 99th percentile and worst, 0-255, over the pedals.
3. The tint in the app's domain: the lift (art/brighten.py) and the neutral grade (art/stage_grade.py) folded into the
   tint (curve at the lifted exposure, then the grade's own sum on display values), against what the pipeline does to
   a rendered pedal (the raw tint, 8 bits, lifted by the table, graded). And the plan's simpler form (gain before curve).
4. The app's copy: parts and chains lifted and graded, shadows lifted, paint layers as they are; stage.json with the
   "pedals" block (tint: headroom, lift, curve table, grade).
5. The sheet.
"""
import bpy, sys, os, json, math, shutil
import numpy as np

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import pngio

argv = sys.argv[sys.argv.index("--") + 1:]
TRIAL, MASTER, SHIP, GRADE, PLACES, APP = [os.path.abspath(a) if i != 4 else a.split(",") for i, a in enumerate(argv[:6])]
SHEET = argv[6] if len(argv) > 6 else None
LUM = np.array([.2126, .7152, .0722])
J = json.load(open(os.path.join(TRIAL, "stage.json")))
CV = json.load(open(os.path.join(TRIAL, "curves.json")))
G = json.load(open(GRADE))
GS = np.array(G["applied"])
FADE, HIGH = G["fade"], G["high"]
PAINTS = {p["id"]: p for p in json.load(open(os.path.join(HERE, "..", "Assets", "amp", "page.json")))["board"]["paints"]}
LIFT = json.load(open(os.path.join(TRIAL, "truth", PLACES[0] + ".json")))["lift"]
ORDER = {s["id"]: s["order"] for s in J["spots"]}
L = J["layers"]


def dec(c):
    return np.where(c <= .04045, c / 12.92, ((c + .055) / 1.055) ** 2.4)


def enc(x):
    x = np.clip(x, 0, 1)
    return np.where(x <= .0031308, x * 12.92, 1.055 * np.power(x, 1 / 2.4) - .055)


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


def curve(name):
    return np.array(CV[name]["x"]), np.array(CV[name]["y"])


XR, YR = curve("raw")
XB, YB = curve("bright")
_u, _i = np.unique(YR, return_index=True)
LIFT_X, LIFT_Y = _u, YB[_i]                     # display raw -> display lifted (art/brighten.py's f)
LUT8 = np.interp(np.arange(256) / 255.0, LIFT_X, LIFT_Y)


def lifted(a):
    return np.interp(a, LIFT_X, LIFT_Y)


def grade(d):
    """art/stage_grade.py on display values 0-1 (float in, float out)."""
    lin = dec(d)
    L0 = (lin * LUM).sum(-1)
    w = np.clip((FADE[1] - (d * LUM).sum(-1)) / (FADE[1] - FADE[0]), 0, 1)
    w = HIGH + (1 - HIGH) * w
    out = lin * GS ** w[..., None]
    out *= (L0 / np.maximum((out * LUM).sum(-1), 1e-9))[..., None]
    return enc(out)


def raw(sid, item):
    z = np.load(os.path.join(TRIAL, "raw", "%s.%s.npz" % (sid, item)))
    return z["light"], z["sheen"], z["cover"]


# ----------------------------------------------------------------------------- 1. the paint layers
peaks = []
for sid in L:
    for item, v in L[sid].items():
        if v.get("paint"):
            li, sh, cv = raw(sid, item)
            m = cv > .5
            peaks.append((float(np.percentile((li * LUM).sum(-1)[m], 99.99)), float(np.percentile((sh * LUM).sum(-1)[m], 99.99)), float(li.max()), float(sh.max())))
pk = np.array(peaks)
HEADROOM = float(2 ** math.ceil(math.log2(max(pk[:, 0].max(), pk[:, 1].max()) * 1.05)))
print("PAINT light: 99.99%% up to %.3f (max %.3f); sheen up to %.3f (max %.3f): headroom %.3g" % (pk[:, 0].max(), pk[:, 2].max(), pk[:, 1].max(), pk[:, 3].max(), HEADROOM), flush=True)

for sid in L:
    for item, v in L[sid].items():
        if not v.get("paint"):
            continue
        li, sh, cv = raw(sid, item)
        ll, sl = (li * LUM).sum(-1), (sh * LUM).sum(-1)
        wgt = cv[..., None]
        lc = (li * wgt).sum((0, 1)) / max(float((ll[..., None] * wgt).sum()), 1e-9)
        sc = (sh * wgt).sum((0, 1)) / max(float((sl[..., None] * wgt).sum()), 1e-9)
        v["lightColour"], v["sheenColour"] = [round(float(c), 4) for c in lc], [round(float(c), 4) for c in sc]
        img = np.dstack([u8(enc(ll / HEADROOM)), u8(enc(sl / HEADROOM)), np.zeros_like(ll, np.uint8), u8(cv)])
        pngio.write(os.path.join(TRIAL, "layers", sid, item + ".paint.png"), img)


def paint_value(sid, item, paint, exact):
    """Linear light of a body in `paint` (an id of page.json's): exact from the raw passes, or from the paint layer as
    the app reads it (luminance x the layer's colours)."""
    p = PAINTS[paint]
    c = np.minimum(1.0, LIFT * dec(np.array([int(p["hex"][i:i + 2], 16) / 255 for i in (1, 3, 5)])))
    k = p.get("sheen", 1.0)
    if exact:
        li, sh, cv = raw(sid, item)
        return c * li + k * sh, cv
    a = pngio.read(os.path.join(TRIAL, "layers", sid, item + ".paint.png")).astype(np.float64) / 255
    v = L[sid][item]
    ll, sl = dec(a[..., 0]) * HEADROOM, dec(a[..., 1]) * HEADROOM
    return c * ll[..., None] * np.array(v["lightColour"]) + k * sl[..., None] * np.array(v["sheenColour"]), a[..., 3]


def body_rgba(sid, item, paint, mode, parts_dir=None):
    """The one ordinary beauty the app makes: the parts over the tinted paint. mode: raw (the catalogue's exposure),
    raw-exact, app (lifted and graded, from the paint layer), app-plan (the plan's: gain before the curve, no fade)."""
    val, cov = paint_value(sid, item, paint, mode == "raw-exact")
    if mode in ("raw", "raw-exact"):
        d = np.interp(val, XR, YR)
    elif mode == "app":
        d = grade(np.interp(val, XB, YB))
    elif mode == "app-plan":
        d = np.interp(val * GS, XB, YB)
    parts = pngio.read(os.path.join(parts_dir or os.path.join(TRIAL, "layers"), sid, item + ".png")).astype(np.float64) / 255
    pa = parts[..., 3:4]
    a = pa + cov[..., None] * (1 - pa)
    rgb = (parts[..., :3] * pa + d * cov[..., None] * (1 - pa)) / np.maximum(a, 1e-6)
    return np.dstack([rgb, a])


def over(img, rgba, box):
    x, y, w, h = box
    a = rgba[..., 3:4]
    img[y:y + h, x:x + w] = rgba[..., :3] * a + img[y:y + h, x:x + w] * (1 - a)


def shade(img, sh, box):
    x, y, w, h = box
    img[y:y + h, x:x + w] *= (1 - sh)[..., None]


# ----------------------------------------------------------------------------- 2. the truth (raw)
P16 = read16(os.path.join(MASTER, "plate16.png"))


def truths(PLACE):
    """Sections 2 and 3 at one place of the run's truth renders."""
    TRUTH_SPEC = json.load(open(os.path.join(TRIAL, "truth", PLACE + ".json")))
    tx, ty, tw, th = TRUTH_SPEC["box"]
    truth = read16(os.path.join(TRIAL, "truth", PLACE + ".png"))
    results = {}
    for mode in ("raw-exact", "raw"):
        img = P16.copy()
        mask = np.zeros(P16.shape[:2], bool)
        pieces = [("%s.pedal%d" % (PLACE, k), "nam_pedal_%d" % lay, paint) for k, paint, lay in TRUTH_SPEC["pedals"]] + [(PLACE + ".board", "nam_board_6", None)]
        for sid, item, paint in pieces:
            v = L[sid][item]
            sh = pngio.read(os.path.join(TRIAL, "layers", sid, v.get("shadow", item + ".shadow.png") if paint else item + ".shadow.png")).astype(np.float64) / 255
            shade(img, sh, v["shadowBox"])
        for sid, item, paint in sorted(pieces, key=lambda t: ORDER[t[0]]):
            v = L[sid][item]
            rgba = body_rgba(sid, item, paint, mode) if paint else pngio.read(os.path.join(TRIAL, "layers", sid, item + ".png")).astype(np.float64) / 255
            over(img, rgba, v["box"])
            x, y, w, h = v["box"]
            mask[y:y + h, x:x + w] |= rgba[..., 3] > 0.02
        comp = img[ty:ty + th, tx:tx + tw]
        d = np.abs(u8(truth).astype(int) - u8(comp).astype(int)).max(-1)
        m = mask[ty:ty + th, tx:tx + tw]
        results[mode] = dict(pedalsMean=round(float(d[m].mean()), 2), pedalsP99=float(np.percentile(d[m], 99)), pedalsMax=int(d[m].max()),
                             cropMean=round(float(d.mean()), 2), cropP99=float(np.percentile(d, 99)))
        pngio.write(os.path.join(TRIAL, "truth", "%s.%s.composite.png" % (PLACE, mode)), u8(comp))
        pngio.write(os.path.join(TRIAL, "truth", "%s.%s.diff.png" % (PLACE, mode)), np.clip(d * 4, 0, 255).astype(np.uint8))
        print("TRUTH %s %s (0-255): %s" % (PLACE, mode, results[mode]), flush=True)
    pngio.write(os.path.join(TRIAL, "truth", PLACE + ".truth.png"), u8(truth))

    # per paint: the same within each pedal alone (exact light and as shipped)
    per = {}
    for k, paint, lay in TRUTH_SPEC["pedals"]:
        sid, item = "%s.pedal%d" % (PLACE, k), "nam_pedal_%d" % lay
        x, y, w, h = L[sid][item]["box"]
        cv = raw(sid, item)[2]
        t = u8(truth[y - ty:y - ty + h, x - tx:x - tx + w]).astype(int)
        for mode in ("raw-exact", "raw"):
            c = pngio.read(os.path.join(TRIAL, "truth", "%s.%s.composite.png" % (PLACE, mode)))[y - ty:y - ty + h, x - tx:x - tx + w].astype(int)
            dd = np.abs(t - c).max(-1)[cv > .9]
            per.setdefault(paint, {})[mode] = [round(float(dd.mean()), 1), int(np.percentile(dd, 99))]
    print("TRUTH per paint, inside the paint (mean, p99): %s" % per, flush=True)

    # ----------------------------------------------------------------------------- 3. the tint in the app's domain
    eq = {}
    for k, paint, lay in TRUTH_SPEC["pedals"]:
        sid, item = "%s.pedal%d" % (PLACE, k), "nam_pedal_%d" % lay
        val, cov = paint_value(sid, item, paint, False)
        pipeline = grade(LUT8[u8(np.interp(val, XR, YR))])        # a rendered pedal through the lift and the grade
        direct = grade(np.interp(val, XB, YB))
        plan = np.interp(val * GS, XB, YB)
        m = cov > .9
        eq[paint] = dict(foldedMax=int(np.abs(u8(direct).astype(int) - u8(pipeline).astype(int)).max(-1)[m].max()),
                         planMean=round(float(np.abs(u8(plan).astype(int) - u8(pipeline).astype(int)).max(-1)[m].mean()), 1),
                         planMax=int(np.abs(u8(plan).astype(int) - u8(pipeline).astype(int)).max(-1)[m].max()))
    print("APP DOMAIN tint folded (curve at the lift, then the grade) against the pipeline, and the plan's gain-before-curve: %s" % eq, flush=True)
    return dict(results=results, perPaint=per, appDomain=eq)


TRUTHS = {p_: truths(p_) for p_ in PLACES}

# ----------------------------------------------------------------------------- 4. the app's copy
os.makedirs(APP, exist_ok=True)
FP16 = lifted(P16)
written = set()
for sid, items in L.items():
    os.makedirs(os.path.join(APP, "layers", sid), exist_ok=True)
    for item, v in items.items():
        src, dst = os.path.join(TRIAL, "layers", sid, item), os.path.join(APP, "layers", sid, item)
        b = pngio.read(src + ".png")
        rgb = LUT8[b[..., :3]]
        if item.startswith("nam_"):
            rgb = grade(rgb)
        pngio.write(dst + ".png", np.dstack([u8(rgb), b[..., 3]]))
        sname = v.get("shadow", item + ".shadow.png")
        if (sid, sname) not in written:                # (a spot's four bodies share one shadow)
            written.add((sid, sname))
            s = pngio.read(os.path.join(TRIAL, "layers", sid, sname)).astype(np.float64) / 255
            x, y, w, h = v["shadowBox"]
            assert s.shape == (h, w), (sid, sname, s.shape, v["shadowBox"])
            new = 1.0 - (lifted(P16[y:y + h, x:x + w] * (1 - s)[..., None]) * LUM).sum(-1) / np.maximum((FP16[y:y + h, x:x + w] * LUM).sum(-1), 1e-5)
            pngio.write(os.path.join(APP, "layers", sid, sname), u8(np.clip(new, 0, 1)))
        for extra in (".paint.png",):
            if os.path.exists(src + extra):
                shutil.copy(src + extra, dst + extra)
        hit = v.get("hit", item + ".hit.png")
        if os.path.exists(os.path.join(TRIAL, "layers", sid, hit)):
            shutil.copy(os.path.join(TRIAL, "layers", sid, hit), os.path.join(APP, "layers", sid, hit))
xs = np.linspace(0, 1, 1025) ** 2 * 64.0
J["pedals"] = dict(spots=6, bodies=["nam_pedal_1", "nam_pedal_2", "nam_pedal_3", "nam_pedal_4"],
                   tint=dict(headroom=HEADROOM, lift=LIFT, curve=dict(max=64.0, values=[round(float(v), 5) for v in np.interp(xs, XB, YB)]),
                             grade=dict(gain=G["applied"], fade=FADE, high=HIGH, note="art/stage_grade.py on the curve's display values")),
                   geometry=json.load(open(os.path.join(TRIAL, "checks", "fit.json")))["geometry"],
                   note="docs/room-pedals-plan.md sections 6, 7: paint layers R light, G sheen (luminance / headroom, sRGB), A cover; per layer lightColour, sheenColour")
J["pedalsTruth"] = TRUTHS
json.dump(J, open(os.path.join(APP, "stage.json"), "w"), indent=1)
json.dump(J, open(os.path.join(TRIAL, "stage.post.json"), "w"), indent=1)
print("APP COPY written to %s" % APP, flush=True)

"""The built-in amp's Amp and Cab pages from art/amp_page.py's PAGE_CUT renders (the owner, 2026-12-17: "a red tint
around the buttons and on/off switch. The buttons and on/off switch also seem very low res"): the gear rendered alone on
a transparent ground in white light, the plates at twice their table's size, the knob strips at 2.5 times.

    PAGE_CUT=1 PAGE_SCALE=2   Blender -b --factory-startup -P art/amp_page.py -- <renders> amp:<head>:<cab> ... cab:<cab> ...
    PAGE_CUT=1 PAGE_SCALE=2.5 Blender -b --factory-startup -P art/amp_page.py -- <renders> knobs:amp knobs:cream
    /Applications/Blender.app/Contents/MacOS/Blender -b --factory-startup -P art/amp_page_ship.py -- <renders> <ship dir>

<ship dir> is Assets/amp; its page.json is updated in place for the plates and knob styles rendered (the Pedals page, the
cards and the small pictures are left as they are). For every amp and cab plate: the picture as JPEG (quality 85; the
gear's colour carried a few pixels past its edge so the JPEG does not darken the edge) and its alpha as a grey PNG
(<name>_alpha.png), "pixels": 2 (positions stay in plate pixels); an amp plate stops 60 rows past what the page ever
shows of it (its cab's top edge and 260 rows of cab: AmpPage.cpp's cabShown), 2240 x 1280 rather than 2240 x 1800. A cab plate is its old 2240 x 1136 view (no "view"),
with a soft floor shadow under its feet in its alpha (as art/amp_page_cutout.py made it) and its mic layers the same way.
Per head one lit lamp (amp_<head>_on.png) and the toggle up and down (amp_<head>_lever_up.png, _down.png), and a plate's
own where its crop is not at the 2 x 12's place to the pixel: page.json "on" and "lever". Each knob style one strip of 101 frames, "pixels": 2.5. Imports bpy: a build tool in art/, never in
the app.
"""
import bpy, sys, os, json
import numpy as np

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import pngio

argv = sys.argv[sys.argv.index("--") + 1:]
RENDERS, SHIP = (os.path.abspath(a) for a in argv[:2])
R = json.load(open(os.path.join(RENDERS, "page.json")))
TABLE_PATH = os.path.join(SHIP, "page.json")
TABLE = json.load(open(TABLE_PATH))
PLATE_PIXELS, KNOB_PIXELS = 2, 2.5
CAB_SHOWN = 260                                  # (AmpPage.cpp's cabShown: plate rows of cab under the head's feet)
SHADOW, SHADOW_WIDE = .75, .35                   # the cab's floor shadow, as art/amp_page_cutout.py's


def read(path):
    im = bpy.data.images.load(path)
    im.colorspace_settings.name = "Non-Color"
    w, h = im.size
    a = np.array(im.pixels[:], np.float32).reshape(h, w, im.channels)[::-1]
    bpy.data.images.remove(im)
    if a.shape[2] == 3:
        a = np.dstack([a, np.ones(a.shape[:2], np.float32)])
    return a


def blur(a, r):
    """A box blur three times (about a Gaussian of sigma r) along both axes; a: H x W (x C)."""
    r = max(1, int(r))
    for _ in range(3):
        for ax in (0, 1):
            c = np.cumsum(np.pad(a, [(r + 1, r) if i == ax else (0, 0) for i in range(a.ndim)], mode="edge"), axis=ax)
            a = (np.take(c, np.arange(2 * r + 1, c.shape[ax]), axis=ax) - np.take(c, np.arange(0, c.shape[ax] - 2 * r - 1), axis=ax)) / (2 * r + 1)
    return a


def carried(rgb, a):
    """The colour under no alpha: the gear's own carried 8 px out (a JPEG's blocks then do not pull the edge toward
    black), black beyond."""
    w = (a > .02).astype(np.float32)
    near = blur(rgb * w[..., None], 4) / np.maximum(blur(w, 4), 1e-4)[..., None]
    reach = blur(w, 4) > 1e-3
    out = np.where(w[..., None] > 0, rgb, np.where(reach[..., None], near, 0.0))
    return np.clip(out, 0, 1)


def floor_shadow(a, floor, k):
    """A soft shadow on the floor row under whatever touches it: a short contact one and a wide faint one (radii in
    plate pixels times k, the picture's pixels per plate pixel)."""
    h, w = a.shape
    band = a[max(0, floor - 40 * k):floor + 1].max(0)
    foot = blur(band[None, :].repeat(3, 0), 6 * k)[1]
    y = np.arange(h, dtype=np.float32)[:, None] - floor
    contact = blur(np.where(np.abs(y) < 6 * k, foot[None, :], 0.0), 10 * k) * SHADOW
    wide = blur(np.where(np.abs(y) < 14 * k, blur(band[None, :].repeat(3, 0), 60 * k)[1][None, :], 0.0), 40 * k) * SHADOW_WIDE
    return np.clip(1 - (1 - contact) * (1 - wide), 0, 1)


def jpeg(rgb, name, quality=85):
    tmp = os.path.join(SHIP, ".tmp.png")
    pngio.write(tmp, (np.clip(rgb, 0, 1) * 255 + .5).astype(np.uint8))
    sc = bpy.context.scene
    sc.view_settings.view_transform, sc.view_settings.look, sc.view_settings.exposure = "Standard", "None", 0.0
    st = sc.render.image_settings
    st.file_format, st.color_mode, st.quality = "JPEG", "RGB", quality
    im = bpy.data.images.load(tmp)
    im.save_render(os.path.join(SHIP, name), scene=sc)
    bpy.data.images.remove(im)
    os.remove(tmp)
    return name


def grey(a, name):
    pngio.write(os.path.join(SHIP, name), (np.clip(a, 0, 1) * 255 + .5).astype(np.uint8), level=9)
    return name


def rgba(a, name):
    a = a.copy()
    a[a[..., 3] == 0, :3] = 0
    pngio.write(os.path.join(SHIP, name), (np.clip(a, 0, 1) * 255 + .5).astype(np.uint8), level=9)
    return name


def write(p, stem, shadow=None):
    """gear over a black shadow: alpha = a + shadow (1 - a), the colour divided again (straight)."""
    rgb, a = p[..., :3], p[..., 3]
    alpha = a if shadow is None else a + shadow * (1 - a)
    colour = carried(rgb * (a / np.maximum(alpha, 1e-4))[..., None], alpha)
    return jpeg(colour, stem + ".jpg"), grey(alpha, stem + "_alpha.png")


for name, rec in R["plates"].items():
    if not name.startswith(("amp_", "cab_")) or not os.path.exists(os.path.join(RENDERS, name, "plate.png")):
        continue
    old = TABLE["plates"].get(name, {})
    p = read(os.path.join(RENDERS, name, "plate.png"))
    w, h = rec["size"]
    assert p.shape[:2] == (h * PLATE_PIXELS, w * PLATE_PIXELS), (name, p.shape, rec["size"])
    out = {k: v for k, v in rec.items() if k not in ("seconds", "file", "view", "on", "lever", "mics")}
    out["pixels"] = PLATE_PIXELS
    if name.startswith("amp_"):
        head = rec["head"]
        # (the page fits an amp plate's height from its top to CAB_SHOWN rows under the cab's top edge and lets the
        #  rest run off the page's bottom, AmpPage.cpp layout(): rows past that and a margin are never seen, not shipped)
        keep = int(np.ceil((rec["cabTop"] + CAB_SHOWN + 60) / 10) * 10)
        p = p[:keep * PLATE_PIXELS]
        out["size"] = [w, keep]
        out["file"], out["alpha"] = write(p, name)
        twin = R["plates"].get("amp_%s_2x12" % head, rec)

        def layer(L, T, stem):
            """One file per head where this plate's crop is the 2 x 12's to the pixel (the head stands in the same place
            on every cab, to a pixel or so); its own file where it is not."""
            own = L["at"] != T["at"] or L["size"] != T["size"]
            return dict(L, file=rgba(read(os.path.join(RENDERS, L["file"])), (name if own else "amp_" + head) + stem))
        out["on"] = layer(rec["on"], twin["on"], "_on.png")
        out["lever"] = {pos: layer(L, twin["lever"][pos], "_lever_%s.png" % pos) for pos, L in rec["lever"].items()}
        for key in ("card",):
            if key in old:
                out[key] = old[key]
        moved = max(abs(a - b) for k0, k1 in zip(old.get("knobs", []), rec["knobs"]) for a, b in zip(k0["centre"], k1["centre"])) if old.get("knobs") else 0
        print("SHIP %s: knobs moved at most %.2f plate px from the old table" % (name, moved), flush=True)
    else:
        a = p[..., 3]
        rows = np.nonzero((a > 0.5).sum(1) > 20 * PLATE_PIXELS)[0]
        floor = int(rows[-1])
        sh = floor_shadow(a, floor, PLATE_PIXELS)
        out["file"], out["alpha"] = write(p, name, sh)
        out["floor"] = round(floor / PLATE_PIXELS)
        out["mics"] = {}
        for word, m in rec["mics"].items():
            low = word.lower()
            mp = read(os.path.join(RENDERS, m["file"]))
            x0, y0 = (int(round(v * PLATE_PIXELS)) for v in m["at"])
            hh, ww = mp.shape[:2]
            whole = a.copy()
            whole[y0:y0 + hh, x0:x0 + ww] = np.maximum(whole[y0:y0 + hh, x0:x0 + ww], mp[..., 3])
            shw = floor_shadow(whole, floor, PLATE_PIXELS)[y0:y0 + hh, x0:x0 + ww]
            shc = sh[y0:y0 + hh, x0:x0 + ww]
            extra = np.clip((shw - shc) / np.maximum(1 - shc, 1e-4), 0, 1)
            f, al = write(mp, "%s_mic_%s" % (name, low), extra)
            out["mics"][word] = dict(m, file=f, alpha=al, feather=16)
        for key in ("card",):
            if key in old:
                out[key] = old[key]
    TABLE["plates"][name] = out
    print("SHIP", name, flush=True)

for style, k in R.get("knobs", {}).items():
    d = os.path.join(RENDERS, "knobs_" + style)
    if style not in ("amp", "cream") or not os.path.isdir(d):
        continue
    frames = [read(os.path.join(d, "%03d.png" % f)) for f in range(101)]
    n = int(round(k["size"][0] * KNOB_PIXELS))
    assert all(f.shape[:2] == (n, n) for f in frames), (style, {f.shape for f in frames})
    TABLE["knobs"][style] = dict(file=rgba(np.concatenate(frames, 0), "knob_%s.png" % style), frames=101, size=k["size"], centre=k["centre"],
                                 pixels=KNOB_PIXELS, layout="frames stacked top to bottom, frame 0 (the knob at 0) first; size and centre in plate pixels, the frames 'pixels' times that",
                                 turn=k["turn"])
    print("SHIP knobs", style, flush=True)

NOTE = (" A plate's or knob strip's 'pixels' is how many picture pixels one plate pixel is (art/amp_page_ship.py: the amp and cab "
        "plates 2, the amp's knob strips 2.5); positions and sizes are always in plate pixels.")
if NOTE not in TABLE["note"]:
    TABLE["note"] = TABLE["note"].rstrip() + NOTE
json.dump(TABLE, open(TABLE_PATH, "w"), indent=1)
print("DONE", flush=True)

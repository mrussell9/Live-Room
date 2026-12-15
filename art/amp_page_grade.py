"""The built-in amp's page pictures in the equipment room: the gear's warm cast taken out (the owner, 2026-12-14: "the amp
itself has a weird hue"; "the cab has the same issue"). Only the gear, by its outline; the room behind stays as it is.

    /Applications/Blender.app/Contents/MacOS/Blender -b --factory-startup -P art/amp_page_grade.py -- <plates dir> <masks dir> [what ...]

what: plates (amp_*/plate.png, the outline <masks dir>/amp_*/plate.mask.png), lamps (amp_*/on.png: all gear), knobs
(knobs_amp/, knobs_cream/: the alpha is the knob), and, where their outline is in <masks dir> (PAGE_PASS=mask), cabs
(cab_*/plate.png and mic_*.png), cards (amp_*/card.png), thumbs (thumb_*.png). Default: everything there is an outline
for. Each picture's first state is kept as <plates dir>/warm/<same path> and is what a second run starts from.

Why: in the room the gear is lit by the page's own lights and also by the room's warm lamps and wood, so it came out warm
next to the page's old neutral pictures (measured, channel / mean: the plain head's brushed panel 1.11 0.97 0.92 against
1.02 1.00 0.98; its tolex 1.06 0.98 0.96 against 1.02 1.00 0.98; the cab's cloth 1.07 0.99 0.94 against 1.03 1.01 0.96).
Two steps: every gear pixel a gain of GAIN (the cast the tolex and cloth have, luminance kept; pale yellow, the
cream, a sixth of it to half); then the pale, reddish,
unsaturated and pale pixels (the brushed panels, which mirror the room and carry twice the cast) a further shift of METAL toward
grey and a quarter darker (they also came out brighter: 121 against 89). Saturated colours (cream cloth, the orange lamp, copper corners) are left by the second step. Imports bpy: a build
tool in art/, never in the app.
"""
import bpy, sys, os, glob, shutil
import numpy as np

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import pngio

argv = sys.argv[sys.argv.index("--") + 1:]
PLATES, MASKS = os.path.abspath(argv[0]), os.path.abspath(argv[1])
WHAT = argv[2:] or ["plates", "lamps", "knobs", "cabs", "cards", "thumbs"]
GAIN = np.array([0.965, 1.017, 1.022], np.float32)
GAIN /= GAIN @ np.array([.2126, .7152, .0722], np.float32)
METAL = np.array([0.050, -0.017, -0.034], np.float32)
DARK = float(os.environ.get("GRADE_METAL_DARK", "0.25"))  # the panels mirror the lit room: a quarter darker, toward the old
# page's (the plain head's panel 121 -> about 91 of 255; the old page 89)


def read(path):
    im = bpy.data.images.load(path)
    im.colorspace_settings.name = "Non-Color"
    w, h = im.size
    a = np.array(im.pixels[:], np.float32).reshape(h, w, im.channels)[::-1]
    bpy.data.images.remove(im)
    return a


def blur(a, r):
    """A box blur three times (about a Gaussian) along both axes; a: H x W x C."""
    for _ in range(3):
        for ax in (0, 1):
            c = np.cumsum(np.pad(a, [(r + 1, r) if i == ax else (0, 0) for i in range(a.ndim)], mode="edge"), axis=ax)
            a = (np.take(c, np.arange(2 * r + 1, c.shape[ax]), axis=ax) - np.take(c, np.arange(0, c.shape[ax] - 2 * r - 1), axis=ax)) / (2 * r + 1)
    return a


def grade(rgb):
    p = blur(rgb, 3)                                             # (the colour of a small patch: the brushed grain, the
    c0 = p / np.maximum(p.mean(-1, keepdims=True), 1e-4) - 1     # speckled cloth and noise do not make it patchy)
    wg = np.clip((.12 - (c0[..., 1:2] - c0[..., 2:3])) / .08, .15, 1)   # pale yellow (cream) has little of the cast: less
    wg = 1 - (1 - wg) * np.clip((p.mean(-1, keepdims=True) - .35) / .20, 0, 1)   # gain (the dark cloths keep it all)
    out = rgb * GAIN ** wg
    m = np.maximum(out.mean(-1, keepdims=True), 1e-4)
    R = max(2, int(round(rgb.shape[1] / 110)))                  # (the colour of a wide patch, 20 px on a plate: the whole panel
    bm = blur(m, R)                                              # takes one shift, its knobs' shadows and scale marks too)
    c = blur(out, R) / np.maximum(bm, 1e-4) - 1
    e = np.clip((c[..., 0:1] - c[..., 1:2] - .05) / .04, 0, 1) * np.clip((.15 - (c[..., 1:2] - c[..., 2:3])) / .05, 0, 1)
    e *= np.clip((bm - .25) / .10, 0, 1)                         # only the pale metal, not dark cloth or black panels
    e = blur(e, max(1, R // 2))
    return np.clip((out - e * METAL * m) * (1 - e * DARK), 0, 1)


def do(path, mask=None):
    """Grades the picture at path (its gear by mask's alpha, or by its own alpha, or all of it)."""
    warm = os.path.join(PLATES, "warm", os.path.relpath(path, PLATES))    # (out of the pack's way: it takes every thumb_*.png)
    os.makedirs(os.path.dirname(warm), exist_ok=True)
    if not os.path.exists(warm):
        shutil.copyfile(path, warm)
    a = read(warm)
    w = read(mask)[..., 3:4] if mask else (a[..., 3:4] if a.shape[2] == 4 else np.ones(a.shape[:2] + (1,), np.float32))
    if w.shape[:2] != a.shape[:2]:
        raise SystemExit("GRADE: %s and its outline differ in size" % path)
    rgb = a[..., :3]
    out = rgb + (grade(rgb) - rgb) * (w if mask else 1.0)
    if a.shape[2] == 4:
        out = np.dstack([out, a[..., 3]])
    pngio.write(path, np.clip(np.round(out * 255), 0, 255).astype(np.uint8))
    return w.mean()


def outline(rel):
    p = os.path.join(MASKS, rel)
    return p if os.path.exists(p) else None


n = 0
for d in sorted(glob.glob(os.path.join(PLATES, "amp_*"))):
    name = os.path.basename(d)
    if "plates" in WHAT:
        m = outline(os.path.join(name, "plate.mask.png"))
        if m:
            do(os.path.join(d, "plate.png"), m); n += 1
    if "lamps" in WHAT:
        do(os.path.join(d, "on.png"), None); n += 1     # (the lit lamp's crop lies wholly on the head)
    if "cards" in WHAT:
        m = outline(os.path.join(name, "card.mask.png"))
        if m:
            do(os.path.join(d, "card.png"), m); n += 1
for d in sorted(glob.glob(os.path.join(PLATES, "cab_*"))):
    if "cabs" in WHAT:
        name = os.path.basename(d)
        for f in ["plate.png"] + sorted(os.path.basename(x) for x in glob.glob(os.path.join(d, "mic_*.png"))):
            m = outline(os.path.join(name, f[:-4] + ".mask.png"))
            if m:
                do(os.path.join(d, f), m); n += 1
if "thumbs" in WHAT:
    for p in sorted(glob.glob(os.path.join(PLATES, "thumb_*.png"))):
        m = outline(os.path.basename(p)[:-4] + ".mask.png")
        if m:
            do(p, m); n += 1
def knob(path, centre, style):
    """A knob strip's frame (the owner, 2026-12-14: "the knobs on the amp look a bit washed out and a little red"). The
    knob is round, so by its radius: the turned aluminium skirt (r over SKIRT_R px) mirrored the warm wood as copper,
    lum ~107 at 1.29 0.98 0.73; it becomes grey metal, as dark as the old page's skirt (~50, its rim's glint ~150). The
    black cap had lost its blacks (35 against the old 12-28) and taken a red cast (1.15 0.96 0.89 against 1.01 0.99 1.00):
    grey, its black back to ~20, its highlight kept. The cream cap keeps its cream, a little of the cast off."""
    warm = os.path.join(PLATES, "warm", os.path.relpath(path, PLATES))
    os.makedirs(os.path.dirname(warm), exist_ok=True)
    if not os.path.exists(warm):
        shutil.copyfile(path, warm)
    a = read(warm)
    h, w = a.shape[:2]
    yy, xx = np.mgrid[0:h, 0:w]
    r = np.hypot(xx + .5 - centre[0], yy + .5 - centre[1])[..., None]   # read() gives rows top down, as page.json's centre
    rgb = a[..., :3]
    L = (rgb @ np.array([.2126, .7152, .0722], np.float32))[..., None]
    skirt = np.clip((r - SKIRT_R + 1.0) / 2.0, 0, 1)              # 0 on the cap, 1 on the skirt, over 2 px
    sk = np.clip(.07 + (L - .31) * 1.65, 0, 1)                    # 80 -> 18, 133 -> 105, 168 -> 163 of 255
    if style == "amp":
        cap = np.clip(L * 1.087 - .0706, 0, 1)                     # 35 -> 20, 207 -> 207 of 255
        cap = cap + (rgb - L) * .2                                 # a fifth of its colour
    else:
        cap = L + (rgb - L) * .7                                   # the cream, 30 % less of its cast
    out = cap * (1 - skirt) + np.repeat(sk, 3, -1) * skirt
    pngio.write(path, np.clip(np.round(np.dstack([np.clip(out, 0, 1), a[..., 3]]) * 255), 0, 255).astype(np.uint8))


SKIRT_R = float(os.environ.get("GRADE_SKIRT_R", "30.5"))          # px from the knob's centre in a 112 px frame (40.5 px knob)
if "knobs" in WHAT:
    import json
    KN = json.load(open(os.path.join(PLATES, "page.json")))["knobs"]
    for k in ("amp", "cream"):
        for p in sorted(glob.glob(os.path.join(PLATES, "knobs_" + k, "[0-9][0-9][0-9].png"))):
            knob(p, KN[k]["centre"], k); n += 1
print("GRADED %d pictures" % n, flush=True)

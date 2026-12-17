"""The built-in amp's page pictures without the room (the owner, 2026-12-17: "use a charcoal background on all pages now
that we don't have the gear room. The cab should end where it ends, not get stretched").

    /Applications/Blender.app/Contents/MacOS/Blender -b --factory-startup -P art/amp_page_cutout.py -- \
        <plates dir> <masks dir> <ship dir> [<name> ...]

<plates dir> is art/amp_page_room.py's output after art/amp_page_bg.py and art/amp_page_grade.py (amp_*/plate.png,
cab_*/plate.png and mic_*.png, room_shared.png); <masks dir> the same plates' gear outlines (PAGE_PASS=mask: amp_*/plate.mask.png,
cab_*/plate.mask.png, cab_*/mic_*.mask.png); <ship dir> is Assets/amp, whose page.json is updated in place. Nothing is
rendered: the shipped plates are the same pictures, cut by their outlines.

For every amp and cab plate (and each cab's mic layers) it writes the picture as JPEG with the room taken out of the
gear's soft edge (the room behind it subtracted: the shared room under an amp plate, under a cab the room read from just
outside the gear; no brown halo on the page's charcoal) and black outside, and its alpha as a grey PNG (<name>_alpha.png).
Under a cab's feet (and a mic stand's foot) a soft floor shadow is put in the alpha, black: a contact shadow and a wider,
fainter one, so the cab stands on the page's ground rather than floating. page.json: each plate gets "alpha" (and each
mic "alpha"), "room" goes, and a cab plate gets "floor" (the row its feet stand on). Imports bpy: a build tool in art/,
never in the app.
"""
import bpy, sys, os, json
import numpy as np

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import pngio

argv = sys.argv[sys.argv.index("--") + 1:]
PLATES, MASKS, SHIP = (os.path.abspath(a) for a in argv[:3])
ONLY = set(argv[3:])
TABLE_PATH = os.path.join(SHIP, "page.json")
TABLE = json.load(open(TABLE_PATH))
SHADOW = float(os.environ.get("CUT_SHADOW", "0.75"))          # the contact shadow's darkest, at the feet
SHADOW_WIDE = float(os.environ.get("CUT_SHADOW_WIDE", "0.35"))  # the wide one's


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


def room_around(rgb, a, r=24):
    """The room under the gear's soft edge, read from the room just outside it (out of focus: it changes slowly)."""
    clear = (a < 0.02).astype(np.float32)[..., None]
    num, den = blur(rgb * clear, r), blur(clear, r)
    return num / np.maximum(den, 1e-4)


def unmix(rgb, a, room):
    """The gear's own colour at its soft edge: the plate there is gear * a + room * (1 - a)."""
    g = (rgb - room * (1 - a[..., None])) / np.maximum(a[..., None], 1e-3)
    g = np.where(a[..., None] > 0.03, g, 0.0)
    return np.clip(g, 0, 1)


def clean(a):
    """Only the gear's own outline: faint specks away from anything solid (the mask render's stray light, a ghost left
    of a cab) are dropped; the soft edge within a few pixels of solid gear is kept."""
    near = blur((a > 0.5).astype(np.float32), 6) > 0.01
    return a * near


def floor_shadow(a, floor, keep=None):
    """A soft shadow on the floor row `floor` under whatever touches it (the gear's columns in its lowest 40 rows), its
    strength 0..1: a short contact one and a wide faint one, both fading upward behind the gear (which covers it)."""
    h, w = a.shape
    band = a[max(0, floor - 40):floor + 1].max(0)                  # (the feet and the cab's lower edge, by column)
    foot = blur(band[None, :].repeat(3, 0), 6)[1]
    s = np.zeros((h, w), np.float32)
    y = np.arange(h, dtype=np.float32)[:, None] - floor
    contact = blur(np.where(np.abs(y) < 6, foot[None, :], 0.0), 10) * SHADOW
    wide = blur(np.where(np.abs(y) < 14, blur(band[None, :].repeat(3, 0), 60)[1][None, :], 0.0), 40) * SHADOW_WIDE
    s = np.clip(1 - (1 - contact) * (1 - wide), 0, 1)
    return s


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


def write(rgb, a, shadow, stem):
    """gear over shadow: alpha = a + shadow (1 - a); colour premultiplied then divided again (the shadow is black)."""
    alpha = a + shadow * (1 - a)
    colour = rgb * (a / np.maximum(alpha, 1e-4))[..., None]
    colour = np.where(alpha[..., None] > 1e-3, colour, 0.0)
    return jpeg(colour, stem + ".jpg"), grey(alpha, stem + "_alpha.png")


room_shared = read(os.path.join(PLATES, "room_shared.png"))[..., :3]
for name, rec in TABLE["plates"].items():
    if not name.startswith(("amp_", "cab_")) or (ONLY and name not in ONLY):
        continue
    p = read(os.path.join(PLATES, name, "plate.png"))[..., :3]
    a = clean(read(os.path.join(MASKS, name, "plate.mask.png"))[..., 3])
    assert p.shape[:2] == (rec["size"][1], rec["size"][0]), (name, p.shape)
    if name.startswith("amp_"):
        g = unmix(p, a, room_shared)
        rec["file"], rec["alpha"] = write(g, a, np.zeros_like(a), name)
    else:
        g = unmix(p, a, room_around(p, a))
        rows = np.nonzero((a > 0.5).sum(1) > 20)[0]
        floor = int(rows[-1])
        sh = floor_shadow(a, floor)
        rec["file"], rec["alpha"] = write(g, a, sh, name)
        rec["floor"] = floor
        for word, m in rec.get("mics", {}).items():
            low = word.lower()
            mp = read(os.path.join(PLATES, name, "mic_%s.png" % low))[..., :3]
            ma = clean(read(os.path.join(MASKS, name, "mic_%s.mask.png" % low))[..., 3])
            x0, y0 = m["at"]
            hh, ww = ma.shape
            assert [ww, hh] == m["size"], (name, word, ma.shape, m["size"])
            # (the plate's own outline there, and a copy of the plate with the mic's outline laid in: the room around
            #  the stand read from that, the stand's foot given its own floor shadow, less what the cab's already gives)
            whole = a.copy()
            whole[y0:y0 + hh, x0:x0 + ww] = np.maximum(whole[y0:y0 + hh, x0:x0 + ww], ma)
            shw = floor_shadow(whole, floor)[y0:y0 + hh, x0:x0 + ww]
            shc = sh[y0:y0 + hh, x0:x0 + ww]
            extra = np.clip((shw - shc) / np.maximum(1 - shc, 1e-4), 0, 1)
            gm = unmix(mp, ma, room_around(mp, ma))
            m["file"], m["alpha"] = write(gm, ma, extra, "%s_mic_%s" % (name, low))
    rec.pop("room", None)
    print("CUT", name, flush=True)

TABLE.pop("roomTop", None)
NOTE = (" A plate's 'alpha' (and a mic layer's) is its cut-out, grey: the picture is drawn with it "
                                         "on the page's own ground (art/amp_page_cutout.py); a cab's 'floor' is the row its feet stand on.")
if NOTE not in TABLE["note"]:
    TABLE["note"] = TABLE["note"].rstrip() + NOTE
json.dump(TABLE, open(TABLE_PATH, "w"), indent=1)
print("DONE", flush=True)

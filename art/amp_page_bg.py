"""One room behind every amp plate of the built-in amp's page (the owner, 2026-12-14: "Yes, one background").

    /Applications/Blender.app/Contents/MacOS/Blender -b --factory-startup -P art/amp_page_bg.py -- <plates dir> <passes dir>

art/amp_page_room.py rendered each plate with its own camera: level with its head's panel, so it rose with the cab and the
taller cabs saw a higher, brighter stretch of wall. Here every amp plate (amp_*/plate.png in <plates dir>) gets the same
room: the room alone from the plain head's camera on the 2 x 12 (<passes dir>/amp_plain_2x12/plate.shared_room.png,
PAGE_PASS=room), under that plate's own gear, cut by its own outline (<passes dir>/amp_*/plate.mask.png, PAGE_PASS=mask;
the same scene, samples and seed as the plate's own outline). Where the outline is empty the shared room; where it is
full the plate as it was; at its soft edge the plate with its old room taken out and the shared one put in (the old room
there read from the plate's own room just outside the gear: the room is out of focus, so it changes slowly). Writes
plate.png in place, the old one kept as plate.own_room.png, and the shared room as room_shared.png (the pack
cuts its top 60 rows into room_top.jpg, page.json "roomTop"). Imports bpy: a build tool in art/, never in the app.
"""
import bpy, sys, os, glob
import numpy as np

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import pngio

argv = sys.argv[sys.argv.index("--") + 1:]
PLATES, PASSES = os.path.abspath(argv[0]), os.path.abspath(argv[1])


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
    """A box blur, three times (about a Gaussian), along both axes; a: H x W x C."""
    for _ in range(3):
        for ax in (0, 1):
            c = np.cumsum(np.pad(a, [(r + 1, r) if i == ax else (0, 0) for i in range(a.ndim)], mode="edge"), axis=ax)
            hi = np.take(c, np.arange(2 * r + 1, c.shape[ax]), axis=ax)
            lo = np.take(c, np.arange(0, c.shape[ax] - 2 * r - 1), axis=ax)
            a = (hi - lo) / (2 * r + 1)
    return a


def room_behind(plate, free):
    """The plate's own room under its gear's soft edge, filled in from nearby where nothing stands (free = 1): the
    nearest room first (4 px), wider (12, 32 px) where that finds none."""
    out, have = plate * free, free[..., 0] > 0
    for r in (4, 12, 32):
        den = blur(free, r)[..., 0]
        fill = blur(plate * free, r) / np.maximum(den, 1e-6)[..., None]
        new = ~have & (den > 1e-3)
        out[new] = fill[new]
        have |= new
    return out


shared = read(os.path.join(PASSES, "amp_plain_2x12", "plate.shared_room.png"))[..., :3]
import shutil                                       # for the pack (art/amp_page.py job_pack): the page's strip above a plate,
shutil.copyfile(os.path.join(PASSES, "amp_plain_2x12", "plate.shared_room.png"), os.path.join(PLATES, "room_shared.png"))   # roomTop
for d in sorted(glob.glob(os.path.join(PLATES, "amp_*"))):
    name = os.path.basename(d)
    src = os.path.join(d, "plate.own_room.png")
    if not os.path.exists(src):
        os.rename(os.path.join(d, "plate.png"), src)
    plate = read(src)[..., :3]
    a = read(os.path.join(PASSES, name, "plate.mask.png"))[..., 3:4]
    a = np.where(a < 1.5 / 255, 0.0, np.where(a > 253.5 / 255, 1.0, a)).astype(np.float32)
    free = (a == 0).astype(np.float32)
    own = room_behind(plate, free)
    out = np.where(a == 0, shared, plate + (shared - own) * (1 - a))
    pngio.write(os.path.join(d, "plate.png"), np.clip(np.round(np.clip(out, 0, 1) * 255), 0, 255).astype(np.uint8))
    edge = (a > 0) & (a < 1)
    print("BG %-18s room %.1f %% of the plate, soft edge %.2f %%; mean change in the room %.1f / 255" % (
        name, 100 * free.mean(), 100 * edge.mean(), 255 * np.abs(shared - plate)[free[..., 0] > 0].mean()), flush=True)

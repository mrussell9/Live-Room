"""The Pedals page's board, put together from the layers art/amp_page.py renders (board_floor, board_body:<n>, board_print,
knobs:board), with the page's own arithmetic, for the owner to judge before the full set is rendered (docs/nam-plan.md 5d,
step P2). Build tool, not shipped.

    Blender -b --factory-startup -P art/pedal_proof.py -- <render folder> <out folder>

For each pedal, left to right: the floor times its shadow; the paint, colour x the paint's light + the paint's sheen, with
the print (scales, name, knobs' words) put into the colour first in a light or dark ink by the paint's brightness; the
metal; the knobs at their values; the light's glow (white x the light's colour) when on. The paint's sum is done in linear
light (the layers are sRGB: decoded, colour x light + sheen, encoded again); everything else on the 8-bit values.
"""
import bpy, sys, os, json
import numpy as np
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import pngio

argv = sys.argv[sys.argv.index("--") + 1:]
SRC, DST = os.path.abspath(argv[0]), os.path.abspath(argv[1])
os.makedirs(DST, exist_ok=True)
T = json.load(open(os.path.join(SRC, "page.json")))

# The paints proposed (albedo as sRGB: what the paint is, in the page's colour); "Slate" is the Boost's own
PAINTS = {
    "Slate": "#3E4A57", "Signal red": "#8A1717", "Orange": "#B04815", "Mustard": "#A8851C",
    "Cream": "#B8AD93", "Olive": "#4C5A29", "Racing green": "#1B4434", "Teal": "#1A6060",
    "Sky blue": "#42719A", "Purple": "#4C2F68", "Pink": "#A5536E", "Black": "#1E1E20",
}
INK_LIGHT, INK_DARK = "#EDE9E0", "#1E1E1E"
LIGHTS = {"green": (.35, 1.0, .45), "red": (1.0, .25, .15), "amber": (1.0, .65, .15), "blue": (.35, .6, 1.0)}


def rgb(h):
    return np.array([int(h[i:i + 2], 16) / 255 for i in (1, 3, 5)], np.float32)


def lum(c):
    lin = np.where(c <= .04045, c / 12.92, ((c + .055) / 1.055) ** 2.4)
    return float(lin @ np.array([.2126, .7152, .0722]))


def ink_for(c):
    return rgb(INK_DARK) if lum(c) > .20 else rgb(INK_LIGHT)


def dec(x):
    """8-bit sRGB values (0..1) to linear: the page does this with a 256-entry table."""
    return np.where(x <= .04045, x / 12.92, ((x + .055) / 1.055) ** 2.4)


def enc(x):
    """Linear to sRGB (0..1): the page does this with a table of 4096."""
    x = np.clip(x, 0, 1)
    return np.where(x <= .0031308, x * 12.92, 1.055 * np.power(x, 1 / 2.4) - .055)


def load(p):
    im = bpy.data.images.load(os.path.join(SRC, p))
    im.colorspace_settings.name = "Non-Color"
    w, h = im.size
    a = np.array(im.pixels[:], np.float32).reshape(h, w, im.channels)[::-1]
    bpy.data.images.remove(im)
    return a


def jpeg_or_png(path, a):
    pngio.write(path, np.clip(a * 255 + .5, 0, 255).astype(np.uint8))


FLOOR = load(T["board"]["floor"]["file"])[..., :3]
CACHE = {}


def layer(n, nm):
    k = (n, nm)
    if k not in CACHE:
        CACHE[k] = load("board/body%d/%s.png" % (n, nm))
    return CACHE[k]


def knob_frame(value):
    f = int(round(value * 10))
    return load("knobs_board/%03d.png" % f)


def shadow(img, n, dx):
    """A pedal's shadow on the floor. Every pedal's shadow goes down before any body: the boxes are wider than the gaps."""
    B = T["board"]["body%d" % n]
    x0, y0 = B["at"][0] + dx, B["at"][1]
    w, h = B["size"]
    img[y0:y0 + h, x0:x0 + w] *= layer(n, "shadow")[..., :1]
    return img


def pedal(img, n, dx, colour, name_tag=None, values=None, on=False, light="green", own_shadow=True):
    """One pedal of layout n laid on img with its middle dx px from the row's middle place."""
    B = T["board"]["body%d" % n]
    x0, y0 = B["at"][0] + dx, B["at"][1]
    w, h = B["size"]
    sl = (slice(y0, y0 + h), slice(x0, x0 + w))
    c = rgb(colour)
    if own_shadow:
        shadow(img, n, dx)
    cover = layer(n, "print")[..., 0]
    if name_tag:
        cover = np.maximum(cover, load("board/body%d/name_%s.png" % (n, name_tag))[..., 0])
    C = c[None, None, :] * (1 - cover[..., None]) + ink_for(c)[None, None, :] * cover[..., None]
    L, S = layer(n, "light"), layer(n, "sheen")
    k = B.get("headroom", 1.0)                       # the layers hold linear light / headroom
    paint = enc(dec(C) * dec(L[..., :3]) * k + dec(S[..., :3]) * k)     # in linear light: decoded, summed, encoded again
    a = L[..., 3:]
    img[sl] = img[sl] * (1 - a) + paint * a
    M = layer(n, "metal")
    img[sl] = img[sl] * (1 - M[..., 3:]) + M[..., :3] * M[..., 3:]
    kn = T["knobs"]["board"]
    for i, k in enumerate(B["knobs"]):
        v = (values or [5] * 4)[i]
        fr = knob_frame(v)
        kx, ky = int(round(k["centre"][0] - kn["centre"][0])) + dx, int(round(k["centre"][1] - kn["centre"][1]))
        fh, fw = fr.shape[:2]
        s2 = (slice(ky, ky + fh), slice(kx, kx + fw))
        img[s2] = img[s2] * (1 - fr[..., 3:]) + fr[..., :3] * fr[..., 3:]
    if on:
        G = load("board/body%d/glow.png" % n)[..., :1]
        lx, ly = B["led"]["at"][0] + dx, B["led"]["at"][1]
        gh, gw = G.shape[:2]
        s3 = (slice(ly, ly + gh), slice(lx, lx + gw))
        img[s3] = np.clip(img[s3] + G * np.array(LIGHTS[light])[None, None, :], 0, 1)
    return img


def crop(img, n, dx, pad=30):
    B = T["board"]["body%d" % n]
    x0, y0 = B["at"][0] + dx - pad, B["at"][1] - pad
    return img[y0:y0 + B["size"][1] + 2 * pad, x0:x0 + B["size"][0] + 2 * pad]


jobs = argv[2:] or ["boost", "paints", "four", "all12"]
if "boost" in jobs:
    new = pedal(FLOOR.copy(), 2, 0, PAINTS["Slate"], "boost", values=[5, 5], on=True)
    jpeg_or_png(os.path.join(DST, "boost_new_page.png"), new)
    old = load("../old_pedals.jpg")[..., :3] if os.path.exists(os.path.join(SRC, "../old_pedals.jpg")) else None
    if old is not None:
        B = T["board"]["body2"]
        y0, y1 = B["at"][1] - 30, B["at"][1] + B["size"][1] + 30
        ob = [946, 580, 1294, 1230]                  # the old Boost's box in pedals.jpg; the new one's foot
        nf = B["foot"]
        cy_old, cy_new = (ob[1] + ob[3]) // 2, (nf[1] + nf[3]) // 2
        hh = (y1 - y0) // 2
        a = old[cy_old - hh:cy_old + hh, 1120 - 330:1120 + 330]
        b = new[cy_new - hh:cy_new + hh, 1120 - 330:1120 + 330]
        gap = np.ones((a.shape[0], 12, 3), np.float32)
        jpeg_or_png(os.path.join(DST, "boost_old_new.png"), np.concatenate([a, gap, b], 1))
if "paints" in jobs:
    outs = []
    for nm in ("Signal red", "Cream", "Teal"):
        img = pedal(FLOOR.copy(), 3, 0, PAINTS[nm], "green", values=[6, 3, 5], on=nm == "Signal red")
        outs.append(crop(img, 3, 0))
    gap = np.ones((outs[0].shape[0], 12, 3), np.float32)
    jpeg_or_png(os.path.join(DST, "one_body_three_paints.png"), np.concatenate([outs[0], gap, outs[1], gap, outs[2]], 1))
if "four" in jobs:
    img = FLOOR.copy()
    places = T["board"]["floor"]["places"]["4"]
    row = [(2, "Slate", "boost", [5, 5], True, "green"), (3, "Mustard", "green", [7, 4, 6], True, "red"),
           (3, "Racing green", "fuzz", [8, 6, 3], False, "green"), (3, "Purple", "echo", [4, 5, 7], True, "blue")]
    for (n, paint, tag, vals, on, lc), x in zip(row, places):
        shadow(img, n, int(round(x - 1120)))
    for (n, paint, tag, vals, on, lc), x in zip(row, places):
        img = pedal(img, n, int(round(x - 1120)), PAINTS[paint], tag, values=vals, on=on, light=lc, own_shadow=False)
    jpeg_or_png(os.path.join(DST, "four_on_the_floor.png"), img)
if "all12" in jobs:
    cells = []
    for nm, h in PAINTS.items():
        img = pedal(FLOOR.copy(), 3, 0, h, "green", values=[5, 5, 5])
        cells.append(crop(img, 3, 0, pad=10))
    ch, cw = cells[0].shape[:2]
    rows = []
    for i in range(0, 12, 6):
        rows.append(np.concatenate(cells[i:i + 6], 1))
    jpeg_or_png(os.path.join(DST, "twelve_paints.png"), np.concatenate(rows, 0))
print("PROOF DONE", jobs)

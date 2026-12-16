"""A check sheet of one place with one to six pedals, put together as the app would from the shipped room (plate, amp,
lead, instrument) and the trial's app copy (art/floor_pedals_post.py): each body tinted from its paint layer and the
catalogue's "pedals" block only, then laid with the shadows, far to near (docs/room-pedals-plan.md sections 3, 6).

    <Blender's python> art/floor_pedals_sheet.py <shipped catalogue> <app copy> <place> <amp item> <stand item> <out.png> [scale]

Rows: 1 to 6 pedals of a player's own board (the Boost first), at the app's size for a 1440 x 900 window on a 2x screen
(scale 0.75 of the master; 0.5 for the equipment room's smaller master is given as scale); then the six and a
picture-only set (four pedals, random paints fixed by the instrument's id) at twice that, to look closely.
Not bpy: a build tool in art/.
"""
import sys, os, json, math, random
import numpy as np

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import pngio

SHIP, APP, PLACE, AMP, STAND, OUTP = sys.argv[1:7]
SC = float(sys.argv[7]) if len(sys.argv) > 7 else 0.75
LUM = np.array([.2126, .7152, .0722])
S = json.load(open(os.path.join(SHIP, "stage.json")))
A = json.load(open(os.path.join(APP, "stage.json")))
PAINTS = {p["id"]: p for p in json.load(open(os.path.join(HERE, "..", "Assets", "amp", "page.json")))["board"]["paints"]}
T = A["pedals"]["tint"]
CX = np.linspace(0, 1, len(T["curve"]["values"])) ** 2 * T["curve"]["max"]
CY = np.array(T["curve"]["values"])
GS, FADE, HIGH = np.array(T["grade"]["gain"]), T["grade"]["fade"], T["grade"]["high"]
ORDER = {s["id"]: s["order"] for s in S["spots"]}
ORDER.update({s["id"]: s["order"] for s in A["spots"] if ".pedal" in s["id"] or s["id"].endswith(".board")})


def dec(c):
    return np.where(c <= .04045, c / 12.92, ((c + .055) / 1.055) ** 2.4)


def enc(x):
    x = np.clip(x, 0, 1)
    return np.where(x <= .0031308, x * 12.92, 1.055 * np.power(x, 1 / 2.4) - .055)


def rd(path):
    return pngio.read(path).astype(np.float64) / 255


def tinted(sid, item, paint):
    """The app's sum (docs/room-pedals-plan.md section 6, as the trial found it): light x colour x paint + sheen, the
    room's curve, the grade; the parts over it."""
    v = A["layers"][sid][item]
    a = rd(os.path.join(APP, "layers", sid, item + ".paint.png"))
    p = PAINTS[paint]
    c = np.minimum(1.0, T["lift"] * dec(np.array([int(p["hex"][i:i + 2], 16) / 255 for i in (1, 3, 5)])))
    ll, sl = dec(a[..., 0]) * T["headroom"], dec(a[..., 1]) * T["headroom"]
    val = c * ll[..., None] * np.array(v["lightColour"]) + p.get("sheen", 1.0) * sl[..., None] * np.array(v["sheenColour"])
    d = np.interp(val, CX, CY)
    lin = dec(d)
    L0 = (lin * LUM).sum(-1)
    w = HIGH + (1 - HIGH) * np.clip((FADE[1] - (d * LUM).sum(-1)) / (FADE[1] - FADE[0]), 0, 1)
    out = lin * GS ** w[..., None]
    out *= (L0 / np.maximum((out * LUM).sum(-1), 1e-9))[..., None]
    d = enc(out)
    cov = a[..., 3:4]
    parts = rd(os.path.join(APP, "layers", sid, item + ".png"))
    pa = parts[..., 3:4]
    al = pa + cov * (1 - pa)
    return np.dstack([(parts[..., :3] * pa + d * cov * (1 - pa)) / np.maximum(al, 1e-6), al]), v


def compose(pedals):
    """pedals: [(knobs 1-4, paint id)], spot 1 first."""
    img = rd(os.path.join(SHIP, "plate.png"))[..., :3].copy()
    lead = S["leads"][AMP]
    pieces = [(PLACE + ".amp", AMP, S, None), (PLACE + ".lead", lead, S, None), (PLACE + ".stand", STAND, S, None)]
    if pedals:
        pieces.append((PLACE + ".board", "nam_board_%d" % len(pedals), A, None))
        pieces += [("%s.pedal%d" % (PLACE, k + 1), "nam_pedal_%d" % lay, A, paint) for k, (lay, paint) in enumerate(pedals)]
    boxes = []
    for sid, item, cat, paint in pieces:
        v = cat["layers"][sid][item]
        root = SHIP if cat is S else APP
        x, y, w, h = v["shadowBox"]
        sh = rd(os.path.join(root, "layers", sid, v.get("shadow", item + ".shadow.png")))
        img[y:y + h, x:x + w] *= (1 - sh)[..., None]
        boxes.append(v["box"] if paint or sid.endswith(".board") else None)
    for sid, item, cat, paint in sorted(pieces, key=lambda t: ORDER[t[0]]):
        if paint:
            rgba, v = tinted(sid, item, paint)
        else:
            v = cat["layers"][sid][item]
            rgba = rd(os.path.join(SHIP if cat is S else APP, "layers", sid, item + ".png"))
        x, y, w, h = v["box"]
        a = rgba[..., 3:4]
        img[y:y + h, x:x + w] = rgba[..., :3] * a + img[y:y + h, x:x + w] * (1 - a)
    return img, boxes


def smaller(a, f):
    """Lanczos-3 scale by f (< 1), as the catalogue's."""
    def along(a, n):
        m = a.shape[0]
        k = m / n
        c = (np.arange(n) + 0.5) * k - 0.5
        idx = np.floor(c).astype(int)[:, None] + np.arange(-math.ceil(3 * k), math.ceil(3 * k) + 1)[None]
        d = (idx - c[:, None]) / k
        wt = np.where(np.abs(d) < 3, np.sinc(d) * np.sinc(d / 3), 0)
        wt /= wt.sum(1, keepdims=True)
        idx = np.clip(idx, 0, m - 1)
        out = np.zeros((n,) + a.shape[1:])
        for j in range(idx.shape[1]):
            out += a[idx[:, j]] * wt[:, j].reshape(-1, *([1] * (a.ndim - 1)))
        return out
    h, w = a.shape[:2]
    return np.clip(along(along(a, round(h * f)).transpose(1, 0, 2), round(w * f)).transpose(1, 0, 2), 0, 1)


def picture_only(instrument_id, n):
    """The picture-only set for any other amp plugin (the owner, 2026-12-15): the fixed knobs 2, 3, 4, 1, each pedal a
    paint of its own from the twelve, random but fixed by the instrument's id, no two neighbours alike."""
    rng = random.Random(instrument_id)
    ids = sorted(PAINTS)
    out = []
    for k in range(n):
        choice = [p for p in ids if not out or p != out[-1][1]]
        out.append(([2, 3, 4, 1][k], rng.choice(choice)))
    return out


BAND = [(2, "slate"), (3, "orange"), (4, "teal"), (1, "cream"), (2, "purple"), (3, "black")]    # the Boost first
frames = [compose(BAND[:n]) for n in range(1, 7)]
po = picture_only("member-7f3a", 4)
frames.append(compose(po))
ped = [b for _, bs in frames for b in bs if b]
px0, py0 = min(b[0] for b in ped), min(b[1] for b in ped)
px1, py1 = max(b[0] + b[2] for b in ped), max(b[1] + b[3] for b in ped)
cw, chh = round((px1 - px0) * 3.2), round((px1 - px0) * 3.2 * 0.62)          # the place round its pedals
cx, cy = (px0 + px1) // 2, (py0 + py1) // 2
x0, y0 = max(0, cx - cw * 2 // 3), max(0, cy - chh * 3 // 4)
x1, y1 = x0 + cw, y0 + chh
crops = [smaller(f[y0:y1, x0:x1], SC) for f, _ in frames]
m = 24
zoom = [f[py0 - m:py1 + m, px0 - m:px1 + m] for f, _ in frames]
h, w = crops[0].shape[:2]
gap = 8
row1 = np.ones((h, 3 * w + 2 * gap, 3))
row2 = np.ones((h, 3 * w + 2 * gap, 3))
for i, c in enumerate(crops[:6]):
    (row1 if i < 3 else row2)[:, (i % 3) * (w + gap):(i % 3) * (w + gap) + w] = c
Z = 3                                                    # the six and the picture-only set, 3x the master
big = [np.kron(zoom[i], np.ones((Z, Z, 1))) for i in (5, 6)]
row3 = np.ones((max(b.shape[0] for b in big), 3 * w + 2 * gap, 3))
xo = 0
for b in big:
    ww = min(b.shape[1], row3.shape[1] - xo)
    row3[:b.shape[0], xo:xo + ww] = b[:, :ww]
    xo += ww + gap
sheet = np.vstack([row1, np.ones((gap, row1.shape[1], 3)), row2, np.ones((gap, row1.shape[1], 3)), row3])
pngio.write(OUTP, np.clip(np.round(sheet * 255), 0, 255).astype(np.uint8))
json.dump(dict(rows=["1, 2, 3 pedals", "4, 5, 6 pedals", "6 pedals | the picture-only set of 4: the pedals at 3x the master"], band=BAND, pictureOnly=po,
               crop=[x0, y0, x1 - x0, y1 - y0], scale=SC), open(OUTP.replace(".png", ".json"), "w"), indent=1)
print("SHEET %s: %d x %d" % (OUTP, sheet.shape[1], sheet.shape[0]))

"""The Pedals page's board, put together from the SHIPPED files (page.json "board", written by art/amp_page.py pack) with
exactly the arithmetic the page is to use, as a contact sheet to look at before the set goes into the app. Build tool, not
shipped. The names and knobs' words are covers rendered by amp_page.py board_print (the page sets its own type).

    Blender -b --factory-startup -P art/pedal_proof.py -- <ship folder> <render folder> <out folder>

The rules (as the page must follow them), for a pedal of layout n at place x (the row's middles: floor.places), dx = x - 1120:
 1. The floor (board_floor.jpg) as it is.
 2. Every pedal's shadow first: floor x shadow/255 over its box (shadow.at + dx), before any body is drawn.
 3. Then each pedal, in any order:
    a. the colour C: the paint's hex, with the ink (paint's ink) put in where the cover q = max(B of the body picture,
       the name and words' cover) is: C = paint x (1 - q) + ink x q, on the 8-bit values;
    b. in linear light: P = enc(dec(C) x dec(R) x 4 + dec(G) x 4 x paint.sheen), dec = sRGB to linear (a 256-entry
       table), enc = linear to sRGB with clipping at 1 (a 4096-entry table over 0..1), 4 = headroom;
    c. P laid over the floor with A as alpha (straight, not premultiplied);
    d. the metal over it (RGBA, straight alpha); when the footswitch is held, footswitch_down over it at footswitch.at;
    e. each knob: the strip's frame round(value x 10), its centre on the knob's centre, straight alpha;
    f. when the pedal is on: led.glow (grey) x the light's colour, ADDED, clipped at 255, at led.glow.at.
"""
import bpy, sys, os, json
import numpy as np
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import pngio

argv = sys.argv[sys.argv.index("--") + 1:]
SHIP, REND, DST = (os.path.abspath(a) for a in argv[:3])
os.makedirs(DST, exist_ok=True)
P = json.load(open(os.path.join(SHIP, "page.json")))
B, K = P["board"], P["knobs"]
RT = json.load(open(os.path.join(REND, "page.json")))["board"]
PAINT = {p["id"]: p for p in B["paints"]}

DEC = np.array([c / 12.92 if c <= .04045 else ((c + .055) / 1.055) ** 2.4 for c in np.arange(256) / 255], np.float32)
_e = np.arange(4096) / 4095
ENC = np.round(np.where(_e <= .0031308, _e * 12.92, 1.055 * np.power(_e, 1 / 2.4) - .055) * 255).astype(np.uint8)


def enc(x):
    return ENC[np.round(np.clip(x, 0, 1) * 4095).astype(np.int32)]


def hexv(h):
    return np.array([int(h[i:i + 2], 16) for i in (1, 3, 5)], np.float32)


def load(path):
    im = bpy.data.images.load(path)
    im.colorspace_settings.name = "Non-Color"
    w, h = im.size
    a = np.array(im.pixels[:], np.float32).reshape(h, w, im.channels)[::-1]
    bpy.data.images.remove(im)
    return np.round(a * 255).astype(np.int32)


CACHE = {}


def ship(name):
    if name not in CACHE:
        CACHE[name] = load(os.path.join(SHIP, name))
    return CACHE[name]


def over(img, lay, x, y):
    h, w = lay.shape[:2]
    a = lay[..., 3:].astype(np.float32) / 255
    img[y:y + h, x:x + w] = img[y:y + h, x:x + w] * (1 - a) + lay[..., :3] * a


def shadow(img, n, dx):
    S = B["shadow"]
    s = ship(S["file"])[..., :1].astype(np.float32) / 255
    x, y = S["at"][0] + dx, S["at"][1]
    img[y:y + S["size"][1], x:x + S["size"][0]] *= s


def pedal(img, n, dx, paint, name=None, values=None, on=False, light="green", cap="board", held=False):
    L = B["layouts"][str(n)]
    pt = PAINT[paint]
    body = ship(L["paint"]["file"])
    x0, y0 = L["paint"]["at"][0] + dx, L["paint"]["at"][1]
    h, w = body.shape[:2]
    q = body[..., 2].astype(np.float32) / 255
    if name:                                          # the name and words' cover, rendered in the body's render box
        nc = load(os.path.join(REND, "board", "body%d" % n, "name_%s.png" % name))[..., 0].astype(np.float32) / 255
        rb = RT["body%d" % n]["at"]
        ox, oy = L["paint"]["at"][0] - rb[0], L["paint"]["at"][1] - rb[1]
        q = np.maximum(q, nc[oy:oy + h, ox:ox + w])
    C = hexv(pt["hex"])[None, None, :] * (1 - q[..., None]) + hexv(pt["ink"])[None, None, :] * q[..., None]
    C = np.round(C).astype(np.int32)
    hr = L["headroom"]
    lin = DEC[C] * DEC[body[..., :1]] * hr + DEC[body[..., 1:2]] * hr * pt["sheen"]
    over(img, np.dstack([enc(lin), body[..., 3]]), x0, y0)
    over(img, ship(L["metal"]["file"]), L["metal"]["at"][0] + dx, L["metal"]["at"][1])
    if held:
        fs = L["footswitch"]
        over(img, ship(fs.get("down") or B["footswitch_down"]), fs["at"][0] + dx, fs["at"][1])
    kn = K[cap]
    strip = ship(kn["file"])
    fh = kn["size"][1]
    for i, k in enumerate(L["knobs"]):
        f = int(round((values or [5] * 4)[i] * 10))
        fr = strip[f * fh:(f + 1) * fh]
        over(img, fr, int(round(k["centre"][0] - kn["centre"][0])) + dx, int(round(k["centre"][1] - kn["centre"][1])))
    if on:
        if "glow" in B:                               # one glow for every layout, placed by its offset from led.glow_at
            G = B["glow"]
            x, y = L["led"]["glow_at"][0] + G["offset"][0] + dx, L["led"]["glow_at"][1] + G["offset"][1]
        else:                                         # each layout's own
            G = L["led"]["glow"]
            x, y = G["at"][0] + dx, G["at"][1]
        g = ship(G["file"])[..., :1].astype(np.float32)
        gh, gw = g.shape[:2]
        img[y:y + gh, x:x + gw] = np.minimum(img[y:y + gh, x:x + gw] + g * np.array(B["lights"][light])[None, None, :], 255)


def floor():
    return ship(B["floor"]["file"])[..., :3].astype(np.float32)


def row(pedals):
    img = floor()
    places = B["floor"]["places"][str(len(pedals))]
    for p, x in zip(pedals, places):
        shadow(img, p[0], int(round(x - 1120)))
    for p, x in zip(pedals, places):
        pedal(img, p[0], int(round(x - 1120)), *p[1:2], **p[2])
    return img


def save(name, img):
    pngio.write(os.path.join(DST, name), np.clip(np.round(img), 0, 255).astype(np.uint8))


jobs = argv[3:] or ["four", "paints", "boost", "held"]
if "four" in jobs:   # the four layouts, the three caps, lights on and off
    save("four_layouts.png", row([(1, "orange", dict(name="l1", values=[6], on=True, light="amber", cap="board_cream")),
                                  (2, "slate", dict(name="boost", values=[5, 5], on=True, light="green")),
                                  (3, "signal-red", dict(name="l3", values=[7, 4, 6], on=False, cap="board_metal")),
                                  (4, "sky-blue", dict(name="l4", values=[3, 5, 7, 6], on=True, light="blue", cap="board"))]))
if "paints" in jobs:  # every paint on layout 3, cut round the body
    cells = []
    L = B["layouts"]["3"]
    for i, p in enumerate(B["paints"]):
        img = floor()
        shadow(img, 3, 0)
        pedal(img, 3, 0, p["id"], name="l3", values=[5, 5, 5], on=i % 3 == 0, light=list(B["lights"])[i % 4], cap=["board", "board_cream", "board_metal"][i % 3])
        f = L["foot"]
        cells.append(img[f[1] - 40:f[3] + 40, f[0] - 40:f[2] + 40])
    save("twelve_paints.png", np.concatenate([np.concatenate(cells[i:i + 6], 1) for i in (0, 6)], 0))
if "boost" in jobs:   # the shipped old Boost plate beside the new one
    img = row([(2, "slate", dict(name="boost", values=[5, 5], on=True, light="green"))])
    old = load(os.path.join(SHIP, "pedals.jpg"))[..., :3].astype(np.float32) if os.path.exists(os.path.join(SHIP, "pedals.jpg")) else None
    f = B["layouts"]["2"]["foot"]
    cy = (f[1] + f[3]) // 2
    b = img[cy - 420:cy + 420, 1120 - 330:1120 + 330]
    if old is not None:
        a = old[905 - 420:905 + 420, 1120 - 330:1120 + 330]
        save("boost_old_new.png", np.concatenate([a, np.full((a.shape[0], 12, 3), 255.0), b], 1))
if "held" in jobs:    # one pedal with its footswitch held
    img = row([(3, "teal", dict(name="l3", values=[5, 5, 5], held=True, on=True, light="red"))])
    f = B["layouts"]["3"]["foot"]
    save("held.png", img[f[1] - 60:f[3] + 60, f[0] - 80:f[2] + 80])
print("PROOF DONE", jobs)

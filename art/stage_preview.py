"""The room picker's picture of a room (Design/09-rooms.md R14, docs/rooms-plan.md 10.5): preview.jpg in a catalogue,
5:3, 800 x 480, a real render of the room with a band in it, put together from the catalogue itself (plate, shadows,
pieces far to near, as the app draws them) so it shows exactly what the app will.

    <Blender's python> art/stage_preview.py <catalogue dir> <band> [<out.jpg>]

band: a name below (one per room), spot=item pairs of the catalogue's own spots. Generic gear only (the plain amps,
no look-alike, no maker's name), and no floor pedals or chains (the app tints those; the plain amps take none). The
frame: the approved view's 5:3 (the safe frame's width), placed in the master as the app places a 5:3 window.
JPEG by macOS's sips. Needs numpy (Blender's own python has it); a build tool in art/, never part of the app.
"""
import sys, os, json, math, subprocess, tempfile
import numpy as np

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import pngio

BANDS = {
    "solo": {"solo.stand": "strat", "solo.amp": "plain_combo", "solo.stool": "stool", "solo.mic": "mic"},
    "small": {"sm1.kit": "drums_blue", "sm2.stand": "pjbass", "sm2.amp": "plain_basscab", "sm2.stool": "stool",
              "sm3.stand": "lespaul", "sm3.amp": "plain_combo", "sm3.stool": "stool", "sm3.mic": "mic",
              "sm4.keys": "keys", "sm4.mic": "mic"},
    "big": {"d1.kit": "drums_blue", "b1.stand": "pjbass", "b1.amp": "plain_basscab", "b1.stool": "stool",
            "g1.stand": "strat", "g1.amp": "plain_combo", "g1.stool": "stool", "g2.stand": "lespaul", "g2.amp": "plain_combo",
            "g2.stool": "stool", "v1.mic": "mic", "v2.mic": "mic", "k1.keys": "keys", "k1.mic": "mic"},
}


def smaller(a, w, h):
    """Lanczos-3 down to w x h (as art/stage_catalogue.py's smaller)."""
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


def preview(cat, band, out=None):
    S = json.load(open(os.path.join(cat, "stage.json")))
    order = {s["id"]: s["order"] for s in S["spots"]}
    img = pngio.read(os.path.join(cat, "plate.png"))[..., :3].astype(np.float32) / 255
    want = dict(BANDS[band.split("+")[0]])
    if band.endswith("+store"):                           # (a check, not the picker's picture: the storage area full)
        kinds = {s["id"]: s["kind"] for s in S["spots"]}
        for n, sp in enumerate(sorted(i for i in order if i.startswith("store."))):
            items = list(S["layers"][sp])
            want[sp] = items[n % len(items)]
    pieces = [(sp, it) for sp, it in want.items() if sp in order and it in S["layers"].get(sp, {})]
    missing = [(sp, it) for sp, it in want.items() if (sp, it) not in pieces]
    for sp, it in pieces:
        v = S["layers"][sp][it]
        x, y, w, h = v["shadowBox"]
        sh = pngio.read(os.path.join(cat, "layers", sp, v.get("shadow", it + ".shadow.png"))).astype(np.float32) / 255
        img[y:y + h, x:x + w] *= (1 - sh)[..., None]
    for sp, it in sorted(pieces, key=lambda t: order[t[0]]):
        v = S["layers"][sp][it]
        x, y, w, h = v["box"]
        be = pngio.read(os.path.join(cat, "layers", sp, it + ".png")).astype(np.float32) / 255
        a = be[..., 3:4]
        img[y:y + h, x:x + w] = be[..., :3] * a + img[y:y + h, x:x + w] * (1 - a)
    MW, MH = S["master"]
    sx, sy, sw, shh = S["safe"]
    vw, vh = sw, round(sw * 0.6)                          # a 5:3 window shows the safe frame's width (StageArt's frame)
    above, below = sy, MH - (sy + shh)
    share = above / (above + below) if above + below > 0 else 0.5
    y0 = max(0, min(MH - vh, round(sy - (vh - shh) * share)))
    crop = img[y0:y0 + vh, sx:sx + vw]
    out = out or os.path.join(cat, "preview.jpg")
    small = smaller(crop, *((1500, 900) if out.endswith("@1500.jpg") else (800, 480)))   # (a larger one to look at)
    tmp = tempfile.mktemp(suffix=".png")
    pngio.write(tmp, np.clip(np.round(small * 255), 0, 255).astype(np.uint8))
    subprocess.run(["sips", "-s", "format", "jpeg", "-s", "formatOptions", "88", tmp, "--out", out], check=True, capture_output=True)
    os.remove(tmp)
    print("PREVIEW %s: %s, %d pieces%s, frame x %d y %d %d x %d of the master, %d kB" % (
        out, band, len(pieces), "; not in this catalogue: %s" % missing if missing else "", sx, y0, vw, vh, os.path.getsize(out) // 1000))


if __name__ == "__main__":
    preview(os.path.abspath(sys.argv[1]), sys.argv[2], sys.argv[3] if len(sys.argv) > 3 else None)

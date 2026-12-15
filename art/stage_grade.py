"""A neutral grade for the built-in amp's pictures in the rooms (docs/amp-looks-plan.md step 1d; the owner, 2026-12-14,
disliked the warm cast on the gear): the stacks nam_<head>_<cab>, the boards nam_board_<n> and the leads lead_nam_*.

    python3 art/stage_grade.py <catalogue dir> [strength] [ref spot/item]   # needs numpy (Blender's own python has it)

The room's light is warm (about 2700 K), so the gear's black covering comes out about 1.36 0.97 0.67 (R G B over their
mean, display values). One white-balance gain for the whole room, as a camera's, is worked out from the plain stack's
black covering in linear light (ref, default <first amp spot>/nam_plain_2x12) and applied, raised to `strength`
(1: that black reads neutral, 0: no change), to every beauty layer of those items, its brightness kept. A gain, not a
desaturation: the cream head stays cream and the slate pedals slate, only the light's colour is taken out. The
shadows (they darken the room, which keeps its own light) and hit masks are not touched. The layers as rendered are
kept in <catalogue>/warm/ and every run starts from those, so it can be run again at another strength.
Not bpy: a build tool in art/ all the same, never part of the app.
"""
import sys, os, glob, shutil, json
import numpy as np

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import pngio

CAT = os.path.abspath(sys.argv[1])
STRENGTH = float(sys.argv[2]) if len(sys.argv) > 2 else 1.0
LAYERS, WARM = os.path.join(CAT, "layers"), os.path.join(CAT, "warm")
ITEMS = ("nam_", "lead_nam_")
LUM = np.array([.2126, .7152, .0722])
FADE, HIGH = (.30, .70), float(os.environ.get("GRADE_HIGH", ".45"))


def dec(u8):
    c = u8.astype(np.float64) / 255
    return np.where(c <= .04045, c / 12.92, ((c + .055) / 1.055) ** 2.4)


def enc(lin):
    lin = np.clip(lin, 0, 1)
    return np.round(255 * np.where(lin <= .0031308, lin * 12.92, 1.055 * lin ** (1 / 2.4) - .055)).astype(np.uint8)


def original(path):
    """The layer as rendered: its copy in warm/ (made the first time)."""
    keep = os.path.join(WARM, os.path.relpath(path, LAYERS))
    if not os.path.exists(keep):
        os.makedirs(os.path.dirname(keep), exist_ok=True)
        shutil.copyfile(path, keep)
    return keep


def beauty_layers():
    out = []
    for p in sorted(glob.glob(os.path.join(LAYERS, "*", "*.png"))):
        b = os.path.basename(p)
        if b.endswith((".shadow.png", ".hit.png", ".paint.png")) or not b.startswith(ITEMS):    # (a paint layer: the app grades it, "pedals")
            continue
        out.append(p)
    return out


def room_gain(ref):
    a = pngio.read(original(os.path.join(LAYERS, ref + ".png")))
    v = a[..., :3][a[..., 3] > 250]
    v = v[v.mean(1) < 40]                                   # the black covering, not the panel, print or metal
    lin = dec(v).mean(0)
    g = float((lin * LUM).sum()) / lin                                   # what makes it grey, its brightness kept
    return g / float((g * LUM).sum()), len(v)


if __name__ == "__main__":
    layers = beauty_layers()
    amp_spots = sorted({os.path.basename(os.path.dirname(p)) for p in layers if os.path.dirname(p).endswith(".amp")})
    ref = sys.argv[3] if len(sys.argv) > 3 else amp_spots[0] + "/nam_plain_2x12"
    g, n = room_gain(ref)
    gs = g ** STRENGTH
    gs /= float((gs * LUM).sum())
    for p in layers:
        a = pngio.read(original(p))
        lin = dec(a[..., :3])
        L0 = (lin * LUM).sum(-1)
        # in Filmic's shoulder the light's colour is already pressed out of a pale colour, so the full gain there turns
        # cream green: the gain fades to HIGH of itself from display level FADE[0] to FADE[1]
        w = np.clip((FADE[1] - (a[..., :3] / 255.0 * LUM).sum(-1)) / (FADE[1] - FADE[0]), 0, 1)
        w = HIGH + (1 - HIGH) * w
        out = lin * gs ** w[..., None]
        out *= (L0 / np.maximum((out * LUM).sum(-1), 1e-9))[..., None]    # (the brightness of every pixel kept)
        a = a.copy()
        a[..., :3] = enc(out)
        pngio.write(p, a)
    info = dict(fade=FADE, high=HIGH, ref=ref, refPixels=int(n), gain=[round(x, 4) for x in g], strength=STRENGTH, applied=[round(x, 4) for x in gs], layers=len(layers))
    json.dump(info, open(os.path.join(CAT, "grade.json"), "w"), indent=1)
    print("GRADED", json.dumps(info), flush=True)

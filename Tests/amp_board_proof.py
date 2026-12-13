"""The Pedals page's board against the reference (Tests/amp_page.py section 12): art/pedal_proof.py's own functions put
the same pedals on the floor, and this compares the page's picture with them, pixel by pixel. Run by amp_page.py in
Blender's Python (pedal_proof.py needs bpy to read the layers):

    Blender -b --factory-startup -P Tests/amp_board_proof.py -- <ship folder> <render folder> <pedals.json> <page.png> <out folder>

pedals.json: the page's own description of its board (describe()["board"]["pedals"]): layout, paint, cap, light, lit and
the knobs' values in the layout's order. The page's picture is made with no name or words printed (`board shot <file>
noprint`): the proof's names come from Blender renders and the page sets its own type, so only the print differs.
Prints one line, PROOF {...}, with the differences: over the pedals' bodies (where the paint covers fully, so the floor's
JPEG, decoded by two different libraries, plays no part), and over the whole picture."""
import sys, os, json, runpy
import numpy as np

argv = sys.argv[sys.argv.index("--") + 1:]
SHIP, REND, SPEC, SHOT, OUT = argv[:5]
here = os.path.dirname(os.path.abspath(__file__))
sys.argv = [sys.argv[0], "--", SHIP, REND, OUT, "none"]          # (the proof's functions, and none of its pictures)
proof = runpy.run_path(os.path.join(os.path.dirname(here), "art", "pedal_proof.py"))

pedals = json.load(open(SPEC))
row = [(p["layout"], p["paint"], dict(values=p["values"], on=p["lit"], light=p["light"], cap=p["cap"])) for p in pedals]
ref = np.clip(np.round(proof["row"](row)), 0, 255)
page = proof["load"](SHOT)[..., :3].astype(np.float32)
proof["save"]("proof.png", ref)

B = proof["B"]
places = B["floor"]["places"][str(len(pedals))]
mask = np.zeros(ref.shape[:2], bool)
for p, x in zip(pedals, places):
    L = B["layouts"][str(p["layout"])]
    body = proof["ship"](L["paint"]["file"])
    x0, y0 = L["paint"]["at"][0] + int(round(x - 1120)), L["paint"]["at"][1]
    h, w = body.shape[:2]
    mask[y0:y0 + h, x0:x0 + w] |= body[..., 3] == 255

d = np.abs(page - ref) if page.shape == ref.shape else None
result = {"shape": list(page.shape), "refShape": list(ref.shape)}
if d is not None:
    body = d[mask]
    result.update(bodyMax=float(body.max()), bodyMean=float(body.mean()), bodyOver3=float((body > 3).mean()), bodyPixels=int(mask.sum()),
                  allMax=float(d.max()), allMean=float(d.mean()), allOver3=float((d > 3).mean()))
    diff = np.clip(d * 16, 0, 255)
    proof["save"]("difference_x16.png", diff)
print("PROOF " + json.dumps(result))   # (pedal_proof.py prints a "PROOF DONE" line of its own)

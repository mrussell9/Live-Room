#!/usr/bin/env python3
"""The room's file for pointing, labels and framing, beside the live export's models: <export>/room.json, in the layout
Source/StageScene.cpp Room::read takes (Tests/stage_scene.py room_file; Design/03-stage.md R16). Plain Python, no Blender.

    python3 art/room_file.py [<export folder, build-art/live>]

Read: art/stage/study.json (places and spots), art/stage/gear_shapes.json (each model's box and click shapes),
art/pedals.py board_pose (where a place's board lies), and the export's boards.json, controls.json, controls_more.json.
Places are written by study.json's `place` (d1, l1 to l3, r1 to r4), never by its `id` (b1, m1).

What Room::read does not read and is there for the engine: items' file (the model in the export, where there is one yet),
measured, pedals' words, readOut and place, and fade: the pieces of other places to fade out in a place's view, from
<export>/fade.json or art/stage/fade.json when the player views are settled; until then the file says so in `waiting`."""
import ast, json, math, os, sys

HERE = os.path.dirname(os.path.abspath(__file__))
OUT = sys.argv[1] if len(sys.argv) > 1 else os.path.join(HERE, "..", "build-art", "live")
load = lambda *p: json.load(open(os.path.join(*p)))
STUDY, GEAR = load(HERE, "stage", "study.json"), load(HERE, "stage", "gear_shapes.json")
BOARDS = {b["board"]: b for b in load(OUT, "boards.json")["boards"]}
CONTROLS = dict(load(OUT, "controls_more.json")["boards"], **{"tk_board.glb": load(OUT, "controls.json")["controls"]})
BOARD_IDS = {"tk_board.glb": "board_toneking", "boards/nolly_board.glb": "board_nolly",
             "boards/dg_board_b7k.glb": "board_darkglass_b7k", "boards/dg_board_vdu.glb": "board_darkglass_vdu"}
FILES = {"toneking_cream": "tk_combo_cream.glb", "strat": "strat_stand.glb", "mic": "mic_stand.glb"}
r4 = lambda v: [round(c, 4) for c in v]


def from_pedals(name):
    """A pure function of art/pedals.py without its bpy."""
    tree = ast.parse(open(os.path.join(HERE, "pedals.py")).read())
    f = next(n for n in tree.body if isinstance(n, ast.FunctionDef) and n.name == name)
    space = {"math": math, "radians": math.radians}
    exec(compile(ast.Module([f], []), "pedals.py", "exec"), space)
    return space[name]


def turned(p, deg):
    c, s = math.cos(math.radians(deg)), math.sin(math.radians(deg))
    return (p[0] * c - p[1] * s, p[0] * s + p[1] * c)


# ----------------------------------------------------------------------------- the models
def board_item(file, b):
    """One board: its pedals in signal order, a shape for each pedal and for every control of it."""
    shapes, pedals, tops = [], [], []
    share = [p["share"]["boxM"] for p in b["pedals"]]
    x0, y0, x1, y1 = min(s[0] for s in share), min(s[1] for s in share), max(s[3] for s in share), max(s[4] for s in share)
    par = {c["node"]: c.get("parameter") for c in CONTROLS[file]}
    for p in b["pedals"]:
        (w, d), P, tilt = p["sizeMm"], p["place"]["position"], p["place"]["tiltDeg"]
        c, s = math.cos(math.radians(tilt)), math.sin(math.radians(tilt))

        def at(x, y, z):                                   # millimetres on the face (y from the far edge, z over it) to the board's metres
            q = (d / 2 - y) / 1000, (p["faceMm"] + z) / 1000
            return [P[0] + x / 1000, P[1] + q[0] * c - q[1] * s, P[2] + q[0] * s + q[1] * c]
        pid = p["pedal"]
        pedals.append({"id": pid, "x0": round(P[0] - w / 2000, 4), "x1": round(P[0] + w / 2000, 4), "words": p["words"], "readOut": p.get("readOut"), "place": p["place"], "sizeMm": p["sizeMm"],
                       "faceMm": p["faceMm"]})
        shapes.append({"type": "box", "part": pid, "at": r4(at(0, d / 2, -p["faceMm"] / 2)), "size": r4((w / 1000, d / 1000, p["faceMm"] / 1000)), "tilt": tilt})
        tops += [at(0, 0, 0)[2], at(0, d, 0)[2]]
        for k in p["controls"]:
            name = par.get(k["node"]) or k["node"].rsplit(".", 1)[1]          # (the tap footswitch has no parameter: "delay/tap")
            part, top = "%s/%s" % (pid, name), k.get("topMm", 4.0)
            if "circle" in k["click"]:
                x, y, rad = k["click"]["circle"]
                shapes.append({"type": "cylinder", "part": part, "from": r4(at(x, y, 0)), "to": r4(at(x, y, top)), "radius": round(rad / 1000, 4), "node": k["node"]})
            else:
                x, y, bw, bh = k["click"]["box"]
                shapes.append({"type": "box", "part": part, "at": r4(at(x, y, top / 2)), "size": r4((bw / 1000, bh / 1000, top / 1000)), "tilt": tilt, "node": k["node"]})
    shapes.append({"type": "box", "at": r4(((x0 + x1) / 2, (y0 + y1) / 2, 0.028)), "size": r4((x1 - x0, y1 - y0, 0.05))})
    wide = max(max(abs(q["sizeMm"][1]) for q in b["pedals"]) / 2000, (y1 - y0) / 2)
    return {"id": BOARD_IDS[file], "kind": "board", "file": file, "measured": True, "keep": r4((x0, -wide - 0.03, 0, x1, wide + 0.03, 0.135)),
            "deck": r4((x0, y0, min(tops), x1, y1, max(tops))), "pedals": pedals, "shapes": shapes}


def items():
    out, by = [], {g["ids"][0]: g for g in GEAR["items"]}
    for g in GEAR["items"]:
        src = by[g["like"]] if "like" in g else g
        for i in g["ids"]:
            out.append({"id": i, "kind": g["kind"], "file": FILES.get(i), "measured": "like" not in g, "keep": src["keep"], "shapes": src["shapes"]})
    return out + [board_item(f, b) for f, b in BOARDS.items()]


# ----------------------------------------------------------------------------- the places
def hull(pts):
    pts = sorted(set((round(x, 3), round(y, 3)) for x, y in pts))
    side = lambda o, a, b: (a[0] - o[0]) * (b[1] - o[1]) - (a[1] - o[1]) * (b[0] - o[0])
    def half(ps):
        h = []
        for p in ps:
            while len(h) > 1 and side(h[-2], h[-1], p) <= 0:
                h.pop()
            h.append(p)
        return h[:-1]
    return half(pts) + half(pts[::-1])


def cut_away(a, b):
    """Both outlines (convex), parted where they overlap: along the line between their middles' nearest separation."""
    mid = lambda e: (sum(p[0] for p in e) / len(e), sum(p[1] for p in e) / len(e))
    (ax, ay), (bx, by) = mid(a), mid(b)
    n = (bx - ax, by - ay)
    far = math.hypot(*n)
    n = (n[0] / far, n[1] / far)
    on = lambda p: p[0] * n[0] + p[1] * n[1]
    hi, lo = max(map(on, a)), min(map(on, b))
    if hi <= lo or not touching(a, b):
        return a, b
    at = (hi + lo) / 2
    def clip(e, keep):
        out = []
        for p, q in zip(e, e[1:] + e[:1]):
            dp, dq = keep * (at - on(p)), keep * (at - on(q))
            if dp >= 0:
                out.append(p)
            if dp * dq < 0:
                t = dp / (dp - dq)
                out.append((round(p[0] + (q[0] - p[0]) * t, 3), round(p[1] + (q[1] - p[1]) * t, 3)))
        return out
    return clip(a, 1), clip(b, -1)


def touching(a, b):
    """Whether two convex outlines overlap by more than 2 mm (their corners are rounded)."""
    for e in (a, b):
        for p, q in zip(e, e[1:] + e[:1]):
            n = (q[1] - p[1], p[0] - q[0])
            far = math.hypot(*n) or 1.0
            n = (n[0] / far, n[1] / far)
            A, B = [x * n[0] + y * n[1] for x, y in a], [x * n[0] + y * n[1] for x, y in b]
            if max(A) <= min(B) + 0.002 or max(B) <= min(A) + 0.002:
                return False
    return True


def room():
    its, pose = items(), from_pedals("board_pose")
    largest = {}
    for i in its:
        k = largest.setdefault(i["kind"], list(i["keep"]))
        largest[i["kind"]] = [min(a, b) for a, b in zip(k[:3], i["keep"][:3])] + [max(a, b) for a, b in zip(k[3:], i["keep"][3:])]
    spots, edges, tags, high = [], {}, {}, {}
    (x0, x1), (y0, y1) = STUDY["room"]["usableFloor"]["x"], STUDY["room"]["usableFloor"]["y"]
    for st in STUDY["stations"]:
        pl = st["place"]
        mine = [{"id": "%s.%s" % (pl, q["kind"]), "station": pl, "kind": q["kind"], "pos": q["pos"], "yaw": q["yaw"], "house": "drums_blue" if q["kind"] == "kit" else ""} for q in st["spots"]]
        for q in st["spots"]:
            if q["kind"] == "stand":
                pos, yaw = pose(q, STUDY["boards"].get(st["id"]))
                mine.append({"id": pl + ".board", "station": pl, "kind": "board", "pos": r4((pos[0], pos[1], 0.0)), "yaw": round(yaw, 2), "house": ""})
        spots += mine
        pts = []
        for q in mine:
            if q["kind"] == "keys" and len(mine) > 2 and st["spots"][0]["kind"] != "keys":
                continue                                   # (a guitarist's place: the keyboard's spot is instead of theirs)
            k = largest[q["kind"]]
            for cx, cy in ((k[0] - .1, k[1] - .1), (k[3] + .1, k[1] - .1), (k[3] + .1, k[4] + .1), (k[0] - .1, k[4] + .1)):
                t = turned((cx, cy), q["yaw"])
                pts.append((min(x1, max(x0, q["pos"][0] + t[0])), min(y1, max(y0, q["pos"][1] + t[1]))))
        if pl == "d1":
            (cx, cy), (w, d, high[pl]) = STUDY["riser"]["centre"], STUDY["riser"]["size"]
            edges[pl] = [(cx - w / 2, cy - d / 2), (cx + w / 2, cy - d / 2), (cx + w / 2, cy + d / 2), (cx - w / 2, cy + d / 2)]
        else:
            edges[pl], high[pl] = hull(pts), 0.0
        main = [q for q in mine if q["kind"] in ("kit", "stand", "keys", "mic")]
        first = next(q for q in main if q["kind"] == STUDY_MAIN.get(pl, "stand"))
        tags[pl] = r4((first["pos"][0], first["pos"][1], high[pl] + 1.45))
    names = list(edges)
    for i, a in enumerate(names):
        for b in names[i + 1:]:
            if a == "d1" or b == "d1":                       # the riser keeps its own edge: only the floor place gives way
                o = b if a == "d1" else a
                if touching(edges["d1"], edges[o]):
                    edges[o] = beside(edges[o], edges["d1"])
            else:
                edges[a], edges[b] = cut_away(edges[a], edges[b])
    out = {"note": __doc__.split("\n\n")[0], "id": STUDY["id"], "spots": spots, "items": its,
           "patches": [{"station": p, "z": high[p], "edge": [r4(q) for q in edges[p]]} for p in names], "tags": tags}
    for f in (os.path.join(OUT, "fade.json"), os.path.join(HERE, "stage", "fade.json")):
        if os.path.exists(f):
            out["fade"] = json.load(open(f))
            break
    else:
        out["waiting"] = "fade: the pieces to fade in each place's view come with the revised player views"
    return out


STUDY_MAIN = {"d1": "kit", "r1": "keys"}                     # what a place's tag hangs over; elsewhere the guitar's stand


def beside(e, block):
    """A convex outline without the part that reaches over a rectangle: cut along the rectangle's side that leaves most."""
    xs, ys = [p[0] for p in block], [p[1] for p in block]
    best = []
    area = lambda e: abs(sum(p[0] * q[1] - q[0] * p[1] for p, q in zip(e, e[1:] + e[:1]))) / 2 if len(e) > 2 else 0
    for axis, at, sign in ((0, min(xs), 1), (0, max(xs), -1), (1, min(ys), 1), (1, max(ys), -1)):
        out = []
        for p, q in zip(e, e[1:] + e[:1]):
            dp, dq = sign * (at - p[axis]), sign * (at - q[axis])
            if dp >= 0:
                out.append(p)
            if dp * dq < 0:
                t = dp / (dp - dq)
                out.append((round(p[0] + (q[0] - p[0]) * t, 3), round(p[1] + (q[1] - p[1]) * t, 3)))
        best = max(best, out, key=area)
    return best


def check(r):
    """What is wrong with the file, against what Room::read and the design ask."""
    bad, ids = [], {i["id"] for i in r["items"]}
    places = {"d1", "l1", "l2", "l3", "r1", "r2", "r3", "r4"}
    for what, got in (("spots", {s["station"] for s in r["spots"]}), ("patches", {p["station"] for p in r["patches"]}), ("tags", set(r["tags"]))):
        if got != places:
            bad.append("%s are for %s" % (what, sorted(got)))
    if len({s["id"] for s in r["spots"]}) != len(r["spots"]):
        bad.append("two spots of one name")
    wanted = {i["id"] for i in load(HERE, "items.json")["items"] if i["kind"] in ("stand", "guitar", "bass", "amp", "kit", "keys", "mic") and not i.get("house") and not i["id"].startswith("house")}
    if wanted - ids:
        bad.append("no item for " + ", ".join(sorted(wanted - ids)))
    for s in r["spots"]:
        if s["house"] and s["house"] not in ids:
            bad.append(s["id"] + "'s own item is missing")
    for i in r["items"]:
        k = i["keep"]
        if not all(k[a] < k[a + 3] for a in range(3)):
            bad.append(i["id"] + ": its box is inside out")
        for s in i["shapes"]:
            if s["type"] not in ("box", "capsule", "cylinder"):
                bad.append(i["id"] + ": a shape of a kind not known")
        if i["kind"] == "board":
            px = [(p["x0"], p["x1"]) for p in i["pedals"]]
            if any(a[1] > b[0] for a, b in zip(px, px[1:])):
                bad.append(i["id"] + ": its pedals are not in order along the deck")
            parts = [s["part"] for s in i["shapes"] if "/" in s.get("part", "")]
            f = i["file"]
            if len(parts) != len(set(parts)) or len(parts) != sum(c["kind"] != "lamp" for c in CONTROLS[f]):
                bad.append("%s: %d control shapes for %d controls" % (i["id"], len(parts), sum(c["kind"] != "lamp" for c in CONTROLS[f])))
            for s in i["shapes"]:                            # every control lies on its own pedal and inside the board's box
                if "/" in s.get("part", ""):
                    p = next(q for q in i["pedals"] if q["id"] == s["part"].split("/")[0])
                    at = s.get("at") or s["to"]
                    if not (p["x0"] <= at[0] <= p["x1"] and k[1] <= at[1] <= k[4] and at[2] <= k[5]):
                        bad.append("%s: %s is off its pedal" % (i["id"], s["part"]))
    for n, a in enumerate(r["patches"]):
        if len(a["edge"]) < 3:
            bad.append(a["station"] + " has no floor")
        for b in r["patches"][n + 1:]:
            if touching(a["edge"], b["edge"]):
                bad.append("the floors of %s and %s overlap" % (a["station"], b["station"]))
        for s in r["spots"]:                                 # a place's own things stand on its own floor
            if s["station"] == a["station"] and s["kind"] in ("stand", "kit", "board", "mic", "amp") and not inside(s["pos"], a["edge"]):
                bad.append("%s is not on its place's floor" % s["id"])
    return bad


def inside(p, e):
    s = [(b[0] - a[0]) * (p[1] - a[1]) - (b[1] - a[1]) * (p[0] - a[0]) for a, b in zip(e, e[1:] + e[:1])]
    return all(v >= -1e-9 for v in s) or all(v <= 1e-9 for v in s)


if __name__ == "__main__":
    R = room()
    wrong = check(R)
    for w in wrong:
        print("WRONG: " + w)
    print("%d spots, %d items (%d measured), %d floors; %s" % (len(R["spots"]), len(R["items"]), sum(i["measured"] for i in R["items"]), len(R["patches"]), R.get("waiting", "fade lists in")))
    if wrong and "--force" not in sys.argv:
        sys.exit("not written")
    new = os.path.join(OUT, "room.json.new")
    json.dump(R, open(new, "w"), indent=1)
    os.replace(new, os.path.join(OUT, "room.json"))

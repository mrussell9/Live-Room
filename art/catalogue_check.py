"""The catalogue check (docs/rooms-plan.md 18, the art's own checks; step A3): refuses a live room's catalogue that the
app could draw wrong or half. Run it on every catalogue before it goes into Assets.

    python3 art/catalogue_check.py <catalogue dir> [<render dir> for the floor pedals' check]

Reads only PNG headers (the floor pedals' part needs numpy: Blender's python); a build tool in art/, never part of the app. Holds:
- the places: stage.json's room, stations (ids and names in order) and orders of preference are the app's table for
  that room (Source/StagePlaces.cpp), and every place has a floor patch and a name tag's anchor;
- no spot of the Small or Solo room has a house item (rooms-plan 12.3);
- the storage area (rooms-plan 12; the architect's guarantee): rack slots are store.rack1..store.rackN with no gap,
  every slot has all six instruments the app can store (strat, lespaul, es335, acoustic, pbass, pjbass), each with its
  beauty, shadow and hit mask; there is a rack frame (store.rack, kind rackframe, item rack) wherever there are slots,
  and no frame without slots; the wall spots are store.wall1..K with the keyboard; store.cases has drum_cases;
- each stool spot (<place>.stool, kind stool, item stool) is at a place that has a stand;
- every amp spot has every amp look the Big room's shipped catalogue has (look-alikes included), every lead and board
  spot every lead and chain it has (rooms-plan 12.4, A3);
- every layer named in stage.json has its files, each the size its box says (a hit mask at its hitScale); draw orders
  are unique; a place's amp, lead, stand, board are drawn in that order;
- preview.jpg is there, about 5:3 (Design/09-rooms.md R14);
- with a render dir: the floor pedals (art/floor_pedals_merge.py check).
Prints every problem; exits 1 if there is any.
"""
import sys, os, json, re, struct, math

HERE = os.path.dirname(os.path.abspath(__file__))
REPO = os.path.dirname(HERE)
CLICKED = ("stand", "amp", "keys", "mic", "kit", "rack", "wall", "cases")     # (a hit mask each; leads, chains, frame, stool: none)
STORED = ["strat", "lespaul", "es335", "acoustic", "pbass", "pjbass"]


def png_size(path):
    with open(path, "rb") as f:
        head = f.read(24)
    assert head[:8] == b"\x89PNG\r\n\x1a\n", path
    return struct.unpack(">II", head[16:24])


def jpeg_size(path):
    with open(path, "rb") as f:
        data = f.read()
    i = 2
    while i < len(data):
        if data[i] != 0xFF:
            i += 1
            continue
        m = data[i + 1]
        if m in (0xC0, 0xC1, 0xC2):
            h, w = struct.unpack(">HH", data[i + 5:i + 9])
            return w, h
        i += 2 + struct.unpack(">H", data[i + 2:i + 4])[0]
    return None


def app_table(room):
    """The app's table of places for a room id, from Source/StagePlaces.cpp (as art/stage_catalogue.py reads it)."""
    src = open(os.path.join(REPO, "Source", "StagePlaces.cpp")).read()
    body = next(b for b in re.split(r"\nPlan make\w+\(\)", src) if 'p.roomId = "%s"' % room in b)
    body = body[:body.index("return p;")]
    rows = re.findall(r'\{ "(\w+)",\s*"([^"]+)",\s*(?:\{[^}]*\}|\w+),\s*"(\w+)",\s*(?:"[^"]*"|\{\})\s*\}', body)
    prefer = {}
    for stmt in body.split(";"):
        for key in re.findall(r"p\.(drums|guitar|bass|keys|vocals)\s*=", stmt):
            prefer[key] = re.findall(r'"(\w+)"', stmt[stmt.rindex("="):])
    return rows, prefer


def check(cat, render=None):
    S = json.load(open(os.path.join(cat, "stage.json")))
    bad = []
    room = S.get("room")
    # ---------------------------------------------------------------- the places
    try:
        rows, prefer = app_table(room)
    except StopIteration:
        rows, prefer = None, None
        bad.append("room %r is not a room of Source/StagePlaces.cpp" % room)
    if rows is not None:
        if [(i, n) for i, n, _ in rows] != [(s["id"], s["name"]) for s in S["stations"]]:
            bad.append("stations %s, the app's %s" % ([(s["id"], s["name"]) for s in S["stations"]], [(i, n) for i, n, _ in rows]))
        if prefer != S.get("prefer"):
            bad.append("orders of preference %s, the app's %s" % (S.get("prefer"), prefer))
    for st in S["stations"]:
        if not st.get("tagAnchor"):
            bad.append("%s: no name tag's anchor" % st["id"])
        if not st.get("floor") or not os.path.exists(os.path.join(cat, st["floor"]["png"])):
            bad.append("%s: no floor patch" % st["id"])
    spots = {s["id"]: s for s in S["spots"]}
    layers = S["layers"]
    if room in ("small-a", "solo-a"):
        for s in S["spots"]:
            if s.get("house"):
                bad.append("%s: a house item in a room that holds only the band's gear" % s["id"])
    # ---------------------------------------------------------------- the storage area
    slots = sorted((s for s in S["spots"] if s["kind"] == "rack"), key=lambda s: s["id"])
    nums = []
    for s in slots:
        m = re.fullmatch(r"store\.rack(\d+)", s["id"])
        if not m or s["station"] != "store":
            bad.append("%s: a rack slot must be store.rack<n> in the store" % s["id"])
            continue
        nums.append(int(m.group(1)))
        for item in STORED:
            if item not in layers.get(s["id"], {}):
                bad.append("%s: no %s (every slot has all six instruments)" % (s["id"], item))
            elif not os.path.exists(os.path.join(cat, "layers", s["id"], item + ".hit.png")):
                bad.append("%s %s: no hit mask" % (s["id"], item))
    if sorted(nums) != list(range(1, len(nums) + 1)):
        bad.append("rack slots %s: not 1 to %d with no gap" % (sorted(nums), len(nums)))
    frame = spots.get("store.rack")
    if nums and not (frame and frame["kind"] == "rackframe" and "rack" in layers.get("store.rack", {})):
        bad.append("rack slots but no rack frame (store.rack, kind rackframe, item rack)")
    if frame and not nums:
        bad.append("a rack frame with no slots")
    if frame and nums and frame["order"] > min(spots["store.rack%d" % n]["order"] for n in nums):
        bad.append("the rack frame is drawn after one of its instruments")
    walls = sorted(int(s["id"][len("store.wall"):]) for s in S["spots"] if s["kind"] == "wall")
    if walls != list(range(1, len(walls) + 1)):
        bad.append("wall spots %s: not 1 to %d" % (walls, len(walls)))
    for k in walls:
        if "keys" not in layers.get("store.wall%d" % k, {}):
            bad.append("store.wall%d: no keyboard" % k)
    if "store.cases" in spots and "drum_cases" not in layers.get("store.cases", {}):
        bad.append("store.cases: no drum_cases")
    for s in S["spots"]:
        if s["kind"] in ("rack", "rackframe", "wall", "cases") and s["station"] != "store":
            bad.append("%s: storage not in the store" % s["id"])
    # ---------------------------------------------------------------- stools
    art = {st["id"]: st["art"] for st in S["stations"]}
    for s in S["spots"]:
        if s["kind"] != "stool":
            continue
        if "stool" not in layers.get(s["id"], {}):
            bad.append("%s: no stool picture" % s["id"])
        if s["station"] not in art or not any(t["station"] == s["station"] and t["kind"] == "stand" for t in S["spots"]):
            bad.append("%s: at no place with a stand" % s["id"])
    # ---------------------------------------------------------------- every amp look the Big room has
    big = json.load(open(os.path.join(REPO, "Assets", "stage", "catalogue", "stage.json")))
    want = {}
    for kind in ("amp", "lead", "board"):
        sets = [set(big["layers"].get(s["id"], {})) for s in big["spots"] if s["kind"] == kind]
        want[kind] = set.intersection(*sets) if sets else set()
    for s in S["spots"]:
        if s["kind"] in want:
            missing = sorted(want[s["kind"]] - set(layers.get(s["id"], {})))
            if missing:
                bad.append("%s: %d of the Big room's %s pictures missing (%s)" % (s["id"], len(missing), s["kind"], ", ".join(missing[:6])))
    # ---------------------------------------------------------------- files, sizes, orders
    n = 0
    for sid, items in layers.items():
        if sid not in spots:
            bad.append("%s: layers for a spot that is not listed" % sid)
            continue
        for item, v in items.items():
            d = os.path.join(cat, "layers", sid)
            checks = [(item + ".png", v["box"][2:], 1)]
            checks.append((v.get("shadow", item + ".shadow.png"), v["shadowBox"][2:], 1))
            if v.get("hit") or v.get("hitBox"):
                pass                                              # (the floor pedals' half-size masks: their own check)
            elif os.path.exists(os.path.join(d, item + ".hit.png")) or spots[sid]["kind"] in CLICKED:
                checks.append((item + ".hit.png", v["box"][2:], v.get("hitScale", 4)))
            for f, (w, h), sc in checks:
                p = os.path.join(d, f)
                if not os.path.exists(p):
                    bad.append("%s %s: missing" % (sid, f))
                    continue
                got = png_size(p)
                if got != (math.ceil(w / sc), math.ceil(h / sc)):
                    bad.append("%s %s: %s, its box says %s" % (sid, f, got, (math.ceil(w / sc), math.ceil(h / sc))))
                n += 1
    o = [s["order"] for s in S["spots"]]
    if len(set(o)) != len(o):
        bad.append("two spots share a draw order")
    for st in S["stations"]:
        chain = [spots[st["art"] + "." + k]["order"] for k in ("amp", "lead", "stand", "board") if st["art"] + "." + k in spots]
        if chain != sorted(chain):
            bad.append("%s: amp, lead, stand, board not drawn in that order" % st["id"])
    # ---------------------------------------------------------------- the picker's picture
    pv = os.path.join(cat, "preview.jpg")
    if not os.path.exists(pv):
        bad.append("no preview.jpg")
    else:
        wh = jpeg_size(pv)
        if not wh or abs(wh[0] / wh[1] - 5 / 3) > 0.02 or not 600 <= wh[0] <= 1000:
            bad.append("preview.jpg is %s: about 800 x 480 wanted" % (wh,))
    ok = not bad
    if render:
        sys.path.insert(0, HERE)
        import floor_pedals_merge
        ok = floor_pedals_merge.check(cat, render) and ok
    print("CATALOGUE CHECK %s (%s): %d places, %d spots, %d rack slots, %d files read; %s" % (
        cat, room, len(S["stations"]), len(S["spots"]), len(nums), n, "all good" if not bad else "%d problems:\n  " % len(bad) + "\n  ".join(bad)))
    return ok and not bad


if __name__ == "__main__":
    sys.exit(0 if check(os.path.abspath(sys.argv[1]), os.path.abspath(sys.argv[2]) if len(sys.argv) > 2 else None) else 1)

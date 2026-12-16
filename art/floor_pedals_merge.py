"""The floor pedals into a shipped catalogue, and the catalogue check (docs/room-pedals-plan.md step 4, section 12's art row).

    python3 art/floor_pedals_merge.py merge <app copy> <shipped catalogue>      # after art/floor_pedals_post.py
    python3 art/floor_pedals_merge.py check <shipped catalogue> <render dir>    # the catalogue check, any time after

merge: the app copy's pedal spots (<place>.pedal1-6: nam_pedal_1-4 .png and .paint.png, body.shadow.png, body.hit.png)
are copied in; at each <place>.board the chains nam_board_1-6 (beauty and shadow) take the place of the old count
pictures with pedals in them, whose hit masks go (a chain is nothing to point at); stage.json gains the spots, their
layers, the board spots' new entries, the place's six spots in its oneOf group, the "pedals" block and "pedalsTruth".
Everything else in the catalogue is left as it is. Prints the files and bytes added, replaced and removed.

check: every place with a board spot has six pedal spots of kind pedal, at its station, drawn after its instrument and
before its chain; each has the four bodies with both files, one shadow and one hit mask, every size as its box says;
the chains 1-6 are there without hit masks; the "pedals" block is there and its geometry is the render's (checks/fit.json);
the fit found nothing drawn before a pedal in front of it, no pedal drawn in the wrong order, and the clear floor kept.
Not bpy: a build tool in art/, never part of the app.
"""
import sys, os, json, shutil, math
import numpy as np

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import pngio

BODIES = ["nam_pedal_%d" % k for k in range(1, 5)]
CHAINS = ["nam_board_%d" % n for n in range(1, 7)]


def places_of(J):
    return sorted(s["id"][:-len(".board")] for s in J["spots"] if s["kind"] == "board")


def merge(app, ship):
    A = json.load(open(os.path.join(app, "stage.json")))
    S = json.load(open(os.path.join(ship, "stage.json")))
    added = replaced = removed = 0
    bytes_added = bytes_removed = 0

    def put(src, dst):
        nonlocal added, replaced, bytes_added, bytes_removed
        if os.path.exists(dst):
            replaced += 1
            bytes_removed += os.path.getsize(dst)
        else:
            added += 1
        shutil.copyfile(src, dst)
        bytes_added += os.path.getsize(dst)

    for sid, items in A["layers"].items():
        if ".pedal" in sid:
            d = os.path.join(ship, "layers", sid)
            os.makedirs(d, exist_ok=True)
            for f in sorted(os.listdir(os.path.join(app, "layers", sid))):
                put(os.path.join(app, "layers", sid, f), os.path.join(d, f))
            S["layers"][sid] = items
        elif sid.endswith(".board"):
            d = os.path.join(ship, "layers", sid)
            for item in CHAINS:
                if item not in items:
                    continue
                for ext in (".png", ".shadow.png"):
                    put(os.path.join(app, "layers", sid, item + ext), os.path.join(d, item + ext))
                hit = os.path.join(d, item + ".hit.png")
                if os.path.exists(hit):
                    removed += 1
                    bytes_removed += os.path.getsize(hit)
                    os.remove(hit)
                v = dict(items[item])
                v.pop("hitScale", None)
                S["layers"][sid][item] = v
    have = {s["id"] for s in S["spots"]}
    for s in A["spots"]:
        if s["kind"] == "pedal":
            if s["id"] in have:
                S["spots"] = [t for t in S["spots"] if t["id"] != s["id"]]
            S["spots"].append(s)
    S["spots"].sort(key=lambda s: s["order"])
    assert len({s["order"] for s in S["spots"]}) == len(S["spots"]), "two spots share a draw order"
    for g in S.get("oneOf", []):
        for p in places_of(S):
            if p + ".board" in g:
                for k in range(1, 7):
                    if "%s.pedal%d" % (p, k) not in g:
                        g.append("%s.pedal%d" % (p, k))
    S["pedals"] = A["pedals"]
    S["pedalsTruth"] = A["pedalsTruth"]
    tmp = os.path.join(ship, "stage.json.new")
    json.dump(S, open(tmp, "w"), indent=1)
    os.replace(tmp, os.path.join(ship, "stage.json"))
    print("MERGE %s: %d files added, %d replaced, %d removed; %.2f MB written, %.2f MB replaced or removed" % (
        ship, added, replaced, removed, bytes_added / 1e6, bytes_removed / 1e6))


def size_of(path):
    a = pngio.read(path)
    return a.shape[1], a.shape[0]


def check(ship, render):
    S = json.load(open(os.path.join(ship, "stage.json")))
    fit = json.load(open(os.path.join(render, "checks", "fit.json")))
    order = {s["id"]: s for s in S["spots"]}
    bad = []
    P = S.get("pedals")
    if not P:
        bad.append("no pedals block")
    else:
        if P.get("spots") != 6 or P.get("bodies") != BODIES:
            bad.append("pedals block: spots or bodies")
        if P.get("geometry") != fit["geometry"]:
            bad.append("geometry %s, the render's %s" % (P.get("geometry"), fit["geometry"]))
        t = P["tint"]
        v = t["curve"]["values"]
        if len(v) != 1025 or any(b < a for a, b in zip(v, v[1:])) or not (0 <= v[0] <= v[-1] <= 1):
            bad.append("curve: 1025 rising values 0 to 1")
        if len(t["grade"]["gain"]) != 3:
            bad.append("grade gain")
    n_files = 0
    for p in places_of(S):
        lay = S["layers"]
        st = order[p + ".board"]["station"]
        lo = max(order[p + "." + k]["order"] for k in ("stand", "amp", "lead") if p + "." + k in order)
        for k in range(1, 7):
            sid = "%s.pedal%d" % (p, k)
            if sid not in order or order[sid]["kind"] != "pedal" or order[sid]["station"] != st:
                bad.append(sid + ": spot")
                continue
            if not lo < order[sid]["order"] < order[p + ".board"]["order"]:
                bad.append(sid + ": order %d not between %d and %d" % (order[sid]["order"], lo, order[p + ".board"]["order"]))
            d = os.path.join(ship, "layers", sid)
            for f in ("body.shadow.png", "body.hit.png"):
                if not os.path.exists(os.path.join(d, f)):
                    bad.append(sid + ": " + f)
            for b in BODIES:
                v = lay.get(sid, {}).get(b)
                if not v:
                    bad.append("%s %s: no layer" % (sid, b))
                    continue
                if not (v.get("paint") and v.get("shadow") == "body.shadow.png" and v.get("hit") == "body.hit.png" and v.get("hitScale") == 2
                        and len(v.get("lightColour", [])) == 3 and len(v.get("sheenColour", [])) == 3 and v.get("hitBox")):
                    bad.append("%s %s: words" % (sid, b))
                for f, box in ((b + ".png", v["box"]), (b + ".paint.png", v["box"])):
                    fp = os.path.join(d, f)
                    if not os.path.exists(fp):
                        bad.append("%s %s missing" % (sid, f))
                    elif size_of(fp) != tuple(box[2:]):
                        bad.append("%s %s: %s, box %s" % (sid, f, size_of(fp), box[2:]))
                    n_files += 1
                if os.path.exists(os.path.join(d, "body.shadow.png")) and size_of(os.path.join(d, "body.shadow.png")) != tuple(v["shadowBox"][2:]):
                    bad.append("%s shadow size" % sid)
                if os.path.exists(os.path.join(d, "body.hit.png")) and size_of(os.path.join(d, "body.hit.png")) != (math.ceil(v["hitBox"][2] / 2), math.ceil(v["hitBox"][3] / 2)):
                    bad.append("%s hit size %s, hitBox %s" % (sid, size_of(os.path.join(d, "body.hit.png")), v["hitBox"]))
            n_files += 2
        d = os.path.join(ship, "layers", p + ".board")
        for c in CHAINS:
            v = S["layers"][p + ".board"].get(c)
            if not v or not all(os.path.exists(os.path.join(d, c + e)) for e in (".png", ".shadow.png")):
                bad.append("%s.board %s missing" % (p, c))
                continue
            if os.path.exists(os.path.join(d, c + ".hit.png")) or "hitScale" in v:
                bad.append("%s.board %s has a hit mask" % (p, c))
            if size_of(os.path.join(d, c + ".png")) != tuple(v["box"][2:]):
                bad.append("%s.board %s size" % (p, c))
            n_files += 2
        f = fit.get(p)
        if not f:
            bad.append(p + ": not in the fit")
        elif f["inFrontOfPedals"] or f["pedalOrderWrong"]:
            bad.append("%s: fit %s, order wrong %d" % (p, f["inFrontOfPedals"], f["pedalOrderWrong"]))
        g = [g for g in S.get("oneOf", []) if p + ".board" in g]
        if g and not all("%s.pedal%d" % (p, k) in g[0] for k in range(1, 7)):
            bad.append(p + ": oneOf")
    if fit.get("checkPlaces"):
        bad.append("clear floor: %s" % fit["checkPlaces"])
    if not fit["local"]["inClear"]:
        bad.append("the six outside the clear floor")
    print("CHECK %s: %d places, %d pedal and chain files, %s" % (ship, len(places_of(S)), n_files, "all good" if not bad else "%d problems:\n  " % len(bad) + "\n  ".join(bad)))
    return not bad


if __name__ == "__main__":
    if sys.argv[1] == "merge":
        merge(os.path.abspath(sys.argv[2]), os.path.abspath(sys.argv[3]))
    else:
        sys.exit(0 if check(os.path.abspath(sys.argv[2]), os.path.abspath(sys.argv[3])) else 1)

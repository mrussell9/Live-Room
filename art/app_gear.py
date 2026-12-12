# The equipment room (version 2: three places and the kit) in the app's own pictures, with its clicks: a silent test copy
# with its own data folder (Tests/lr.py; never the real app; waits while another copy runs).
#   python3 art/app_gear.py <live room catalogue> <equipment room catalogue> <output folder>
# A guitarist with an electric (live), an acoustic (standby) and a microphone; a drummer given a bass on its 8x10, a
# guitar on a 4x12 stack and another on a combo, so the kit stands behind a stack (equipment.json's full3). For each:
# the room as drawn (pieces, which are faded, which outlined), a picture, and a click on every piece to see what it opens.
import json, os, shutil, sys, time
sys.path.insert(0, os.path.join(os.path.dirname(os.path.dirname(os.path.abspath(__file__))), "Tests"))
import lr
import stage_leads as L

ART, EQ, OUT = (os.path.abspath(a) for a in sys.argv[1:4])
os.makedirs(OUT, exist_ok=True)
for _ in range(240):
    if not lr.running_test_copies():
        break
    time.sleep(5)
shutil.rmtree(lr.DATA, ignore_errors=True)
os.makedirs(lr.DATA)
if os.path.exists(lr.REAL + "/plugins.xml"):
    shutil.copy(lr.REAL + "/plugins.xml", lr.DATA + "/plugins.xml")
shutil.rmtree(L.DRIVE, ignore_errors=True)
os.makedirs(L.DRIVE)
os.environ.update(LIVEROOM_STUDIO_TEST=L.DRIVE, LIVEROOM_STAGE_ART=ART, LIVEROOM_EQUIPMENT_ART=EQ, LIVEROOM_PLUGIN_PLACEHOLDER="1")
fails = []


def check(what, ok, detail=""):
    print(("ok    " if ok else "FAIL  ") + what + ((" | %s" % (detail,)) if detail != "" and not ok else ""), flush=True)
    if not ok:
        fails.append(what)


def dump():
    f = L.DRIVE + "/gear.json"
    if os.path.exists(f):
        os.remove(f)
    L.run("do stagetab dump " + f)
    return json.load(open(f))


def room():
    r = {}
    for _ in range(60):
        r = dump()["screen"]["room"]
        if not r.get("busy") and r.get("drawn") is not None:
            return r
        time.sleep(0.3)
    return r


def faded(r):
    return {d.split(" ")[0] for d in (r.get("drawn") or "").split(", ") if d.endswith(" faded")}


def clicks(name, rid):
    """Each piece clicked where a pointer can really reach it; what the screen shows after."""
    r = room()
    for p in r["pieces"]:
        L.run("do stagetab select %d" % rid, "wait 900")
        ok = L.run("do stagetab screen room click " + p["spot"], "wait 900")
        s = dump()["screen"]
        got = (s["view"], (s.get("plugin") or {}).get("member"), (s.get("gear") or {}).get("shown"))
        print("      click %-10s %-24s (instrument %s) -> view %s, plugin of %s, gear shows %s" % (p["spot"], p["item"], p["member"], *got), flush=True)
        if p["spot"].split(".")[1] in ("amp", "kit", "stand", "keys", "mic"):
            check("%s: a click on %s reaches it and is about instrument %s" % (name, p["spot"], p["member"]), ok and p["member"] in got[1:], got)
        L.run("do stagetab key escape", "wait 500", "do stagetab screen gear back", "wait 500")


lr.start(wait_for_kit=False)
try:
    time.sleep(2)
    L.run("do tab stage", "size 1440 900", "wait 600")
    # a guitarist: electric (live), acoustic (standby), vocals
    g, electric = L.add("Guitar", "Tone King")
    acoustic = L.attach(g, "Guitar", "Tone King", acoustic=True)
    vocal = L.attach(g, "Vocals")
    L.run("do stagetab live %d" % electric, "wait 500")
    # a drummer with a bass, a guitar on a stack and a guitar on a combo
    d, kit = L.add("Drums")
    bass = L.attach(d, "Bass", "Darkglass")
    stack = L.attach(d, "Guitar", "Nolly")
    combo = L.attach(d, "Guitar", "Tone King")
    time.sleep(3)
    state = {r["id"]: r for m in L.members() for r in m["rig"]}
    print("instruments:", {k: (v.get("label"), v.get("type"), v.get("plugin"), v.get("live")) for k, v in state.items()}, flush=True)

    for name, rid, others in (("guitarist", electric, (acoustic, vocal)), ("drummer", kit, (bass, stack, combo))):
        L.run("do stagetab select %d" % rid, "wait 2500")
        r = room()
        spots = {p["spot"]: (p["item"], p["member"]) for p in r["pieces"]}
        print(name, "pieces:", spots, "\n   drawn:", r.get("drawn"), "\n   outlined:", r.get("outlined"), flush=True)
        check("%s: every instrument of the player has its place" % name, {rid, *others} <= {m for _, m in spots.values()}, spots)
        check("%s: the chosen one is outlined, and only it" % name, r.get("outlined") and all(spots[s][1] == rid for s in r["outlined"].split(", ") if s in spots), r.get("outlined"))
        # a microphone is always live (it has no standby), so it is never faded; leads fade with their instrument
        check("%s: what is not chosen is faded, but not a microphone" % name, {s for s, (_, m) in spots.items() if m != rid and not s.endswith((".lead", ".mic"))} <= faded(r)
              and not any(s.endswith(".mic") for s in faded(r)), (faded(r), spots))
        L.run("shot %s/%s-gear.png" % (OUT, name), "do stagetab room picture %s/%s-room.png" % (OUT, name))
        clicks(name, rid)
    L.run("do stagetab select none", "do stagetab quiet", "wait 2500", "shot %s/live-room-window.png" % OUT, "do stagetab room picture %s/live-room.png" % OUT)
finally:
    lr.stop()
print("%d failed" % len(fails))

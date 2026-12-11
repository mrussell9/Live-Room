# The app's own pictures of the rendered room, to hold beside the truth pictures: bands of three, five and eight in a
# silent test copy with its own data folder (Tests/lr.py; never the real app; waits while another copy runs).
#   python3 art/app_pictures.py <live room catalogue> <output folder> [equipment room catalogue]
import json, os, shutil, sys, time
sys.path.insert(0, os.path.join(os.path.dirname(os.path.dirname(os.path.abspath(__file__))), "Tests"))
import lr
import stage_leads as L

ART, OUT = os.path.abspath(sys.argv[1]), os.path.abspath(sys.argv[2])
EQ = os.path.abspath(sys.argv[3]) if len(sys.argv) > 3 else None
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
os.environ.update(LIVEROOM_STUDIO_TEST=L.DRIVE, LIVEROOM_STAGE_ART=ART, LIVEROOM_PLUGIN_PLACEHOLDER="1")
if EQ:
    os.environ["LIVEROOM_EQUIPMENT_ART"] = EQ


def look(name):
    L.run("do stagetab select none", "do stagetab quiet", "wait 1500")
    f, d = L.DRIVE + "/look.json", {}
    for _ in range(60):
        if os.path.exists(f):
            os.remove(f)
        L.run("do stagetab dump " + f)
        d = json.load(open(f))
        v = d.get("roomView", {})
        if not v.get("busy") and v.get("frame", {}).get("current"):
            break
        time.sleep(0.5)
    print(name, "photoreal", d.get("photoreal"), " ".join("%s=%s" % (p["spot"], p["item"]) for p in d.get("roomView", {}).get("pieces", [])), flush=True)
    L.run("shot %s/%s-window.png" % (OUT, name), "do stagetab room picture %s/%s-room.png" % (OUT, name))


lr.start(wait_for_kit=False)
try:
    time.sleep(2)
    L.run("do tab stage", "size 1440 900", "wait 600")
    first, _ = L.add("Guitar", "Tone King")
    L.add("Bass", "Darkglass")
    L.add("Drums")
    time.sleep(3)
    look("three")
    L.add("Vocals")
    L.add("Guitar", "Nolly")
    time.sleep(3)
    look("five")
    L.add("Vocals")
    L.add("Keys")
    L.add("Guitar", acoustic=True)
    time.sleep(3)
    look("eight")
    if EQ:
        L.run("do stagetab select %d" % first, "wait 2500", "shot %s/gear-window.png" % OUT)
finally:
    lr.stop()

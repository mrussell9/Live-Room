"""Downloads the free materials the studio room is built from into Assets/room/.

    python3 art/fetch_room_assets.py

Textures come from Poly Haven (CC0); the carpet photographs are from the
Metropolitan Museum of Art's open-access collection via Wikimedia Commons (CC0).
Each asset goes into its own folder. Files that are already present are skipped.
"""
import json, os, sys, urllib.parse, urllib.request

ROOT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "Assets", "room")
AGENT = {"User-Agent": "LiveRoomArtBuild/1.0"}

TEXTURES = ["dark_wooden_planks", "raw_plank_wall", "weathered_brown_planks", "white_plaster_02"]
MODELS = []   # no furniture: the room is just walls, rugs and sound treatment
RUGS = {   # folder name -> Wikimedia Commons file title
    "rug_kashan_a": "File:Silk Kashan Carpet MET DT5450.jpg",
    "rug_kashan_b": "File:Silk Kashan Carpet MET DP227051.jpg",
    "rug_kashan_c": "File:Silk Kashan Carpet MET DT5436.jpg",
}


def get_json(url):
    with urllib.request.urlopen(urllib.request.Request(url, headers=AGENT), timeout=60) as r:
        return json.load(r)


def download(url, path):
    if os.path.exists(path) and os.path.getsize(path) > 0:
        return 0
    os.makedirs(os.path.dirname(path), exist_ok=True)
    with urllib.request.urlopen(urllib.request.Request(url, headers=AGENT), timeout=180) as r, open(path, "wb") as f:
        data = r.read()
        f.write(data)
    return len(data)


total = 0

for name in TEXTURES:
    files = get_json("https://api.polyhaven.com/files/" + name)
    for kind, short in (("Diffuse", "diffuse"), ("nor_gl", "normal"), ("Rough", "rough")):
        entry = files[kind]["2k"]
        entry = entry.get("jpg") or entry.get("png")
        ext = os.path.splitext(entry["url"])[1]
        total += download(entry["url"], os.path.join(ROOT, name, short + ext))
    print("texture", name)

for name in MODELS:
    files = get_json("https://api.polyhaven.com/files/" + name)["gltf"]
    entry = (files.get("1k") or files.get("2k"))["gltf"]
    folder = os.path.join(ROOT, name)
    total += download(entry["url"], os.path.join(folder, name + ".gltf"))
    for relative, extra in entry.get("include", {}).items():
        target = os.path.normpath(os.path.join(folder, relative))
        if not target.startswith(os.path.normpath(folder)):   # never write outside the asset's own folder
            continue
        total += download(extra["url"], target)
    print("model", name)

for folder, title in RUGS.items():
    info = get_json("https://commons.wikimedia.org/w/api.php?format=json&action=query&prop=imageinfo&iiprop=url&iiurlwidth=1600&titles="
                    + urllib.parse.quote(title))
    page = next(iter(info["query"]["pages"].values()))
    total += download(page["imageinfo"][0]["thumburl"], os.path.join(ROOT, folder, "carpet.jpg"))
    print("rug", folder)

print("downloaded %.1f MB" % (total / 1e6))

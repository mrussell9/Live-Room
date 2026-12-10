#!/usr/bin/env python3
"""Writes a .glb again without the pictures inside it: shapes, materials and names stay, each picture keeps its place in
the list (so compressed/<model>.image<n>.ktx still belongs to picture n) but no longer has any bytes in the file.

    python3 Tests/stage_live_shapes.py <model.glb> <out.glb>

Why (plan 9.11): the live room reads a model file whole, and the engine's glTF reader copies it twice more while it
loads; the trial room.glb is 80 MB, 60 of them PNG pictures the engine never opens once the compressed copies exist.
Those copies are freed after loading but stay in the app's footprint. Run Tests/stage_live_compress first: a model
written by this step can only be drawn with the compressed copies. L0's stand-in for what the export should write."""
import json, struct, sys

src, out = sys.argv[1], sys.argv[2]
data = open(src, 'rb').read()
assert data[:4] == b'glTF', src + ' is not a .glb'
n = struct.unpack('<I', data[12:16])[0]
doc = json.loads(data[20:20 + n])
bin_at = 20 + n + 8
bin_len = struct.unpack('<I', data[20 + n:24 + n])[0]
old = data[bin_at:bin_at + bin_len]

drop = {im['bufferView'] for im in doc.get('images', []) if 'bufferView' in im}
new, moved, views = bytearray(), {}, []
for i, view in enumerate(doc['bufferViews']):
    if i in drop: continue
    while len(new) % 4: new += b'\x00'
    kept = dict(view); start = view.get('byteOffset', 0)
    kept['byteOffset'] = len(new); new += old[start:start + view['byteLength']]
    moved[i] = len(views); views.append(kept)
while len(new) % 4: new += b'\x00'

def renumber(node):
    if isinstance(node, dict):
        for key, value in list(node.items()):
            if key == 'bufferView' and isinstance(value, int): node[key] = moved[value]
            else: renumber(value)
    elif isinstance(node, list):
        for value in node: renumber(value)

for im in doc.get('images', []):
    if im.pop('bufferView', None) is not None: im['extras'] = dict(im.get('extras') or {}, pictureLeftOut=True)
renumber(doc)
doc['bufferViews'] = views
doc['buffers'][0]['byteLength'] = len(new)
text = json.dumps(doc, separators=(',', ':')).encode()
text += b' ' * ((4 - len(text) % 4) % 4)
open(out, 'wb').write(b'glTF' + struct.pack('<II', 2, 12 + 8 + len(text) + 8 + len(new)) + struct.pack('<I4s', len(text), b'JSON') + text
                      + struct.pack('<I4s', len(new), b'BIN\x00') + bytes(new))
print('%s: %.1f MB -> %s: %.1f MB (%d pictures left out)' % (src, len(data) / 1e6, out, (28 + len(text) + len(new)) / 1e6, len(drop)))

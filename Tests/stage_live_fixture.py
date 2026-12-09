# A tiny exported room made by hand, with no Blender: one floor of 4 m by 4 m in the study's coordinates (centred on
# x 0, y 4), a chequered colour map, a second set of texture coordinates, and a lightmap named in the node's extras, as
# art/live_export.py writes them. For checking the engine's side of the lightmapped room (Source/StageLive.mm) by itself:
# the floor must come out chequered, bright at the back left and dark at the front right.
#   python3 Tests/stage_live_fixture.py <folder>
import json, os, struct, sys, zlib

out = sys.argv[1]
os.makedirs(out, exist_ok=True)

def png(w, h, pixel):
    rows = b''.join(b'\x00' + bytes(c for x in range(w) for c in pixel(x, y)) for y in range(h))
    chunk = lambda kind, data: struct.pack('>I', len(data)) + kind + data + struct.pack('>I', zlib.crc32(kind + data) & 0xffffffff)
    return b'\x89PNG\r\n\x1a\n' + chunk(b'IHDR', struct.pack('>IIBBBBB', w, h, 8, 2, 0, 0, 0)) + chunk(b'IDAT', zlib.compress(rows)) + chunk(b'IEND', b'')

def hdr(path, w, h, pixel):
    """Radiance RGBE, not run-length coded; row 0 is the top"""
    def rgbe(r, g, b):
        m = max(r, g, b)
        if m < 1e-32: return bytes((0, 0, 0, 0))
        import math
        f, e = math.frexp(m); s = f * 256.0 / m
        return bytes((int(r * s), int(g * s), int(b * s), e + 128))
    with open(path, 'wb') as f:
        f.write(b'#?RADIANCE\nFORMAT=32-bit_rle_rgbe\n\n-Y %d +X %d\n' % (h, w))
        for y in range(h):
            for x in range(w): f.write(rgbe(*pixel(x, y)))

# the floor, y up as glTF has it: study (x, y, z) -> (x, z, -y)
corners = [(-2.0, 2.0), (2.0, 2.0), (2.0, 6.0), (-2.0, 6.0)]            # study x, y: front left, front right, back right, back left
positions = [(x, 0.0, -y) for x, y in corners]
normals = [(0.0, 1.0, 0.0)] * 4
uv0 = [(0.0, 1.0), (4.0, 1.0), (4.0, -3.0), (0.0, -3.0)]                # the chequer repeats each metre
uv1 = [(0.0, 1.0), (1.0, 1.0), (1.0, 0.0), (0.0, 0.0)]                  # the lightmap once over the floor: its top row is the back
indices = [0, 1, 2, 0, 2, 3]
picture = png(64, 64, lambda x, y: (200, 150, 90) if (x // 32 + y // 32) % 2 == 0 else (90, 60, 40))

blob = b''
views = []
def add(data, target=None):
    global blob
    while len(blob) % 4: blob += b'\x00'
    views.append({'buffer': 0, 'byteOffset': len(blob), 'byteLength': len(data), **({'target': target} if target else {})})
    blob += data
    return len(views) - 1
flat = lambda rows: b''.join(struct.pack('<%df' % len(r), *r) for r in rows)
vp, vn, v0, v1 = add(flat(positions), 34962), add(flat(normals), 34962), add(flat(uv0), 34962), add(flat(uv1), 34962)
vi = add(struct.pack('<6H', *indices), 34963)
vimg = add(picture)
doc = {
    'asset': {'version': '2.0', 'generator': 'Tests/stage_live_fixture.py'},
    'scene': 0, 'scenes': [{'nodes': [0]}],
    'nodes': [{'name': 'room.lm0.floor', 'mesh': 0, 'extras': {'lightmap': 'lightmap_0.hdr', 'lightmapUV': 'TEXCOORD_1'}}],
    'meshes': [{'name': 'floor', 'primitives': [{'attributes': {'POSITION': 0, 'NORMAL': 1, 'TEXCOORD_0': 2, 'TEXCOORD_1': 3}, 'indices': 4, 'material': 0}]}],
    'materials': [{'name': 'floor', 'pbrMetallicRoughness': {'baseColorTexture': {'index': 0}, 'metallicFactor': 0.0, 'roughnessFactor': 0.6}}],
    'textures': [{'source': 0, 'sampler': 0}], 'samplers': [{'wrapS': 10497, 'wrapT': 10497}],
    'images': [{'bufferView': vimg, 'mimeType': 'image/png'}],
    'accessors': [
        {'bufferView': vp, 'componentType': 5126, 'count': 4, 'type': 'VEC3', 'min': [-2.0, 0.0, -6.0], 'max': [2.0, 0.0, -2.0]},
        {'bufferView': vn, 'componentType': 5126, 'count': 4, 'type': 'VEC3'},
        {'bufferView': v0, 'componentType': 5126, 'count': 4, 'type': 'VEC2'},
        {'bufferView': v1, 'componentType': 5126, 'count': 4, 'type': 'VEC2'},
        {'bufferView': vi, 'componentType': 5123, 'count': 6, 'type': 'SCALAR'}],
    'bufferViews': views, 'buffers': [{'byteLength': len(blob)}],
}
text = json.dumps(doc).encode()
while len(text) % 4: text += b' '
while len(blob) % 4: blob += b'\x00'
with open(out + '/room.glb', 'wb') as f:
    f.write(struct.pack('<4sII', b'glTF', 2, 12 + 8 + len(text) + 8 + len(blob)))
    f.write(struct.pack('<I4s', len(text), b'JSON') + text)
    f.write(struct.pack('<I4s', len(blob), b'BIN\x00') + blob)

# the baked light: 2.0 at the back left, falling to 0.02 at the front right; a little warm
hdr(out + '/lightmap_0.hdr', 64, 64, lambda x, y: tuple(c * (0.02 + 1.98 * (1 - x / 63.0) * (1 - y / 63.0)) for c in (1.0, 0.85, 0.7)))
json.dump({'lights': []}, open(out + '/lights.json', 'w'))
print('wrote', out)

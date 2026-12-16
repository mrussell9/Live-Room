"""Minimal 8-bit PNG reading and writing with numpy and zlib only (no Pillow).

Build tool for the Stage art (art/stage_catalogue.py, build_room.py, amp_page.py and others). Writes every row with the
"Sub" filter, which compresses photographs well and decodes fast with numpy. Reads only what it writes
(8-bit, non-interlaced, grey / RGB / RGBA, filter 0 or 1 on every row); anything else raises.
"""
import struct, zlib
import numpy as np

_SIG = b"\x89PNG\r\n\x1a\n"
_TYPES = {1: 0, 3: 2, 4: 6}       # channels -> PNG colour type
_CHANNELS = {0: 1, 2: 3, 6: 4}


def _chunk(kind, data):
    return struct.pack(">I", len(data)) + kind + data + struct.pack(">I", zlib.crc32(kind + data) & 0xFFFFFFFF)


def write(path, a, level=7):
    """a: uint8 array, (h, w) for grey, (h, w, 3) RGB or (h, w, 4) straight-alpha RGBA. Level 9 took up to 15 minutes
    on one dark picture; this is within 2 % of its size in under a second."""
    a = np.ascontiguousarray(a, dtype=np.uint8)
    if a.ndim == 2:
        a = a[..., None]
    h, w, c = a.shape
    sub = a.astype(np.int16)
    sub[:, 1:] -= a[:, :-1]
    rows = np.empty((h, 1 + w * c), dtype=np.uint8)
    rows[:, 0] = 1
    rows[:, 1:] = (sub & 0xFF).astype(np.uint8).reshape(h, w * c)
    with open(path, "wb") as f:
        f.write(_SIG)
        f.write(_chunk(b"IHDR", struct.pack(">IIBBBBB", w, h, 8, _TYPES[c], 0, 0, 0)))
        z = zlib.compressobj(level, zlib.DEFLATED, 15, 9, zlib.Z_FILTERED)
        f.write(_chunk(b"IDAT", z.compress(rows.tobytes()) + z.flush()))
        f.write(_chunk(b"IEND", b""))


def read(path):
    data = open(path, "rb").read()
    assert data[:8] == _SIG, path
    pos, idat, w = 8, [], None
    while pos < len(data):
        n, kind = struct.unpack(">I4s", data[pos:pos + 8])
        body = data[pos + 8:pos + 8 + n]
        if kind == b"IHDR":
            w, h, depth, ctype, _, _, interlace = struct.unpack(">IIBBBBB", body)
            assert depth == 8 and interlace == 0 and ctype in _CHANNELS, (path, depth, ctype, interlace)
            c = _CHANNELS[ctype]
        elif kind == b"IDAT":
            idat.append(body)
        pos += 12 + n
    rows = np.frombuffer(zlib.decompress(b"".join(idat)), dtype=np.uint8).reshape(h, 1 + w * c)
    filters = rows[:, 0]
    assert np.all((filters == 0) | (filters == 1)), "only filters 0 and 1 are supported: " + path
    px = rows[:, 1:].reshape(h, w, c).astype(np.uint32)
    sub = filters == 1
    px[sub] = np.cumsum(px[sub], axis=1) & 0xFF
    px = px.astype(np.uint8)
    return px[..., 0] if c == 1 else px

#!/usr/bin/env python3
"""Mean colour of the same patches in two or more pictures, for setting the live room's exposure and lights against a
Cycles picture by numbers instead of by eye. No engine, no app: it only reads PNG files (8 bits, RGB or RGBA).

    python3 Tests/stage_live_patches.py <x,y[,r]> [<x,y[,r]> ...] -- <picture.png> [<picture.png> ...]

x and y are fractions of the picture's width and height (so pictures of different sizes can be compared), r the patch's
half-size as a fraction of the width (default 0.02). Prints, per picture and patch, the mean R G B (0..255) and the mean
of the three in linear light (0..1), which is the figure to compare: twice the light is twice the number."""
import struct, sys, zlib


def read_png(path):
    data = open(path, 'rb').read()
    assert data[:8] == b'\x89PNG\r\n\x1a\n', path + ' is not a PNG'
    at, idat, w, h, depth, kind = 8, b'', 0, 0, 0, 0
    while at < len(data):
        n, tag = struct.unpack('>I4s', data[at:at + 8])
        body = data[at + 8:at + 8 + n]
        if tag == b'IHDR': w, h, depth, kind, _, _, lace = struct.unpack('>IIBBBBB', body)
        elif tag == b'IDAT': idat += body
        at += 12 + n
    assert depth == 8 and kind in (2, 6) and lace == 0, path + ': only 8-bit RGB or RGBA, not interlaced'
    bpp = 3 if kind == 2 else 4
    raw, stride, rows, prev = zlib.decompress(idat), w * bpp, [], bytearray(w * bpp)
    for y in range(h):
        f = raw[y * (stride + 1)]
        line = bytearray(raw[y * (stride + 1) + 1:(y + 1) * (stride + 1)])
        if f == 1:
            for i in range(bpp, stride): line[i] = (line[i] + line[i - bpp]) & 255
        elif f == 2:
            for i in range(stride): line[i] = (line[i] + prev[i]) & 255
        elif f == 3:
            for i in range(stride): line[i] = (line[i] + (((line[i - bpp] if i >= bpp else 0) + prev[i]) >> 1)) & 255
        elif f == 4:
            for i in range(stride):
                a, b, c = (line[i - bpp] if i >= bpp else 0), prev[i], (prev[i - bpp] if i >= bpp else 0)
                p = a + b - c
                pa, pb, pc = abs(p - a), abs(p - b), abs(p - c)
                line[i] = (line[i] + (a if pa <= pb and pa <= pc else b if pb <= pc else c)) & 255
        rows.append(line); prev = line
    return w, h, bpp, rows


def linear(v):
    v /= 255.0
    return v / 12.92 if v <= 0.04045 else ((v + 0.055) / 1.055) ** 2.4


def patch(picture, x, y, r):
    w, h, bpp, rows = picture
    half = max(1, int(r * w))
    cx, cy = int(x * w), int(y * h)
    total, lin, n = [0, 0, 0], 0.0, 0
    for yy in range(max(0, cy - half), min(h, cy + half + 1)):
        row = rows[yy]
        for xx in range(max(0, cx - half), min(w, cx + half + 1)):
            px = row[xx * bpp:xx * bpp + 3]
            for k in range(3): total[k] += px[k]
            lin += (linear(px[0]) + linear(px[1]) + linear(px[2])) / 3.0
            n += 1
    return [t / n for t in total], lin / n


if __name__ == '__main__':
    args = sys.argv[1:]
    if '--' not in args: sys.exit(__doc__)
    spots = [tuple(float(v) for v in a.split(',')) for a in args[:args.index('--')]]
    for path in args[args.index('--') + 1:]:
        picture = read_png(path)
        print('%s (%d x %d)' % (path, picture[0], picture[1]))
        for s in spots:
            rgb, lin = patch(picture, s[0], s[1], s[2] if len(s) > 2 else 0.02)
            print('   at %.3f, %.3f: R %5.1f  G %5.1f  B %5.1f   linear mean %.4f' % (s[0], s[1], rgb[0], rgb[1], rgb[2], lin))

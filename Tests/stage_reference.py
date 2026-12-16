# The rooms' pictures, the Mac's beside Windows' (docs/windows-port-plan.md 2.3.1, point 7; the owner's word of
# 2026-12-16: one size, about 6 MB). A made-up band of eight on the built-in amp, with pedals in several paints and one
# player with a second instrument on standby (so tinting and fading are in the picture), no window, both rooms at
# 1920 x 880 (`do engine rooms ... <folder>`, stage::measureRooms), with the two picture sets in Assets/stage.
#
# On the Mac, once (and again only when a picture set changes):
#   python3 Tests/stage_reference.py --write
# writes Tests/fixtures/stage-reference/mac/: live-1920x880.png, equipment-1920x880.png and reference-1920x880.json (the
# SHA-256 of each set's stage.json, each frame's size, crop and scale, the pieces in order, each outline's area, a 64 x 32
# grid of which piece's hit mask is hit). Commit that folder (devel only, never main).
#
# On Windows (or on the Mac, against itself):
#   python Tests/stage_reference.py [--against <folder>]
# makes the same in the test folder and holds it against the Mac's (or the folder given):
#   EQUAL, exactly: the pieces and their order, each frame's size, crop and scale, the outlines' areas, the hit grid,
#   nothing missing. A reference of another picture set (its stage.json's SHA-256 differs) is said, not failed.
#   CLOSE: the composite, mean difference at most 1.5 of 255 a channel and at most 0.5% of pixels differing by more than
#   12 (the architect's starting marks, to be set from the first comparison). The difference is written as a picture,
#   eight times enlarged in value, beside the two, for the stage-artist.
# With no Mac reference yet it says so, and compares this run with the last one kept here (Windows against itself).
# Needs numpy only for the picture comparison (its own PNG reader); without it that part is said not run.
# Silent test copy with its own data folder (Tests/lr.py); never the real app. One copy at a time.
import functools, json, os, shutil, struct, sys, time, zlib
print = functools.partial(print, flush=True)
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import lr
import stage_leads as L

W, H = 1920, 880
LIVE, EQ = lr.REPO + '/Assets/stage/catalogue', lr.REPO + '/Assets/stage/equipment'
MAC = lr.REPO + '/Tests/fixtures/stage-reference/mac'
MINE = lr.WORK + '/stage-reference'
LAST = lr.WORK + '/stage-reference-last'
check = L.check

def made_up_eight():
    """eight players on the built-in amp and no plugin of this computer's; returns the player whose gear the equipment
    room shows (an electric on the built-in amp with the Boost and three made-up pedals in three paints, an acoustic on
    standby and a microphone)"""
    import amp_models
    def builtin(inst):
        lr.cmd(a='plugin', id=inst, name=L.NAM, wait=0.5)
        for _ in range(120):
            r = next(r for m in L.members() for r in m['rig'] if r['id'] == inst)
            if r.get('plugin') == L.NAM and not r['loading']: return True
            time.sleep(0.25)
        L.not_run.append('the built-in amp did not load for %d' % inst); return False
    first, gi = L.add('Guitar')
    builtin(gi)
    made = amp_models.write_pedals(lr.WORK + '/reference-pedals-made')
    three = L.add_pedal(made['drive_a'], name='Made up three', knobs='drive,tone', paint='olive', knobStyle='black', light='green')
    one = L.add_pedal(made['drive_b'], name='Made up one', paint='pink', knobStyle='cream', light='blue')
    four = L.add_pedal(made['late'], name='Made up four', knobs='drive,tone,blend', paint='teal', knobStyle='metal', light='green')
    L.on_board(gi, 'boost', three, one, four)
    L.attach(first, 'Guitar', acoustic=True)            # (on standby: the electric is live)
    lr.cmd(a='attach', owner=first, type='Vocals', wait=0.6)
    _, bi = L.add('Bass'); builtin(bi)
    _, di = L.add('Drums'); L.add('Keys'); L.add('Vocals')
    _, g2 = L.add('Guitar'); builtin(g2); L.on_board(g2, 'boost')
    L.add('Vocals'); L.add('Guitar', acoustic=True)
    # each instrument's picture chosen, not left to the app's random pick, so that every run and both systems draw the same
    # band: a Les Paul and an ES-335, the PJ bass, the black kit (Engine::setPicture)
    for inst, model in ((gi, 1), (g2, 2), (bi, 1), (di, 1)):
        L.run('do engine picture %d %d' % (inst, model), 'wait 100')
    time.sleep(2)
    return first

def measure(w, h, folder, out=None):
    """one fresh test copy: the band, then both rooms measured at w x h with their pictures written to folder (or not);
    returns measureRooms' steps"""
    for _ in range(240):   # (another check's copy is waited for, never stopped)
        if not lr.running_test_copies(): break
        time.sleep(5)
    shutil.rmtree(lr.DATA, ignore_errors=True); os.makedirs(lr.DATA)
    lr.plugins_into(lr.DATA)
    shutil.rmtree(L.DRIVE, ignore_errors=True); os.makedirs(L.DRIVE)
    os.environ['LIVEROOM_STUDIO_TEST'] = L.DRIVE
    os.environ['LIVEROOM_NO_STAGE_ART'] = '1'   # (the window's own room is plain: only the two measured hold pictures)
    out = out or L.DRIVE + '/rooms.json'
    if folder: shutil.rmtree(folder, ignore_errors=True); os.makedirs(folder)
    lr.start(wait_for_kit=False)
    try:
        time.sleep(2)
        player = made_up_eight()
        time.sleep(3)
        if os.path.exists(out): os.remove(out)
        line = 'do engine rooms %s %s %d %d %d %s' % (LIVE, EQ, w, h, player, out) + ((' ' + folder) if folder else '')
        if not L.run(line, timeout=300): return None
        return json.load(open(out))['steps']
    finally:
        lr.stop()
        os.environ.pop('LIVEROOM_NO_STAGE_ART', None)

def read_png(path):
    """an 8-bit, non-interlaced RGB or RGBA PNG as a numpy array (h, w, 3)"""
    import numpy as np
    data = open(path, 'rb').read()
    at, idat = 8, b''
    while at < len(data):
        n, kind = struct.unpack('>I4s', data[at:at + 8]); body = data[at + 8:at + 8 + n]; at += 12 + n
        if kind == b'IHDR': w, h, depth, colour, _, _, interlace = struct.unpack('>IIBBBBB', body)
        elif kind == b'IDAT': idat += body
    assert depth == 8 and colour in (2, 6) and interlace == 0, (depth, colour, interlace)
    bpp = 4 if colour == 6 else 3
    raw = np.frombuffer(zlib.decompress(idat), dtype=np.uint8).reshape(h, w * bpp + 1)
    out = np.zeros((h, w * bpp), dtype=np.uint8)
    prev = np.zeros(w * bpp, dtype=np.int32)
    for y in range(h):
        f, line = raw[y, 0], raw[y, 1:].astype(np.int32)
        if f == 1: line = np.cumsum(line.reshape(w, bpp), axis=0).reshape(-1) & 255
        elif f == 2: line = (line + prev) & 255
        elif f in (3, 4):
            l, pv = line.tolist(), prev.tolist()
            for i in range(w * bpp):
                a = l[i - bpp] if i >= bpp else 0; b = pv[i]
                if f == 3: l[i] = (l[i] + (a + b) // 2) & 255
                else:
                    c = pv[i - bpp] if i >= bpp else 0
                    p = a + b - c; pa, pb, pc = abs(p - a), abs(p - b), abs(p - c)
                    l[i] = (l[i] + (a if pa <= pb and pa <= pc else b if pb <= pc else c)) & 255
            line = np.array(l, dtype=np.int32)
        out[y] = line; prev = line
    return out.reshape(h, w, bpp)[:, :, :3]

def write_png(path, rgb):
    """rgb: a numpy array (h, w, 3) of bytes"""
    h, w, _ = rgb.shape
    raw = b''.join(b'\0' + rgb[y].tobytes() for y in range(h))
    def chunk(kind, body): return struct.pack('>I', len(body)) + kind + body + struct.pack('>I', zlib.crc32(kind + body) & 0xffffffff)
    open(path, 'wb').write(b'\x89PNG\r\n\x1a\n' + chunk(b'IHDR', struct.pack('>IIBBBBB', w, h, 8, 2, 0, 0, 0)) + chunk(b'IDAT', zlib.compress(raw, 6)) + chunk(b'IEND', b''))

def compare_pictures(a, b, diff):
    try:
        import numpy as np
    except ImportError:
        L.not_run.append('the pictures were not compared: numpy is needed'); return None
    x, y = read_png(a).astype(int), read_png(b).astype(int)
    if x.shape != y.shape: return {'shape': [list(x.shape), list(y.shape)]}
    d = np.abs(x - y)
    write_png(diff, np.clip(d * 8, 0, 255).astype('uint8'))
    return {'mean': float(d.mean()), 'over12': float((d.max(axis=2) > 12).mean() * 100), 'worst': int(d.max())}

def against(theirs, mine, name):
    r = json.load(open(theirs + '/reference-%dx%d.json' % (W, H)))
    m = json.load(open(mine + '/reference-%dx%d.json' % (W, H)))
    print('-- against %s (%s)' % (name, r.get('system', '?')))
    for a, b in zip(r['rooms'], m['rooms']):
        room = a['room']
        if a['stageJsonSha256'] != b['stageJsonSha256']:
            print('   %s: the reference is of another picture set (stage.json differs): not compared' % room); continue
        check('%s: the same pieces in the same order' % room, a['pieces'] == b['pieces'], [(p['spot'], p['item']) for p in b['pieces']])
        check('%s: the frame\'s size, crop and scale' % room, (a['w'], a['h'], a['crop'], a['scale']) == (b['w'], b['h'], b['crop'], b['scale']),
              ((a['w'], a['h'], a['crop'], a['scale']), (b['w'], b['h'], b['crop'], b['scale'])))
        check('%s: each outline\'s area' % room, a['outlines'] == b['outlines'], [i for i, (p, q) in enumerate(zip(a['outlines'], b['outlines'])) if p != q][:10])
        diffs = sum(1 for p, q in zip(a['hitGrid'], b['hitGrid']) if p != q)
        check('%s: the hit grid (%d points)' % (room, len(a['hitGrid'])), diffs == 0, '%d points differ' % diffs)
        check('%s: nothing missing' % room, a['missing'] == 0 and b['missing'] == 0, (a['missing'], b['missing']))
        c = compare_pictures(theirs + '/' + a['picture'], mine + '/' + b['picture'], mine + '/' + room + '-difference-x8.png')
        if c is None: continue
        if 'shape' in c: check('%s: the composites are the same size' % room, False, c['shape']); continue
        print('   %s: composite mean difference %.2f of 255 a channel, %.3f%% of pixels over 12, the worst %d' % (room, c['mean'], c['over12'], c['worst']))
        check('%s: the composite close (mean at most 1.5, at most 0.5%% over 12)' % room, c['mean'] <= 1.5 and c['over12'] <= 0.5, c)

if __name__ == '__main__':
    write = '--write' in sys.argv
    theirs = sys.argv[sys.argv.index('--against') + 1] if '--against' in sys.argv else MAC
    folder = MAC if write else MINE
    if os.path.isdir(MINE) and not write:
        shutil.rmtree(LAST, ignore_errors=True); shutil.copytree(MINE, LAST)   # (the run before, for Windows against itself)
    steps = measure(W, H, folder)
    if steps is None: check('the two rooms were made', False); sys.exit(1)
    print('-- %s, both rooms at %d x %d, written to %s' % (lr.sys.platform, W, H, folder))
    for s in steps:
        if 'ms' in s: print('   %-58s %4d pieces, %d missing, %.0f ms (plate %.0f ms)' % (s['step'], s['pieces'], s['missing'], s['ms'], s['plateMs']))
    if write:
        print('written: commit %s' % folder)
    elif os.path.exists(theirs + '/reference-%dx%d.json' % (W, H)):
        against(theirs, MINE, 'the Mac\'s reference' if theirs == MAC else theirs)
    else:
        print('-- no Mac reference yet (%s): the Mac runs this once with --write' % MAC)
        if os.path.exists(LAST + '/reference-%dx%d.json' % (W, H)): against(LAST, MINE, 'the run before on this computer')
        else: print('   and no run before on this computer to compare with: run it again')
    for what in sorted(set(L.not_run)): print('not as asked: ' + what)
    print('%d checks, %d failed' % (L.count[0], len(L.failures)))
    sys.exit(1 if L.failures else 0)

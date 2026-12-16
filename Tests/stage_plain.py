# The plain room (docs/cleanup-old-stage.md section 2; the owner, 2026-12-15: never the older room again). When the live
# room's pictures cannot be used, the Stage is a dark room (ui::bg0) with a title and one line, and nothing else: no older
# picture, no drawn stand-ins for gear. Everything off the room works as ever.
#   1. LIVEROOM_NO_STAGE_ART=1 (a test copy asking for no pictures): not photoreal; the dump's roomPlain has the words;
#      the band strip is in the order the players were added; a player's card opens their screen (select, as the card's
#      click does); a click on the room closes it and selects nobody; Add player adds a player; the picture is the plain
#      room (its pixels: dark everywhere but the words' band) and is written out to be looked at.
#   2. LIVEROOM_STAGE_ART at a catalogue drawn for other places (the app's set with one place renamed): refused, the
#      plain room, and the copy's log says why.
# Silent test copy with its own data folder and the made-up band (Tests/lr.py, NO_PLUGINS); never the real app. Nothing
# is recorded or heard.
#   python3 Tests/stage_plain.py [picture folder]      (default build-art/handoff/plain-room; look at the pictures)
import json, os, shutil, struct, sys, time, zlib
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import lr

SHOTS = os.path.abspath(sys.argv[1]) if len(sys.argv) > 1 else lr.REPO + '/build-art/handoff/plain-room'
DRIVE = lr.WORK + '/drive-stageplain'
BUNDLED = os.path.normpath(os.path.dirname(lr.APP) + ('/Resources/stage' if lr.WIN else '/../Resources/stage'))   # (Windows: Resources beside the exe)
SIZE = (1440, 900)
TITLE = "The room's picture can't be shown"
TEXT = 'The band still plays, hears and records as normal. Install Live Room again to get the picture back.'
BG0 = (0x12, 0x12, 0x12)

fails = []
def check(what, ok, detail=''):
    print(('ok    ' if ok else 'FAIL  ') + what + ((' | %s' % (detail,)) if detail != '' and not ok else '')); sys.stdout.flush()
    if not ok: fails.append(what)
def run(*lines, timeout=60):
    done = DRIVE + '/done.txt'
    if os.path.exists(done): os.remove(done)
    open(DRIVE + '/run.tmp', 'w').write('\n'.join(lines) + '\n'); os.replace(DRIVE + '/run.tmp', DRIVE + '/run.txt')
    for _ in range(timeout * 10):
        time.sleep(0.1)
        if not os.path.exists(DRIVE + '/run.txt') and os.path.exists(done):
            text = open(done).read().strip()
            if text != 'ok': print('   driver:', text)
            return text == 'ok'
    raise Exception('the driver did not finish: %r' % (lines,))
def dump():
    f = DRIVE + '/out.json'
    if os.path.exists(f): os.remove(f)
    run('do stagetab dump ' + f); return json.load(open(f))
def do(line, wait=500): return run('do stagetab ' + line, 'wait %d' % wait)
def state(): time.sleep(0.3); return lr.get('/state')

def png_pixels(path):
    """(width, height, rows of (r, g, b)) of an 8-bit, non-interlaced RGB or RGBA PNG (what the copy's shot writes)"""
    data = open(path, 'rb').read()
    assert data[:8] == b'\x89PNG\r\n\x1a\n'
    at, idat, w = 8, b'', 0
    while at < len(data):
        n, kind = struct.unpack('>I4s', data[at:at + 8]); body = data[at + 8:at + 8 + n]; at += 12 + n
        if kind == b'IHDR': w, h, depth, colour, _, _, interlace = struct.unpack('>IIBBBBB', body)
        elif kind == b'IDAT': idat += body
    assert depth == 8 and colour in (2, 6) and interlace == 0, (depth, colour, interlace)
    bpp = 4 if colour == 6 else 3
    raw, stride, rows, prev = zlib.decompress(idat), w * bpp, [], bytearray(w * bpp)
    for y in range(h):
        f, line = raw[y * (stride + 1)], bytearray(raw[y * (stride + 1) + 1:(y + 1) * (stride + 1)])
        for i in range(stride):
            a = line[i - bpp] if i >= bpp else 0; b = prev[i]; c = prev[i - bpp] if i >= bpp else 0
            if f == 1: line[i] = (line[i] + a) & 255
            elif f == 2: line[i] = (line[i] + b) & 255
            elif f == 3: line[i] = (line[i] + (a + b) // 2) & 255
            elif f == 4:
                p = a + b - c; pa, pb, pc = abs(p - a), abs(p - b), abs(p - c)
                line[i] = (line[i] + (a if pa <= pb and pa <= pc else b if pb <= pc else c)) & 255
        rows.append([tuple(line[x * bpp:x * bpp + 3]) for x in range(w)]); prev = line
    return w, h, rows

def start(stage_art=None):
    lr.made_up_band()
    shutil.rmtree(DRIVE, ignore_errors=True); os.makedirs(DRIVE)
    os.environ['LIVEROOM_STUDIO_TEST'] = DRIVE
    if stage_art: os.environ['LIVEROOM_STAGE_ART'] = stage_art; os.environ.pop('LIVEROOM_NO_STAGE_ART', None)
    else: os.environ.pop('LIVEROOM_STAGE_ART', None); os.environ['LIVEROOM_NO_STAGE_ART'] = '1'
    pid = lr.start(wait_for_kit=False, args=('--size', str(SIZE[0]), str(SIZE[1])))
    time.sleep(2)
    run('do tab stage', 'size %d %d' % SIZE, 'wait 800')
    return pid

os.makedirs(SHOTS, exist_ok=True)

print('== 1. no pictures (LIVEROOM_NO_STAGE_ART)')
start()
try:
    d = dump()
    band = [m for m in state()['members']]
    check('the Stage is not the photoreal room (%s), and no picture folder is used (%r)' % (d.get('photoreal'), d.get('artFolder')), d.get('photoreal') is False and d.get('artFolder') == '')
    plain = d.get('roomPlain') or {}
    check('the plain room\'s title: "%s"' % plain.get('title'), plain.get('title') == TITLE, plain)
    check('...and its one line: "%s"' % plain.get('text'), plain.get('text') == TEXT, plain)
    check('no places, tags or gear: the room shows none (%s)' % {k: d['roomView'].get(k) for k in ('pieces', 'tags') if d['roomView'].get(k)}, not d['roomView'].get('pieces') and not d['roomView'].get('tags'))
    check('the help line offers no drag: nothing in the plain room moves (%r)' % d.get('idleHelp'), d.get('idleHelp') == 'Click a player: their gear. Double-click: their sound.')
    ids = [m['id'] for m in band]
    order = d['strip']['order']
    check('the band strip is in the order the players were added (%s; the band %s)' % (order, ids), order == ids)
    check('the band strip shows every player (%d markers)' % len(d['markers']), len(d['markers']) == len(band) and all(m['visible'] for m in d['markers']))

    run('do stagetab quiet', 'wait 300', 'shot %s/01-plain-room.png' % SHOTS)
    w, h, rows = png_pixels(SHOTS + '/01-plain-room.png')
    k = w / SIZE[0]
    # the room's rectangle is the window's; the picture is of the window's contents, which on Windows start under the
    # menu bar in the window (contentTop; 0 on the Mac). Without this the band strip reads as 22 pt inside the room
    # and the title as 4 pt above the words' band (step W7)
    r = dict(d['room']); r['y'] -= d.get('contentTop', 0)
    x0, y0, x1, y1 = int(r['x'] * k) + 2, int(r['y'] * k) + 2, int((r['x'] + r['w']) * k) - 2, int((r['y'] + r['h']) * k) - 2
    mid = (y0 + y1) // 2
    words_band = (mid - int(40 * k), mid + int(50 * k))
    off, lit = [], 0
    for y in range(y0, y1, 3):
        for x in range(x0, x1, 3):
            p = rows[y][x]
            if words_band[0] <= y <= words_band[1]:
                lit += max(p) > 0x60
            elif max(abs(p[i] - BG0[i]) for i in range(3)) > 3:
                off.append((x, y, p))
    check('the room is dark everywhere outside the words (%d of its points are not ui::bg0%s)' % (len(off), ': first %s' % (off[:3],) if off else ''), not off)
    check('...and the words are drawn in its middle (%d light points there)' % lit, lit > 50)
    print('        picture: %s (%d x %d; the room %d,%d to %d,%d) - look at it' % (SHOTS + '/01-plain-room.png', w, h, x0, y0, x1, y1))

    Y = next(m['id'] for m in band if m['name'] == 'Yash')
    do('select %d' % Y, 900); d = dump()
    check('a player\'s card opens their screen (%s, %s)' % (d['selected'], d['screen'].get('view')), d['selected'] == Y and d['screen']['open'] and d['screen']['view'] == 'gear')
    run('shot %s/02-yash-over-plain-room.png' % SHOTS)
    do('floor', 900); d = dump()
    check('a click on the room (%s) selects nobody and closes the screen (%s, %s)' % (d['floorAt'], d['selected'], d['screen']['open']), d['floorAt'] is not None and d['selected'] == 0 and not d['screen']['open'])

    before = len(state()['members'])
    do('adding', 900); do('screen gear press kind Bass', 900); d = dump()
    after = state()['members']
    check('Add player adds a player (%d -> %d), their screen open' % (before, len(after)), len(after) == before + 1 and d['screen']['open'])
    do('screen gear name Sam', 400); do('select none', 900); d = dump()
    check('...who comes last in the band strip (%s)' % d['strip']['order'], d['strip']['order'] == [m['id'] for m in state()['members']])
    run('do stagetab quiet', 'wait 300', 'shot %s/03-plain-room-four-players.png' % SHOTS)
finally:
    lr.stop()

print('== 2. a set of pictures drawn for other places')
if not os.path.exists(BUNDLED + '/stage.json'):
    print('NOT CHECKED: no set of pictures in the bundle to change (%s)' % BUNDLED)
else:
    wrong = lr.WORK + '/wrong-catalogue'
    shutil.rmtree(wrong, ignore_errors=True); os.makedirs(wrong)
    j = json.load(open(BUNDLED + '/stage.json'))
    j['stations'][0]['name'] = 'Somewhere else'
    json.dump(j, open(wrong + '/stage.json', 'w'))
    start(stage_art=wrong)
    try:
        d = dump()
        log = open(lr.WORK + '/app.log').read()
        if lr.WIN:   # (Windows: JUCE's Logger writes to the debugger only, so the copy's app.log is empty; the refusal is checked, the line is not)
            check('it is refused: the plain room (%s, "%s")' % (d.get('photoreal'), (d.get('roomPlain') or {}).get('title')),
                  d.get('photoreal') is False and (d.get('roomPlain') or {}).get('title') == TITLE)
            print('NOT CHECKED: that the log says why (on Windows the log goes to the debugger, not to app.log)')
        else:
            check('it is refused: the plain room (%s, "%s"), and the log says why' % (d.get('photoreal'), (d.get('roomPlain') or {}).get('title')),
                  d.get('photoreal') is False and (d.get('roomPlain') or {}).get('title') == TITLE and "not the app's table of places" in log,
                  [l for l in log.splitlines() if 'stage art' in l][:3])
    finally:
        lr.stop()
        os.environ.pop('LIVEROOM_STAGE_ART', None)

print('\n%s' % ('ALL OK' if not fails else '%d FAILED: %s' % (len(fails), fails)))
sys.exit(1 if fails else 0)

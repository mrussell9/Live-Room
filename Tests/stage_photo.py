# OUT OF USE since the eight places (woodroom-b): it checks the rendered pictures of the earlier room, which the Stage no
# longer loads (StageArt refuses a catalogue of other places). Kept until the live room has taken over, then to be removed.
import sys
print('skipped: the rendered pictures are of the earlier room (see the top of this file)'); sys.exit(0)

# The photoreal Stage (Design/03-stage.md revision P; Source/StageArt.*, Source/StageRoom.cpp) in a test copy with
# LIVEROOM_STAGE_ART pointing at the stage-artist's full-size catalogue (build-art/catalogue; the half-size one,
# build-art/catalogue_half, with an argument). For 1, 4, 8 and 12 players at 1240 x 760, 1440 x 900 and 1920 x 1080:
#   - the crop is P1's rule (the safe frame whole and as large as it can be, centred across, spare height shared as the
#     master's margins are), checked against the stage-artist's table too;
#   - every player in the room has a name tag inside the room, no two tags touch, and the strip's entries stand in the
#     order of the tags across the picture, those not in the room last, each 168 to 240 wide (P3's rule);
#   - the composite's time and memory, the copy's footprint, and the same band's footprint without the art.
# Then, at 1440: pointing at a free place offers it, a click opens Add player for it; gear and tags select; a drag
# moves a player (and swaps); a refused drop changes nothing; the outline and patch pictures.
# Pictures go to build-art/app/ (not in git); look at them.
#   python3 Tests/stage_photo.py [catalogue folder]
# Silent test copy with its own data folder (Tests/lr.py); never the real app.
import json, os, shutil, subprocess, sys, time
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import lr

# (no argument: the catalogue built into the test copy's bundle, Resources/stage, copied from Assets/stage/catalogue;
#  with one, that folder through LIVEROOM_STAGE_ART)
BUNDLED = os.path.normpath(os.path.dirname(lr.APP) + '/../Resources/stage')
ART = os.path.abspath(sys.argv[1]) if len(sys.argv) > 1 else BUNDLED
OUT = lr.REPO + '/build-art/app'
DRIVE = lr.WORK + '/drive'
os.makedirs(OUT, exist_ok=True)
stage = json.load(open(ART + '/stage.json'))
MW, MH = stage['master']
SX, SY, SW, SH = stage['safe']
SIZES = [(1240, 760), (1440, 900), (1920, 1080)]
BANDS = [1, 4, 8, 12]
# The band, in the order they join (the Add player sheet: tile, sound, name). The amp sims are loaded so the room shows
# each player's own amp (Tone King, Darkglass, Nolly); drums and keys get no plugin (Superior Drummer's samples would
# swamp the memory figures; the kit and keyboard pictures do not depend on it).
# Tiles: 0 Drums, 1 Electric, 2 Acoustic, 3 Bass, 4 Keys, 5 Vocals.
BAND = [(1, 'Tone King', 'Guitarist'), (3, 'Darkglass', 'Bassist'), (0, 'none', 'Drummer'), (4, 'none', 'Keys'),
        (5, 'none', 'Vocalist'), (1, 'Nolly', 'Guitarist 2'), (5, 'none', 'Vocalist 2'), (5, 'none', 'Vocalist 3'),
        (3, 'Darkglass', 'Bassist 2'), (4, 'none', 'Keys 2'), (2, 'none', 'Acoustic'), (0, 'none', 'Drummer 2')]

def add_player(i):
    tile, sound, name = BAND[i]
    ok = run('do stagetab sheet on', 'wait 200', 'do stagetab sheet tile %d' % tile, 'do stagetab sheet name %s' % name, 'wait 100')
    if not run('do stagetab sheet sound %s' % sound):
        print('      (no %s here: %s joins with no sound)' % (sound, name))
        run('do stagetab sheet sound none')
    run('do stagetab sheet add', 'wait 600')

failures = []
count = [0]
def check(what, ok, detail=None):
    count[0] += 1
    print(('ok    ' if ok else 'FAIL  ') + what + ('' if ok or detail is None else '   %r' % (detail,)))
    if not ok: failures.append(what)

def start_copy(size, art=True):
    shutil.rmtree(DRIVE, ignore_errors=True); os.makedirs(DRIVE)
    os.environ['LIVEROOM_STUDIO_TEST'] = DRIVE
    if art and ART != BUNDLED: os.environ['LIVEROOM_STAGE_ART'] = ART
    else: os.environ.pop('LIVEROOM_STAGE_ART', None)
    os.environ['LIVEROOM_NO_STAGE_ART'] = '' if art else '1'   # (without the art: the bundle's copy is not used either)
    pid = lr.start(wait_for_kit=False, args=('--size', str(size[0]), str(size[1])))
    time.sleep(2)
    run('do tab stage', 'wait 600')
    return pid

def run(*lines, timeout=60):
    done = DRIVE + '/done.txt'
    if os.path.exists(done): os.remove(done)
    open(DRIVE + '/run.tmp', 'w').write('\n'.join(lines) + '\n'); os.replace(DRIVE + '/run.tmp', DRIVE + '/run.txt')
    for _ in range(int(timeout * 10)):
        time.sleep(0.1)
        if not os.path.exists(DRIVE + '/run.txt') and os.path.exists(done):
            text = open(done).read()
            if text.strip() != 'ok': print('driver:', text.strip())
            return text.strip() == 'ok'
    raise Exception('the driver did not finish: %r' % (lines,))

def dump():
    f = DRIVE + '/stage.json'
    if os.path.exists(f): os.remove(f)
    run('do stagetab dump ' + f)
    return json.load(open(f))

def settled(timeout=30.0):
    """the dump once the composite in view is the one asked for (the art thread has finished)"""
    end = time.time() + timeout
    while True:
        d = dump()
        rv = d.get('roomView', {})
        if (not rv.get('busy') and rv.get('frame', {}).get('current')) or time.time() > end:
            return d
        time.sleep(0.3)

def crop_for(w, h):
    s = min(w / SW, h / SH)
    vw, vh = w / s, h / s
    above, below = SY, MH - (SY + SH)
    return (SX + SW / 2 - vw / 2, SY - (vh - SH) * above / (above + below), vw, vh)

def overlap(a, b, gap=0): return a['x'] < b['x'] + b['w'] + gap and b['x'] < a['x'] + a['w'] + gap and a['y'] < b['y'] + b['h'] + gap and b['y'] < a['y'] + a['h'] + gap
def inside(a, b): return a['x'] >= b['x'] - 0.5 and a['y'] >= b['y'] - 0.5 and a['x'] + a['w'] <= b['x'] + b['w'] + 0.5 and a['y'] + a['h'] <= b['y'] + b['h'] + 0.5
def centre(r): return (r['x'] + r['w'] / 2.0, r['y'] + r['h'] / 2.0)

def place_point(rv, place):
    """a point that is the place: its floor patch's middle, or (a catalogue without patches) the middle of its biggest piece"""
    p = next(q for q in rv['places'] if q['id'] == place)
    if p.get('floor') and p['floor']['w'] > 0:
        return centre(p['floor'])
    pieces = [q for q in rv['pieces'] if q['place'] == place and q.get('rect')]
    r = max(pieces, key=lambda q: q['rect']['w'] * q['rect']['h'])['rect']
    return (r['x'] + r['w'] / 2, r['y'] + r['h'] * 0.6)

def crop_table():
    """the stage-artist's crops for a room area (in full-size master pixels), held against P1's rule at full size"""
    print('-- the crop rule against the stage-artist\'s table (full-size master 6000 x 3600, safe [1080, 744, 3840, 2160])')
    table = [((1240, 585), (711, 744, 4578, 2160)), ((1240, 508), (364, 744, 5272, 2160)), ((2560, 1410), (1039, 744, 3922, 2160)),
             ((2560, 1250), (788, 744, 4424, 2160)), ((860, 585), (1080, 510, 3840, 2612))]
    for (w, h), want in table:
        s = min(w / 3840, h / 2160); vw, vh = w / s, h / s
        got = (3000 - vw / 2, 744 - (vh - 2160) * 744 / (744 + 696), vw, vh)
        check('room area %dx%d shows %s (rule: %s)' % (w, h, want, tuple(round(v) for v in got)), all(abs(a - b) <= 1.5 for a, b in zip(got, want)))

def band_checks(d, n, size, settings):
    rv = d['roomView']
    room = d['room']
    label = '%d@%dx%d%s' % (n, size[0], size[1], ' (settings open)' if settings else '')
    want = crop_for(room['w'], room['h'])
    got = (rv['crop']['x'], rv['crop']['y'], rv['crop']['w'], rv['crop']['h'])
    check('%s: the crop is P1\'s rule for a %dx%d room area' % (label, room['w'], room['h']), all(abs(a - b) < 0.6 for a, b in zip(got, want)), (got, want))
    safe = rv['safeShown']
    check('%s: the safe frame is shown whole and fills the width or the height' % label,
          safe['x'] >= -0.6 and safe['y'] >= -0.6 and safe['x'] + safe['w'] <= room['w'] + 0.6 and safe['y'] + safe['h'] <= room['h'] + 0.6
          and (abs(safe['w'] - room['w']) < 1 or abs(safe['h'] - room['h']) < 1), safe)
    f = rv.get('frame', {})
    check('%s: the composite is the room area at the display\'s pixels (%sx%s, scale %s)' % (label, f.get('w'), f.get('h'), f.get('scale')),
          f.get('current') and abs(f['w'] - room['w'] * f['scale']) <= 1 and abs(f['h'] - room['h'] * f['scale']) <= 1, f)
    check('%s: every picture the catalogue names was read (%s)' % (label, f.get('missing')), not f.get('missing'))
    players = [m for m in d['markers']]
    inroom = [m for m in players if m.get('station')]
    tags = rv['tags']
    roomRect = {'x': 0, 'y': 0, 'w': room['w'], 'h': room['h']}
    check('%s: one name tag per player in the room (%d of %d players)' % (label, len(tags), len(players)), len(tags) == len(inroom))
    check('%s: every tag is inside the room' % label, all(inside(t['rect'], roomRect) for t in tags), [t['rect'] for t in tags if not inside(t['rect'], roomRect)])
    touching = [(a['text'], b['text']) for i, a in enumerate(tags) for b in tags[i + 1:] if overlap(a['rect'], b['rect'], 2)]
    check('%s: no two tags touch (2 pt) %s' % (label, touching), not touching)
    # the strip: in the order the tags stand across the picture, those not in the room last
    by_owner = {t['owner']: centre(t['rect'])[0] for t in tags}
    order = d['strip']['order']
    xs = [by_owner[o] for o in order if o in by_owner]
    outside = [o for o in order if o not in by_owner]
    check('%s: the strip\'s entries stand in the order of the tags across the room, those not in the room last' % label,
          xs == sorted(xs) and order[len(xs):] == outside, (order, by_owner))
    L = d['strip']['rect']['w'] - 16
    w = max(168, min(240, (L - 8 * (n - 1)) // n)) if n else 0
    check('%s: each entry is %d wide (P3\'s rule for %d in %d)' % (label, w, n, L), all(m['rect']['w'] == w for m in players), sorted({m['rect']['w'] for m in players}))
    # every player's own gear that the catalogue has is drawn, and nothing of theirs stands at another place
    pieces = rv['pieces']
    wrong = [p for p in pieces if p['owner'] and p['place'] != 'v' and next((m for m in players if m['player'] == p['owner']), {}).get('station') != p['place']]
    check('%s: every piece at an occupied place is its player\'s place' % label, not wrong, wrong[:3])
    bare = [m for m in inroom if not any(p['place'] == m['station'] for p in pieces)]
    # (a place none of whose spots the half catalogue has pictures for, a front mic but the first, is the catalogue's gap, not the app's)
    drawable = lambda place: any(stage['layers'].get(sp['id']) for sp in stage['spots'] if sp['station'] == place)
    gaps = [m['name'] + ' at ' + m['station'] for m in bare if not drawable(m['station'])]
    if gaps: print('      (nothing drawn for %s: the catalogue has no picture for any spot there)' % gaps)
    check('%s: every player in the room has something drawn at their place, their own gear or the room\'s (%s bare)' % (label, [m['name'] for m in bare if drawable(m['station'])]),
          not [m for m in bare if drawable(m['station'])])
    fallback = ['%s at %s (wanted %s)' % (p['spot'], p['place'], p.get('wanted')) for p in pieces if p['house'] and p.get('wanted') and p['place'] not in {q['id'] for q in rv['places'] if q['free']}]
    check('%s: no player\'s own gear falls back to the room\'s %s' % (label, fallback), not fallback)
    nomix = [m['name'] for m in players if m.get('noMix')]
    check('%s: past the eighth player, each strip entry says "No mix of their own" (%s)' % (label, nomix), len(nomix) == max(0, n - 8))
    free = {p['id'] for p in rv['places'] if p['free']}
    check('%s: free places show only the room\'s own gear' % label, all(p['house'] for p in pieces if p['place'] in free), [p for p in pieces if p['place'] in free and not p['house']][:3])
    return f

def sweep(size):
    print('-- %dx%d' % size)
    shutil.rmtree(lr.DATA, ignore_errors=True); os.makedirs(lr.DATA)
    if os.path.exists(lr.REAL + '/plugins.xml'): shutil.copy(lr.REAL + '/plugins.xml', lr.DATA + '/plugins.xml')
    start_copy(size)
    timings = []
    try:
        d = settled()
        check('%dx%d: the Stage is the photoreal room, from %s' % (size[0], size[1], d.get('artFolder')), d['photoreal'] and os.path.realpath(d.get('artFolder', '')) == os.path.realpath(ART))
        empty_f = d['roomView'].get('frame', {})
        check('%dx%d, no players: the strip is 96 tall and holds the empty state' % size, d['strip']['rect']['h'] == 96 and d.get('emptyCard'), d['strip']['rect'])
        check('%dx%d, no players: every place shows the room\'s own gear only' % size, all(p['house'] for p in d['roomView']['pieces']) and d['roomView']['pieces'])
        run('shot %s/photo-%d-0.png' % (OUT, size[0]))
        timings.append((0, empty_f.get('ms'), empty_f.get('baseMs'), d['roomView']['footprintMB'], empty_f.get('cacheMB')))
        added = 0
        for n in BANDS:
            while added < n:
                add_player(added)
                added += 1
            run('do stagetab select none', 'do stagetab quiet', 'wait 300')
            d = settled()
            f = band_checks(d, n, size, False)
            timings.append((n, f.get('ms'), f.get('baseMs'), d['roomView']['footprintMB'], f.get('cacheMB')))
            run('shot %s/photo-%d-%d.png' % (OUT, size[0], n))
            # Player settings open: the room narrows, the picture rescales, the strip re-flows
            run('do stagetab select %d' % d['markers'][0]['player'], 'do stagetab quiet', 'wait 300')
            d = settled()
            band_checks(d, n, size, True)
            if n == 1 and size == (1440, 900):
                amp = next((r for sec in d.get('inspector', {}).get('sections', []) for r in sec.get('rows', []) if r.startswith('Amp shown=')), '')
                if 'Tone King' in str(d.get('inspector', {})) or amp.split('=', 1)[-1] not in ('', 'No amp'):
                    check('Tone King\'s amp reads as what it is ("%s")' % amp, amp.split('=', 1)[-1].split(' (')[0].endswith(' combo'))
            run('shot %s/photo-%d-%d-settings.png' % (OUT, size[0], n))
        # the same copy's own figures, and what the composite holds
        d = settled()
        f = d['roomView']['frame']
        print('   composite %dx%d: %.0f ms (plate %.0f ms); picture %.1f MB, plate kept %.1f MB, layers %.1f MB, at this size %.1f MB, outlines and patches %.1f MB, masks %.2f MB; footprint %.0f MB'
              % (f['w'], f['h'], f['ms'], f['baseMs'], f['pictureMB'], f['baseMB'], f['cacheMB'], f.get('scaledMB', 0), f['outlineMB'], f['maskMB'], d['roomView']['footprintMB']))
        for t in timings:
            print('   %2d players: composite %s ms (plate %s ms), footprint %.0f MB, layers %.1f MB' % (t[0], '%.0f' % t[1] if t[1] else '-', '%.0f' % t[2] if t[2] else '-', t[3], t[4] or 0))
    finally:
        lr.stop()
    return timings

def without_art(size):
    """the same twelve players with the older room picture: the footprint the art is compared with"""
    shutil.rmtree(lr.DATA, ignore_errors=True); os.makedirs(lr.DATA)
    if os.path.exists(lr.REAL + '/plugins.xml'): shutil.copy(lr.REAL + '/plugins.xml', lr.DATA + '/plugins.xml')
    start_copy(size, art=False)
    try:
        for i in range(12):
            add_player(i)
        run('do stagetab select none', 'wait 1500')
        d = dump()
        check('%dx%d without LIVEROOM_STAGE_ART: the older room picture' % size, not d['photoreal'])
        return d['roomView'].get('footprintMB') or float(subprocess.run(['ps', '-o', 'rss=', '-p', open(lr.WORK + '/pid').read()], capture_output=True, text=True).stdout) / 1024
    finally:
        lr.stop()

def pointing():
    """at 1440: offer, select, outline, drag, swap, refusal"""
    print('-- pointing and dragging at 1440 x 900')
    lr.fresh_band()   # (the real band: a drummer, a guitarist, a bassist, with their plugins)
    start_copy((1440, 900))
    try:
        run('do stagetab select none', 'wait 300')
        d = settled()
        rv = d['roomView']
        room = d['room']
        to_window = lambda p: (room['x'] + p[0], room['y'] + p[1])
        free = [p for p in rv['places'] if p['free']]
        k1 = next(p for p in rv['places'] if p['id'] == 'k1')
        check('Right keys is free in the real band', k1['free'])
        fx, fy = to_window(place_point(rv, 'k1'))
        run('mouse window move %.1f %.1f' % (fx, fy), 'wait 300')
        d = dump(); rv = d['roomView']
        check('pointing at Right keys\' floor offers it (hover %r, help %r)' % (rv['hoverFree'], rv['helpName']), rv['hoverFree'] == 'k1' and rv['helpName'] == 'Right keys.')
        run('shot %s/photo-1440-offer.png' % OUT)
        run('mouse window down %.1f %.1f' % (fx, fy), 'mouse window up %.1f %.1f' % (fx, fy), 'wait 400')
        d = dump()
        check('a click on it opens Add player, the place wished for and Keys chosen (%r)' % d.get('sheetState', {}).get('placeLine'),
              d.get('sheetState', {}).get('wish') == 'k1' and 'Right keys' in d.get('sheetState', {}).get('placeLine', ''))
        check('...and the room lights the place the player will take, with their name', d['roomView']['litChosen'] == 'k1' and d['roomView']['litLabel'], d['roomView']['litLabel'])
        sh = d.get('sheetState', {})
        check('...Keys\' sound is Choose later, never a drum plugin, with the line under it (%r, %r)' % (sh.get('sound'), sh.get('soundNote')),
              sh.get('sound') == 'Choose later' and sh.get('soundNote', '').startswith('Live Room has no keyboard sound of its own yet.'))
        card = d.get('sheetState', {}).get('cardRect')
        check('...and the sheet stands to the other side, the lit place in sight (card %s, place at %.0f, %.0f)' % (card, fx, fy),
              card and not (card['x'] <= fx <= card['x'] + card['w'] and card['y'] <= fy <= card['y'] + card['h']))
        run('shot %s/photo-1440-sheet.png' % OUT)
        run('do stagetab sheet off', 'wait 300')
        # select a guitarist by their gear
        d = settled(); rv = d['roomView']
        guitar = next((p for p in rv['pieces'] if p['owner'] and not p['house'] and p['spot'].endswith('standA')), None)
        check('the real band\'s guitarist has a guitar on a stand', guitar is not None, [p['spot'] + '/' + p['item'] for p in rv['pieces'] if p['owner']])
        if guitar:
            gx, gy = to_window((guitar['rect']['x'] + guitar['rect']['w'] * 0.5, guitar['rect']['y'] + guitar['rect']['h'] * 0.55))
            run('mouse window move %.1f %.1f' % (gx, gy), 'wait 300')
            d = dump(); rv = d['roomView']
            check('pointing at the guitar outlines its player and lights their strip entry (%r)' % rv['helpName'],
                  rv['hoverOwner'] == guitar['owner'] and any(m['pointed'] for m in d['markers'] if m['player'] == guitar['owner']))
            run('shot %s/photo-1440-hover.png' % OUT)
            run('mouse window down %.1f %.1f' % (gx, gy), 'mouse window up %.1f %.1f' % (gx, gy), 'wait 400')
            d = dump(); rv = d['roomView']
            check('a click selects the guitar and its player; Player settings opens', rv['selected'] == guitar['owner'] and rv['selectedMember'] == guitar['member'] and d['inspectorShown'])
            run('shot %s/photo-1440-selected.png' % OUT)
            # drag the guitarist to Front middle (free): a move
            s5 = next(p for p in rv['places'] if p['id'] == 's5')
            tx, ty = to_window(place_point(rv, 's5'))
            run('mouse window down %.1f %.1f' % (gx, gy), 'mouse window drag %.1f %.1f' % ((gx + tx) / 2, (gy + ty) / 2), 'mouse window drag %.1f %.1f' % (tx, ty), 'wait 200')
            d = dump(); rv = d['roomView']
            check('dragging over Front middle targets it (%r, help %r)' % (rv['dragTarget'], rv['help']), rv['dragging'] and rv['dragTarget'] == 's5')
            takes = rv.get('dragTakes', [])
            check('...every place that would take the guitarist is outlined by its gear, the free guitar places among them (%s)' % takes,
                  's5' in takes and all(p['id'] in takes for p in rv['places'] if p['free'] and p['id'].startswith('s')) and not any(t.startswith(('d', 'k', 'v')) for t in takes))
            check('...and no front mic offers itself to a guitarist (%s)' % rv.get('dragOffers'), not rv.get('dragOffers'))
            run('shot %s/photo-1440-drag.png' % OUT)
            run('mouse window up %.1f %.1f' % (tx, ty), 'wait 500')
            d = settled()
            st = {m['player']: m['station'] for m in d['markers']}
            check('the drop moves the guitarist to Front middle', st[guitar['owner']] == 's5', st)
            run('do stagetab windowkey command + Z', 'wait 500')
            d = settled()
            st = {m['player']: m['station'] for m in d['markers']}
            check('Cmd Z puts them back', st[guitar['owner']] == guitar['place'], st)
            # a refused drop: the guitarist over the drum riser
            d1 = next(p for p in d['roomView']['places'] if p['id'] == 'd1')
            rx, ry = to_window(place_point(d['roomView'], 'd1'))
            run('mouse window down %.1f %.1f' % (gx, gy), 'mouse window drag %.1f %.1f' % (gx + 20, gy - 20), 'mouse window drag %.1f %.1f' % (rx, ry), 'wait 200')
            d = dump(); rv = d['roomView']
            check('over the drum riser nothing is targeted, and the help line says why (%r)' % rv['help'], rv['dragTarget'] == '' and 'plays drums' in rv['help'] or 'is for' in rv['help'])
            run('mouse window up %.1f %.1f' % (rx, ry), 'wait 400')
            d = settled()
            st2 = {m['player']: m['station'] for m in d['markers']}
            check('...and the drop there changes nothing', st2 == st, (st, st2))
        # S5: a microphone row in the strip has its live light on, solid
        d = settled()
        mics = [r for m in d['markers'] for r in m.get('rows', []) if 'Vocal' in r.get('name', '')]
        check('a microphone\'s row in the strip shows its live light on (%s)' % [(r['name'], r['live']) for r in mics], mics and all(r['live'] == 'on' for r in mics))
        # M2 with a singer: a free front mic (no gear of its own) shows its offer while a singer is dragged
        add_player(4)
        run('do stagetab select none', 'do stagetab quiet', 'wait 300')
        d = settled(); rv = d['roomView']
        singer = next(m for m in d['markers'] if m['name'] == 'Vocalist')
        mic = next((p for p in rv['pieces'] if p['owner'] == singer['player'] and not p['house']), None)
        free_v = [p['id'] for p in rv['places'] if p['free'] and p['id'].startswith('v')]
        if mic and free_v:
            # (not selected first: a drag selects nobody until the drop, so the room keeps its size under the pointer)
            mx, my = to_window((mic['rect']['x'] + mic['rect']['w'] * 0.5, mic['rect']['y'] + mic['rect']['h'] * 0.5))
            tx, ty = to_window(place_point(rv, free_v[0]))
            run('mouse window down %.1f %.1f' % (mx, my), 'mouse window drag %.1f %.1f' % (mx + 15, my + 10), 'mouse window drag %.1f %.1f' % (tx, ty), 'wait 300')
            rv = dump()['roomView']
            check('dragging a singer, every free front mic offers itself (%s of %s), the one under the pointer targeted (%r)' % (rv.get('dragOffers'), free_v, rv['dragTarget']),
                  sorted(rv.get('dragOffers', [])) == sorted(p for p in free_v) and rv['dragTarget'] == free_v[0])
            d2 = dump()
            check('...and the drag selected nobody: Player settings stays shut, the room keeps its size (%s, %s)' % (d2['inspectorShown'], d2['room']['w']),
                  not d2['inspectorShown'] and d2['room']['w'] == room['w'])
            run('shot %s/photo-1440-drag-singer.png' % OUT)
            run('mouse window drag %.1f %.1f' % (mx, my), 'wait 100', 'mouse window up %.1f %.1f' % (mx, my), 'wait 400')
            d2 = dump()
            # (a drag only moves, never opens Gear: the owner's word of 2026-12-11)
            check('dropped back on their own place: nothing moves, nobody is selected, Gear stays shut (%s, %s, %s)' % (d2['selected'], d2['inspectorShown'], {m['name']: m.get('station') for m in d2['markers']}),
                  d2['selected'] == 0 and not d2['inspectorShown'] and {m['name']: m.get('station') for m in d2['markers']}['Vocalist'] == singer['station'])
        else:
            check('the new singer has a mic in the room and a front mic is free (%s, %s)' % (mic, free_v), False)
        # every item the room can ask for is one the stage-artist's catalogue makes (art/items.json): with the full
        # catalogue, each player's own instrument and amp are drawn
        run('do stagetab room items %s/items.txt' % DRIVE, 'wait 100')
        asked = open(DRIVE + '/items.txt').read().split()
        made = {i['id'] for i in json.load(open(lr.REPO + '/art/items.json'))['items']}
        check('every item id the room can ask for (%d) is in art/items.json %s' % (len(asked), sorted(set(asked) - made)), asked and set(asked) <= made)
        # Live Room > Credits... (P10): every model in Assets/stage/credits.json, its maker and licence, in the window's words
        run('do stagetab credits %s/credits.txt' % DRIVE, 'wait 200')
        text = open(DRIVE + '/credits.txt').read() if os.path.exists(DRIVE + '/credits.txt') else ''
        listed = json.load(open(lr.REPO + '/Assets/stage/credits.json'))
        items = listed['instruments'] + listed.get('room', [])
        missing = [i['title'] for i in items if i['title'] not in text or i['author'] not in text or i['licence'] not in text]
        check('the Credits window lists all %d models with maker and licence %s' % (len(items), missing), items and not missing)
        run('do stagetab credits open', 'wait 600', 'shot %s/photo-credits.png' % OUT)
        # P11: Tab through the places in strip order, free ones too; Return acts; VoiceOver's group and elements
        run('do stagetab select none', 'wait 200')
        d = settled(); rv = d['roomView']
        order = [e['place'] for e in rv['voiceOver']]
        check('VoiceOver: the room is a group "Room" with one element per place (%d of %d), each a button in it' % (len(order), len(rv['places'])),
              rv['voiceOverGroup'] == 'Room' and len(order) == len(rv['places']) and all(e['role'] == 'button' and e['press'] for e in rv['voiceOver']))
        taken = {m['station']: m for m in d['markers'] if m.get('station')}
        strip_places = [next(m['station'] for m in d['markers'] if m['player'] == o) for o in d['strip']['order'] if any(m['player'] == o and m.get('station') for m in d['markers'])]
        check('...in strip order: the occupied places in the order of the strip\'s entries (%s, %s)' % ([p for p in order if p in taken], strip_places), [p for p in order if p in taken] == strip_places)
        yash = next(m for m in d['markers'] if m['name'] == 'Yash')
        said = next(e for e in rv['voiceOver'] if e['place'] == yash['station'])
        check('...an occupied place says who, where, each instrument live or standby, and the warning (%r)' % said['title'],
              said['title'].startswith('Yash, Front left.') and ', live.' in said['title'] and 'standby.' in said['title'] and 'Warning:' in said['title'] and said['menu'])
        warned = said['title'][said['title'].find('Warning:'):]
        check('...each warning named with its instrument (%r)' % warned, warned.startswith('Warning: ') and ', ' in warned.split('Warning: ', 1)[1].split('.')[0])
        k1 = next(e for e in rv['voiceOver'] if e['place'] == 'k1')
        check('...a free place says so and offers Add player (%r)' % k1['title'], k1['title'] == 'Right keys, free. A place for a keyboard player. Add a player here.' and not k1['menu'])
        seen = []
        for i in range(len(order)):
            run('do stagetab room key tab', 'wait 120')
            seen.append(dump()['roomView']['focusedPlace'])
        check('Tab steps through every place in that order (%s)' % seen, seen == order)
        run('do stagetab room key shift + tab', 'wait 120')
        check('Shift Tab steps back (%s)' % dump()['roomView']['focusedPlace'], dump()['roomView']['focusedPlace'] == order[-2])
        while dump()['roomView']['focusedPlace'] != 'k1':
            run('do stagetab room key shift + tab', 'wait 80')
        d = dump()
        check('a focused free place shows its patch and offer (hover %r)' % d['roomView']['hoverFree'], d['roomView']['hoverFree'] == 'k1')
        run('shot %s/photo-1440-tab-free.png' % OUT)
        run('do stagetab room key return', 'wait 400')
        d = dump()
        check('Return on it opens Add player for that place', d.get('sheetState', {}).get('wish') == 'k1')
        run('do stagetab sheet off', 'wait 300')
        while dump()['roomView']['focusedPlace'] != yash['station']:
            run('do stagetab room key tab', 'wait 80')
        d = dump()
        check('a focused occupied place outlines its player (hover %s)' % d['roomView']['hoverOwner'], d['roomView']['hoverOwner'] == yash['player'])
        run('shot %s/photo-1440-tab-player.png' % OUT)
        run('do stagetab room key spacebar', 'wait 300')
        d = dump()
        check('Space selects the player there', d['selected'] == yash['player'] and d['inspectorShown'])
        # S3: "Not shown in the room" (a third guitar; a guitar for the drummer) and "Amp shown" with no amp, in Player settings
        d = settled()
        yash = next(m for m in d['markers'] if m['name'] == 'Yash')
        drummer = next(m for m in d['markers'] if m.get('station', '').startswith('d'))
        def settings_rows():
            ins = dump().get('inspector', {})
            return [r for sec in ins.get('sections', []) for r in sec.get('rows', [])]
        run('do stagetab add 1 to %d' % yash['player'], 'do stagetab quiet', 'wait 600')
        rows = settings_rows()
        line = dump().get('inspector', {}).get('shownNote', '')
        check('a third guitar: "%s"' % line, 'there are two guitar stands, and the live guitar always has one. It plays and records as normal.' in line)
        check('...with no Amp shown line while it is not shown', not any(r.startswith('Amp shown=') for r in rows))
        run('shot %s/photo-1440-notshown-guitar.png' % OUT)
        third = next(r['id'] for r in dump()['inspector']['listRows'] if r['name'] == 'Electric 2')
        run('do stagetab live %d' % third, 'do stagetab quiet', 'wait 600')
        amp = next((r for r in settings_rows() if r.startswith('Amp shown=')), '')
        check('made live it is shown, and with no amp in its sound Amp shown reads "%s"' % amp, amp.startswith("Amp shown=The room's amp") and not dump()['inspector'].get('shownNote'))
        run('shot %s/photo-1440-noamp.png' % OUT)
        run('do stagetab add 1 to %d' % drummer['player'], 'do stagetab quiet', 'wait 600')
        line = dump().get('inspector', {}).get('shownNote', '')
        check('a guitar for the drummer: "%s"' % line, 'there is no guitar stand at a drum place. It plays and records as normal.' in line)
        check('...and no Amp shown line for a guitar that is not shown', not any(r.startswith('Amp shown=') for r in settings_rows()))
        st = {m['name']: m.get('station') for m in dump()['markers']}
        check('...and nobody has moved (%s)' % st, st.get('Yash') == yash['station'] and st.get(drummer['name']) == drummer['station'])
        run('shot %s/photo-1440-notshown-drummer.png' % OUT)
        # bare floor deselects
        run('do stagetab floor', 'wait 300')
        d = dump()
        check('a click on bare floor deselects and closes Player settings', d['roomView']['selected'] == 0 and not d['inspectorShown'])
    finally:
        lr.stop()

def refusal():
    """a catalogue drawn for other places is refused: the older room, and the reason in the copy's log"""
    global ART
    print('-- a catalogue whose places are not the app\'s')
    wrong = lr.WORK + '/wrong-catalogue'
    shutil.rmtree(wrong, ignore_errors=True); os.makedirs(wrong)
    j = json.load(open(BUNDLED + '/stage.json'))
    j['stations'][0]['name'] = 'Somewhere else'
    json.dump(j, open(wrong + '/stage.json', 'w'))
    keep = ART; ART = wrong
    shutil.rmtree(lr.DATA, ignore_errors=True); os.makedirs(lr.DATA)
    start_copy((1440, 900))
    try:
        d = dump()
        log = open(lr.WORK + '/app.log').read()
        check('a catalogue whose places differ from the table is refused: the older room (%s), and the log says why' % d['photoreal'],
              not d['photoreal'] and "not the app's table of places" in log)
    finally:
        lr.stop(); ART = keep

def vmmap_summary(pid):
    """the copy's footprint and its biggest malloc regions, as vmmap -summary reads them (read-only)"""
    out = subprocess.run(['vmmap', '-summary', str(pid)], capture_output=True, text=True).stdout
    keep = [l for l in out.splitlines() if l.startswith(('Physical footprint', 'MALLOC_LARGE', 'MALLOC_SMALL', 'MALLOC_TINY', 'CG image', 'CoreGraphics', 'IOSurface', 'ImageIO', 'TOTAL'))]
    return keep

def repeated(size=(1440, 900), times=60):
    """the same twelve players composited again and again: the footprint must level off, not keep climbing"""
    print('-- repeated composites at %dx%d, twelve players' % size)
    shutil.rmtree(lr.DATA, ignore_errors=True); os.makedirs(lr.DATA)
    if os.path.exists(lr.REAL + '/plugins.xml'): shutil.copy(lr.REAL + '/plugins.xml', lr.DATA + '/plugins.xml')
    start_copy(size)
    pid = int(open(lr.WORK + '/pid').read())
    try:
        for i in range(12):
            add_player(i)
        run('do stagetab select none', 'do stagetab quiet', 'wait 300')
        settled()
        for l in vmmap_summary(pid): print('   before: ' + l)
        prints, again_ms = [], []
        for k in range(times):
            # every fifth time Player settings opens or closes: a new size, so the plate and its buffers are made again too
            if k % 5 == 4:
                run('do stagetab select %s' % ('none' if k % 10 == 9 else '%d' % dump()['markers'][0]['player']), 'wait 400')
            else:
                run('do stagetab room again', 'wait 50')
            d = settled()
            if k % 10 == 8:   # (a composite of the same band at the same size: only the layers drawn again)
                again_ms.append(d['roomView']['frame']['ms'])
            if k % 10 == 9:
                prints.append(d['roomView']['footprintMB'])
                print('   after %2d composites: footprint %.0f MB, composite %.0f ms (plate %.0f ms)' % (k + 1, prints[-1], d['roomView']['frame']['ms'], d['roomView']['frame']['baseMs']))
        for l in vmmap_summary(pid): print('   after: ' + l)
        print('   the same band again at the same size: %s ms' % ', '.join('%.0f' % m for m in again_ms))
        first, last = prints[1], prints[-1]
        check('the footprint levels off over %d composites (%.0f MB after 20, %.0f MB after %d: %+.0f MB)' % (times, first, last, times, last - first), last - first < 40)
    finally:
        lr.stop()

if __name__ == '__main__':
    only = os.environ.get('PHOTO_ONLY', '')   # (e.g. PHOTO_ONLY=pointing,memory: those parts alone)
    crop_table()
    results = {}
    for size in SIZES:
        if not only or 'sizes' in only: results[size] = sweep(size)
    if not only or 'pointing' in only: pointing()
    if not only or 'refuse' in only: refusal()
    if not only or 'repeat' in only:
        repeated()
        repeated((1920, 1080))
    base = without_art((1440, 900)) if not only or 'memory' in only else 0
    print('\n-- memory: twelve players at 1440 x 900 without the art: %.0f MB footprint' % base)
    for size in [z for z in SIZES if z in results]:
        t = results[size][-1]
        print('   %dx%d with the art, twelve players: %.0f MB footprint (%+.0f MB), composite %.0f ms' % (size[0], size[1], t[3], t[3] - base, t[1] or 0))
    print('\n%d checks, %d failed' % (count[0], len(failures)))
    for f in failures: print('  FAIL', f)
    print('pictures in', OUT)
    sys.exit(1 if failures else 0)

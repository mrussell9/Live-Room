# Pictures of the Stage tab (redesign stage 3b, one home per setting) for comparing with Design/mockups/stage.html, and
# the marker lane: for 1 to 8 players at 1440 and 1 to 12 at 1240 no marker overlaps another or any player's gear, and
# as few lanes appear as hold every marker at 168 px or more (one, two, three), with Player settings open and closed
# (owner's review, 2026-12-08: it closes; the room and its lane then take the whole width). At 1240 x 760 after the type
# step (one point larger everywhere) nothing in the toolbar is cut or overlapping, and Record take's "Song" caption gives
# way in its turn. Silent test copy with its own data folder (Tests/lr.py); never
# the real app.
#   python3 Tests/stage_shots.py            the band (a copy of the real one) at 1440 and 1240, then an empty band
# Pictures go to Design/build/stage3b/.
import json, os, re, shutil, subprocess, sys, time
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import lr

OUT = lr.REPO + '/Design/build/stage3b'
DRIVE = lr.WORK + '/drive'
os.makedirs(OUT, exist_ok=True)

def start_copy(wait_for_band=True, args=()):
    """starts the copy with the test driver on; returns once it answers (a band with no drummer too: lr.start never waits for one)"""
    shutil.rmtree(DRIVE, ignore_errors=True); os.makedirs(DRIVE)
    os.environ['LIVEROOM_STUDIO_TEST'] = DRIVE
    pid = lr.start(wait_for_kit=False, args=args)
    if not wait_for_band: time.sleep(2)
    return pid

def run(*lines, timeout=30):
    done = DRIVE + '/done.txt'
    if os.path.exists(done): os.remove(done)
    # (written whole, then renamed into place: the driver polls for run.txt and must never read it half-written)
    open(DRIVE + '/run.tmp', 'w').write('\n'.join(lines) + '\n'); os.replace(DRIVE + '/run.tmp', DRIVE + '/run.txt')
    for _ in range(int(timeout * 10)):
        time.sleep(0.1)
        # (the driver rewrites done.txt on every idle tick, so it only means "finished" once it has taken run.txt)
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

failures = []
def check(what, ok):
    print(('ok    ' if ok else 'FAIL  ') + what)
    if not ok: failures.append(what)

def state(): time.sleep(0.3); return lr.get('/state')
def rig_of(i): return next((r for m in state()['members'] for r in m['rig'] if r['id'] == i), None)

def overlap(a, b): return a['x'] < b['x'] + b['w'] and b['x'] < a['x'] + a['w'] and a['y'] < b['y'] + b['h'] and b['y'] < a['y'] + a['h']
def inside(a, b): return a['x'] >= b['x'] and a['y'] >= b['y'] and a['x'] + a['w'] <= b['x'] + b['w'] and a['y'] + a['h'] <= b['y'] + b['h']

def lane_checks(d, n, width):
    """the marker lane, for a band of n players at this window width"""
    ms = d['markers']
    L = d['room']['w'] - 16
    per = max(1, (L + 8) // 176)           # (how many 168 px markers with 8 px gaps fit side by side)
    lanes = -(-n // per)                    # (as few lanes as hold them all: one, two, three...)
    print('      %d players at %d: lanes %s, room %d, markers %s' % (n, width, d['lanes'], d['room']['w'], [(m['name'], m['lane'], m['rect']['x'], m['rect']['y'], m['rect']['w']) for m in ms]))
    check('%d@%d: one marker per player (%d)' % (n, width, len(ms)), len(ms) == n)
    check('%d@%d: %d lane(s), as %d markers of 168 px fit side by side in %d px (%s)' % (n, width, lanes, per, L, d['lanes']), d['lanes'] == lanes)
    counts = [sum(1 for m in ms if m['lane'] == k) for k in range(lanes)]
    check('%d@%d: players dealt to the lanes in turn, none fuller than fits (%s per lane)' % (n, width, counts), all(0 < c <= per for c in counts) and max(counts) - min(counts) <= 1)
    check('%d@%d: no marker overlaps another' % (n, width), not any(overlap(a['rect'], b['rect']) for i, a in enumerate(ms) for b in ms[i + 1:]))
    # the plan's rule is the floor mats: a sprite's box holds transparent space around the drawing, so sprite boxes are printed, not checked (the pictures are looked at)
    hits = [(m['name'], o['name']) for m in ms for o in ms if overlap(m['rect'], o['mat'])]
    check('%d@%d: no marker overlaps any player\'s floor mat %s' % (n, width, hits[:2]), not hits)
    boxes = [(m['name'], o['name']) for m in ms for o in ms for g in ([o['gear']] if isinstance(o.get('gear'), dict) else list(o.get('gear') or [])) if overlap(m['rect'], g)]
    if boxes: print('      (sprite boxes a marker crosses, for information: %s)' % boxes[:4])
    check('%d@%d: every marker is inside the room' % (n, width), all(inside(m['rect'], d['room']) for m in ms))
    widths = {m['lane']: m['rect']['w'] for m in ms}
    check('%d@%d: markers are 168 to 240 px wide (%s)' % (n, width, sorted({m['rect']['w'] for m in ms})), all(168 <= m['rect']['w'] <= 240 for m in ms))
    check('%d@%d: no marker has a fader' % (n, width), all(r['fader'] is None for m in ms for r in m['rows']))
    # the leaders are drawn by the room, under every marker (beginner-advocate 2026-12-08: with 12 players they crossed markers' text)
    check('%d@%d: the leader lines are drawn under the markers (by %s, under %s, %d drawn)' % (n, width, d['leadersBy'], d['leadersUnderMarkers'], d['leadersDrawn']),
          d['leadersBy'] == 'room' and d['leadersUnderMarkers'] and (n == 0 or d['leadersDrawn'] > 0))
    # the marker's help line: "Their settings are at the right" only while Player settings is open
    want = 'Their settings are at the right' if d['inspectorShown'] else 'Click to open their settings'
    other = 'Click to open their settings' if d['inspectorShown'] else 'Their settings are at the right'
    check('%d@%d: the markers\' help says "%s" (Player settings %s) (%r)' % (n, width, want, 'open' if d['inspectorShown'] else 'closed', ms[0]['help'] if ms else None),
          all(want in m['help'] and other not in m['help'] for m in ms))

def sweep(width, height, pictures, most=8):
    """from one player to `most` at this window size: the lane at each count"""
    lr.fresh_band()
    start_copy(args=('--size', str(width), str(height)))
    try:
        time.sleep(3)
        run('do tab stage', 'wait 600')
        players = [m['player'] for m in dump()['markers']]
        for p in players[1:]:
            run('do stagetab remove %d now' % p, 'wait 400')
        kinds = [1, 2, 0, 3, 4, 1, 2, 1, 2, 3, 0]   # guitar, bass, drums, keys, vocals, ...
        for n in range(1, most + 1):
            if n > 1:
                run('do stagetab add %d' % kinds[n - 2], 'wait 500')
            run('do stagetab select %d' % dump()['markers'][0]['player'], 'do stagetab quiet', 'wait 400')
            d = dump()
            check('%d@%d: Player settings open with a player selected' % (n, width), d['inspectorShown'])
            lane_checks(d, n, width)
            if n in pictures:
                run('shot %s/%s' % (OUT, pictures[n]))
            # closed: the room takes the whole width, and the lane re-flows by the same rule
            run('do stagetab select none', 'wait 400')
            d = dump()
            check('%d@%d: closed, the room is the whole width (%d of %d)' % (n, width, d['room']['w'], width), not d['inspectorShown'] and d['room']['w'] == width)
            lane_checks(d, n, width)
            if n in pictures:
                run('shot %s/%s' % (OUT, pictures[n].replace('.png', '-closed.png')))
    finally:
        lr.stop()

# --- the band (a copy of the real one), 1440 x 900
lr.fresh_band()
start_copy(args=('--size', '1440', '900'))
try:
    time.sleep(3)   # (plugins settle)
    run('do tab stage', 'wait 600', 'do stagetab quiet', 'wait 300', 'shot %s/stage-3-players-closed.png' % OUT)
    d = dump()
    check('the Stage opens with nobody selected and Player settings closed; the room is the whole width (%s, %s)' % (d['selected'], d['room']['w']),
          d['selected'] == 0 and not d['inspectorShown'] and d['room']['w'] == 1440)
    run('do stagetab select %d' % d['markers'][0]['player'], 'do stagetab quiet', 'wait 400', 'shot %s/stage-3-players.png' % OUT)
    d = dump()
    names = [i['name'] for i in d['toolbar']]
    print('      toolbar:', names)
    check('the toolbar starts with Add player, enabled (%s)' % names[:2], (names[0].startswith('Add player') or names[0].startswith('+')) and d['toolbar'][0]['enabled'])
    check('the toolbar has no Perform / Edit, Update or Save as new... (%s)' % names, not any(n in ('Perform', 'Edit', 'Update', 'Save as new...') for n in names))
    check('Next is one button with the next scene\'s name or none (%s)' % [n for n in names if 'ext' in n], sum(1 for n in names if n.startswith('Next')) <= 1)
    check('a click selects a player: Player settings opens, for them, at its width (%s, %s)' % (d['selected'], d.get('inspector', {}).get('rect')),
          d['inspectorShown'] and d['inspector']['header'] == 'Player settings' and d['selected'] == d['markers'][0]['player'] and d['inspector']['rect']['w'] == d['inspectorWidth'])
    cr, ir = d['inspector']['closeRect'], d['inspector']['rect']
    check('...with a close x at the top right of its header (%s in %s)' % (cr, ir), cr['x'] + cr['w'] >= ir['x'] + ir['w'] - 2 and cr['y'] <= ir['y'] + 2 and cr['h'] <= 24 and cr['w'] >= 20)
    check('no marker overlaps Player settings', not any(overlap(m['rect'], d['inspector']['rect']) for m in d['markers']))
    lane_checks(d, len(d['markers']), 1440)
    ms = d['markers']
    healthy = [r for m in ms for r in m['rows'] if not r['standby'] and r['line'] == '']
    check('healthy rows have no line under them (%d of them)' % len(healthy), len(healthy) > 0)
    # Player settings for the drummer
    run('do stagetab select %d' % lr.DRUMS, 'do stagetab quiet', 'wait 500', 'shot %s/player-settings-drummer.png' % OUT)
    ins = dump()['inspector']
    titles = [x['title'] for x in ins['sections']]
    print('      drummer:', json.dumps(ins['sections'])[:500])
    check('a drummer\'s Player settings: State, Input, Sound; Kit setup with a kit on Superior Drummer (%s)' % titles,
          ins['sections'][0]['rows'][0].startswith('State=') and 'Input' in titles and 'Sound' in titles
          and ('Kit setup' in titles or 'Superior' not in (rig_of(lr.DRUMS)['plugin'] or '')))
    check('...and no Level or Output to mixes (%s)' % titles, 'Level' not in titles and 'Output to mixes' not in titles)
    check('...its list says "live" or "standby" on every row (%s)' % ins['list'], ins['list'] and all(x.endswith('=live') or x.endswith('=standby') for x in ins['list']))
    # a player with three warnings: Yash's vocals have no input in a test copy, the electric loses its input, a second microphone (live, no input)
    yash = next(m for m in state()['members'] if m['name'] == 'Yash')
    el = next(r for r in yash['rig'] if r['label'] == 'Electric')
    lr.cmd(a='input', id=el['id'], ch=-1, wait=0.4)
    run('do stagetab add 4 to %d' % yash['id'], 'wait 600')
    yash = next(m for m in state()['members'] if m['name'] == 'Yash')
    run('do stagetab select %d' % yash['id'], 'do stagetab quiet', 'wait 500', 'shot %s/three-warnings.png' % OUT)
    d = dump()
    ym = next(m for m in d['markers'] if m['player'] == yash['id'])
    lines = [(r['name'], r['line'], r['dot']) for r in ym['rows']]
    print('      Yash\'s rows:', lines)
    check('Yash\'s marker shows three warnings, one line each, in orange (%s)' % lines, sum(1 for r in ym['rows'] if r['line'] and r['dot'] == 'orange') >= 3)
    check('...and still overlaps nothing', not any(overlap(a['rect'], b['rect']) for i, a in enumerate(d['markers']) for b in d['markers'][i + 1:]))
    # recording, with a left-out instrument (shown as while a take records, without recording)
    run('do stagetab pick unrecorded on', 'do stagetab quiet', 'wait 500', 'shot %s/recording.png' % OUT)
    d = dump()
    check('the recording picture has the not-recorded sentence naming Yash\'s electric (%r)' % d['notice'], d['notice'].startswith('Not being recorded: ') and "Yash's electric (no input chosen)" in d['notice'])
    run('do stagetab pick unrecorded off', 'wait 300')
    lr.cmd(a='input', id=el['id'], ch=el['input'], wait=0.4)
    # a player whose mix plays from nowhere: the marker says so
    first = d['markers'][0]['player']
    was = next(m for m in state()['members'] if m['id'] == first)['mix']['output']
    run('do stagetab pick hears %d -1' % first, 'do stagetab quiet', 'wait 400', 'shot %s/hears-nothing.png' % OUT)
    fm = next(m for m in dump()['markers'] if m['player'] == first)
    check('a player hearing nothing has the orange line (%r) and a neutral grey Mix link, not a second orange (%s)' % (fm['hearsNothing'], fm['mixLinkWarn']), fm['hearsNothing'] == 'No headphones chosen' and not fm['mixLinkWarn'])
    # where "No headphones chosen" leads: the Mixes tab on that mix with Hears through's menu open
    run('do stagetab hearsline %d' % first, 'wait 800', 'shot %s/hears-through-menu.png' % OUT, 'do mixertab dump %s/mixer.json' % DRIVE)
    mx = json.load(open(DRIVE + '/mixer.json'))
    name = next(m for m in state()['members'] if m['id'] == first)['name']
    # (JUCE closes a popup menu when the app is not in front, as a test copy behind other windows may be: opened, for this player, counts)
    check('..."No headphones chosen" opens that mix with Hears through\'s menu opened for %s (%s, open %s, opened %s, %s)' % (name, mx['mix'], mx['outputMenuOpen'], mx['outputMenuOpens'], mx['outputMenu'][:1]),
          mx['mix'] == first and (mx['outputMenuOpen'] or mx['outputMenuOpens'] > 0) and mx['outputMenu'][:1] == ['# Where %s hears' % name])
    run('do mixertab closemenu', 'wait 200', 'do tab stage', 'do stagetab pick hears %d %d' % (first, was), 'wait 300')
    for extra in sys.argv[1:]:
        run(*extra.split(';'))
finally:
    lr.stop()

# --- the marker lane, 1 to 8 players at 1440 and 1 to 12 at 1240 (the narrowest window; more than 8 players take a third lane)
sweep(1440, 900, {4: 'stage-4-players-1440.png', 8: 'stage-8-players-1440.png'})
sweep(1240, 760, {8: 'stage-8-players-1240.png', 10: 'stage-10-players-1240.png', 12: 'stage-12-players-1240.png'}, most=12)

# --- 1240 x 760, the smallest window, after the type step: the toolbar's items whole and apart, Record take's caption
lr.fresh_band()
start_copy(args=('--size', '1240', '760'))
try:
    time.sleep(3)
    run('do tab stage', 'wait 600', 'do stagetab quiet', 'wait 300', 'shot %s/stage-1240-closed.png' % OUT)
    d = dump()
    run('do stagetab select %d' % d['markers'][0]['player'], 'do stagetab quiet', 'wait 400', 'shot %s/stage-1240-open.png' % OUT)
    d = dump()
    run('do stagetab windowdump %s/window.json' % DRIVE)
    w = json.load(open(DRIVE + '/window.json'))
    rb = w['recordBand']
    tb = d['toolbar']
    print('      1240 toolbar:', [(t['name'], t['rect']['x'], t['rect']['w']) for t in tb], 'record take', rb['rect'], rb['caption'])
    check('1240: no two toolbar items overlap', not any(overlap(a['rect'], b['rect']) for i, a in enumerate(tb) for b in tb[i + 1:]))
    check('1240: no toolbar item reaches Record take (%s)' % rb['rect'], all(t['rect']['x'] + t['rect']['w'] <= rb['rect']['x'] for t in tb))
    check('1240: Record take keeps its "Song" caption, whole (%r, fits %s)' % (rb['caption'], rb['captionFits']), rb['caption'] == 'Song' and rb['captionFits'])
    check('1240: Add player keeps its words (%s)' % tb[0]['name'], tb[0]['name'].endswith('Add player'))
    check('1240: Player settings fits beside the lane, nothing overlaps it', not any(overlap(m['rect'], d['inspector']['rect']) for m in d['markers']))
    check('1240: the markers\' names fit their headers (%s)' % [(m['name'], m['nameWidth'], m['nameRoom']) for m in d['markers'] if m['nameWidth'] > m['nameRoom']],
          all(m['nameWidth'] <= m['nameRoom'] for m in d['markers']))
    # narrower still (a test copy may be made smaller than the app allows): the caption is the last thing to go
    # (beginner-advocate 2026-12-08: a bare song name beside Record take did not say what it was)
    for narrow in (1040, 940, 820):
        run('do stagetab windowsize %d 760' % narrow, 'wait 800')
        run('do stagetab windowdump %s/window.json' % DRIVE)
        rb2 = json.load(open(DRIVE + '/window.json'))['recordBand']
        d2 = dump()
        names2 = [t['name'] for t in d2['toolbar']]
        print('      %d toolbar:' % narrow, names2, repr(rb2['caption']))
        shed_all = not any(n.startswith('Beat') for n in names2) and not names2[0].endswith('Add player') and not any('ignature' in n or n.endswith('/4') for n in names2)
        check('%d: Record take keeps "Song" until the beat lights, the Next name, Add player\'s words and the time signature have gone (caption %r, all gone %s)' % (narrow, rb2['caption'], shed_all),
              (rb2['caption'] == 'Song' and rb2['captionFits']) or (rb2['caption'] == '' and rb2['noCaption'] and shed_all))
    run('do stagetab windowsize 1240 760', 'wait 600')
    # the Studio at the smallest window, with the type a point larger (looked at by hand)
    run('do tab studio', 'wait 1200', 'shot %s/studio-1240.png' % OUT, 'do tab stage', 'wait 300')
finally:
    lr.stop()

# --- an empty band
import xml.etree.ElementTree as ET
lr.fresh_band()
tree = ET.parse(lr.DATA + '/session.xml'); root = tree.getroot()
for m in root.findall('Member'): root.remove(m)
tree.write(lr.DATA + '/session.xml', encoding='UTF-8', xml_declaration=True)
start_copy(wait_for_band=False)
try:
    run('do tab stage', 'wait 600', 'shot %s/empty.png' % OUT)
    d = dump()
    check('an empty band shows the empty card, no markers and no Player settings', d['empty'] and d['emptyCard'] and not d['markers'] and not d['inspectorShown'])
finally:
    lr.stop()

for _ in range(20):
    out = subprocess.run(['ps', '-axo', 'pid,command'], capture_output=True, text=True).stdout
    left = [l for l in out.splitlines() if l.strip().split(' ', 1)[-1].startswith(lr.APP)]   # (the copy's own command line, not a shell that names it)
    if not left: break
    time.sleep(0.5)
check('no test copy is left running %r' % left, not left)
print('failures:', len(failures))
sys.exit(1 if failures else 0)

# The browser (step V8 of docs/stage4-plan.md; Design/05-studio.md section 10), key B, the Studio's right side panel.
#   Effects     a search field; "Common" first (Reverb, Delay, EQ, Compressor: macOS's own, each with one plain line),
#               then the installed effect plugins grouped by maker, "Built into macOS" first; AU or VST3 in the hover
#               help, not on the row; Return (or a double-click) adds the chosen one to the selected track; a drag carries
#               "effect:<identifier>" and lands on a track's header or lane.
#   Song files  the recordings of the song's folder (Arrange::songFiles) by take; a drag carries "songfile:<name>" and
#               places the recording on a lane.
# The song's folder is read only when the browser opens (or its tab is chosen), after a take ends and for another song:
# never on a timer. A drag hides the effects panel's plugin view first (docs/architecture.md section 6) and shows it again
# after.
#
# One silent test copy with the made-up band of Tests/fixtures/stage_old_session.xml (nothing of the real band's session
# is read). A take of a quiet sine from a made-up source is recorded (the copy's output is muted). Pictures go to the
# folder given (default Design/build/stage4/browser) to be looked at.
#   python3 Tests/studio_browser.py [picture folder]
import json, os, shutil, sys, time
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import lr

SHOTS = sys.argv[1] if len(sys.argv) > 1 else lr.REPO + '/Design/build/stage4/browser'
DRIVE = lr.WORK + '/drive-browser'
os.makedirs(SHOTS, exist_ok=True)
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
    run('dump ' + f); return json.load(open(f))
def state(): return lr.get('/state')['studio']
def track(name): return next(t for t in state()['tracks'] if t['name'] == name)
def shot(name): run('wait 300', 'shot %s/%s.png' % (SHOTS, name))
def browser(): return dump()['frame']['browserShell']
def items(b): return [(i, r) for i, r in enumerate(b['rows']) if not r['header']]
def click_at(x, y, mods=''): run('mouse view down %d %d %s' % (x, y, mods), 'mouse view up %d %d %s' % (x, y, mods), 'wait 300')
def mid(rect): return rect[0] + rect[2] // 2, rect[1] + rect[3] // 2
def lane_point(name, x_from_left=200):
    f = dump()['frame']; row = next(r for r in f['lanesInfo']['rows'] if r['name'] == name)
    return f['lanes']['x'] + x_from_left, f['lanes']['y'] + row['y'] + row['height'] // 2
def header_point(name):
    f = dump()['frame']; row = next(r for r in f['lanesInfo']['rows'] if r['name'] == name)
    return f['headers']['x'] + 60, f['lanes']['y'] + row['y'] + row['height'] // 2

lr.fixture_band(lr.REPO + '/Tests/fixtures/stage_old_session.xml', apple_effects=True)
shutil.rmtree(DRIVE, ignore_errors=True); os.makedirs(DRIVE)
os.environ['LIVEROOM_STUDIO_TEST'] = DRIVE
viewFile = os.path.join(lr.DATA, 'studio-view.xml')
if os.path.exists(viewFile): os.remove(viewFile)
lr.start(wait_for_kit=False, args=('--size', '1440', '900'))
try:
    time.sleep(2)
    band = {m['name']: m['id'] for m in lr.get('/state')['members']}
    YASH = band['Yash']
    lr.studio('new', name='Browser %d' % (time.time() % 100000), wait=1.0)
    lr.studio('addTrack', name='Guitar', kind='audio', source='wet', member=YASH, wait=0.3)
    lr.studio('addTrack', name='Keys', kind='midi', source='', member=band['Mason'], wait=0.3)
    run('do tab studio', 'size 1440 900', 'wait 800')

    print('== the Effects tab')
    check('the browser is closed at first', not dump()['frame'].get('browser'))
    run('key b', 'wait 500')
    b = browser()
    check('B opens it, on the Effects tab', b['visible'] and b['tab'] == 'effects', (b['visible'], b['tab']))
    check('opening it on the Effects tab reads no song folder', b['fileReads'] == 0, b['fileReads'])
    rows = items(b); headers = [r['text'] for r in b['rows'] if r['header']]
    print('   (%d effects; groups %s)' % (len(rows), headers))
    check('there are effects to choose', len(rows) > 0, b['rows'][:3])
    common = [r for _, r in rows if r['sub']]
    if 'Built into macOS' in headers:
        check('"Common" is the first group, "Built into macOS" next', headers[:2] == ['Common', 'Built into macOS'], headers)
        check('...Common: Reverb, Delay, EQ, Compressor (those macOS has), each with one plain line',
              [r['text'] for r in common] == [n for n in ('Reverb', 'Delay', 'EQ', 'Compressor') if n in [r['text'] for r in common]] and len(common) >= 3
              and all(len(r['sub']) > 10 for r in common), [(r['text'], r['sub']) for r in common])
    check('no row says AU or VST3; the hover help does', all(r['side'] == '' for _, r in rows)
          and all(('Audio Unit (AU)' in r['format'] or 'VST3' in r['format']) for _, r in rows), {(r['side'], r['format']) for _, r in rows[:4]})
    check('every row\'s drag is "effect:<identifier>"', all(r['drag'].startswith('effect:') and len(r['drag']) > 8 for _, r in rows))
    shot('01-effects-1440')

    run('do browser search delay', 'wait 300'); b = browser(); found = items(b)
    check('a search keeps only the matching effects', len(found) >= 1 and len(found) < len(rows)
          and all('delay' in (r['text'] + r['drag']).lower() for _, r in found), [r['text'] for _, r in found])
    run('do browser search zzzzqq', 'wait 300'); b = browser()
    check('...and says so when nothing matches', items(b) == [] and b['rows'] and 'zzzzqq' in b['rows'][0]['text'], b['rows'])
    run('do browser search delay', 'wait 300')

    print('== Return adds to the selected track')
    x, y = header_point('Guitar'); click_at(x, y)
    before = len(track('Guitar')['effects'])
    b = browser(); i, r = items(b)[0]
    click_at(*mid(r['rect']))
    check('a click chooses a row', browser()['selected'] == i, browser()['selected'])
    run('do browser return', 'wait 600')
    after = track('Guitar')['effects']
    check('Return adds it at the end of the selected track\'s effects', len(after) == before + 1, after)
    check('...and the help line names it: "Added %s to Guitar"' % r['text'], dump().get('status') == 'Added %s to Guitar' % r['text'], dump().get('status'))
    lr.studio('undo', wait=0.5)
    check('...one undo step takes it away', len(track('Guitar')['effects']) == before, track('Guitar')['effects'])

    print('== a drag onto a header and onto a lane')
    run('do browser select %d' % i, 'wait 200')
    x, y = header_point('Guitar'); run('do browser drop %d %d' % (x, y), 'wait 600')
    taker = dump()['keyTaker']
    check('dropped on Guitar\'s header, it is added', len(track('Guitar')['effects']) == before + 1, track('Guitar')['effects'])
    check('...the plugin view was hidden while the drag was on screen', taker == 'taken, plugin view hidden', taker)
    f = DRIVE + '/fx.json'; run('do effects dump ' + f); fx = json.load(open(f))
    check('...and shown again after (no drag cover left)', not fx['dragging'], fx)
    x, y = lane_point('Guitar'); run('do browser drop %d %d' % (x, y), 'wait 600')
    check('dropped on Guitar\'s lane, another is added', len(track('Guitar')['effects']) == before + 2, track('Guitar')['effects'])
    x, y = header_point('Keys'); run('do browser drop %d %d' % (x, y), 'wait 400')
    taker = dump()['keyTaker']
    check('a MIDI track\'s header refuses an effect', taker.startswith('refused') and not track('Keys')['effects'], (taker, track('Keys')['effects']))

    print('== the Song files tab')
    run('do browser tab files', 'wait 400'); b = browser()
    check('choosing Song files reads the song\'s folder once', b['fileReads'] == 1, b['fileReads'])
    check('...an empty song says nothing is recorded yet', [r['text'] for r in b['rows']] == ['Nothing recorded in this song yet'], b['rows'])
    run('wait 1500'); check('...and it is not read again on a timer', browser()['fileReads'] == 1, browser()['fileReads'])

    lr.cmd(a='input', id=YASH, ch=0, wait=0.2)
    lr.studio('signal', member=YASH, mode='sine', level=0.05, frequency=330, period=1, delay=0, wait=0.2)
    lr.studio('countIn', bars=0, wait=0.2)
    lr.studio('arm', member=YASH, on=True, wait=0.3)
    lr.studio('recordTake', wait=2.5)
    check('a take is being recorded', state().get('recording'), state().get('message'))
    check('...the folder is not read during it', browser()['fileReads'] == 1, browser()['fileReads'])
    lr.studio('stop', wait=1.5)
    lr.studio('arm', member=YASH, on=False, wait=0.3)
    b = browser(); files = items(b)
    print('   (rows: %s)' % [(r['text'], r['sub'], r['side']) for r in b['rows']])
    check('after the take it is read once more', b['fileReads'] == 2, b['fileReads'])
    check('...and lists the new recording under its take, with its length', len(files) >= 1 and b['rows'][0]['header']
          and all(r['drag'].startswith('songfile:') and ':' in r['side'] for _, r in files), b['rows'])
    run('wait 1500'); check('...and is not read again after that', browser()['fileReads'] == 2, browser()['fileReads'])
    shot('02-files-1440')

    print('== a song file dropped onto a lane')
    clips = len(track('Guitar')['clips'])
    run('do browser select %d' % files[0][0], 'wait 200')
    x, y = lane_point('Guitar', 600); run('do browser drop %d %d' % (x, y), 'wait 600')
    check('the recording is placed on the lane', len(track('Guitar')['clips']) == clips + 1, track('Guitar')['clips'])
    lr.studio('undo', wait=0.5)
    check('...as one undo step', len(track('Guitar')['clips']) == clips, track('Guitar')['clips'])

    print('== closed and opened again')
    run('key b', 'wait 300', 'key b', 'wait 500')
    check('opening it again reads the folder again', browser()['fileReads'] == 3, browser()['fileReads'])

    print('== 1240 x 660')
    run('size 1240 660', 'wait 800')
    b = browser(); f = dump()['frame']
    check('1240: the browser still shows', b['visible'] and f.get('browser'), f.get('browser'))
    bx = f['browser']
    check('...its rows lie inside it', all(r['rect'][0] >= bx['x'] - 1 and r['rect'][0] + r['rect'][2] <= bx['x'] + bx['w'] + 1 for r in b['rows']), (bx, b['rows'][:2]))
    shot('03-files-1240')
    run('do browser tab effects', 'wait 400')
    shot('04-effects-1240')
finally:
    lr.stop()

print('%d failed' % len(fails))

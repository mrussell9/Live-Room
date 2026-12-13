# The Studio's ruler block (step V4 of docs/stage4-plan.md; Design/05-studio.md section 3): three rows, each with one
# job. Bars (20 px): numbers, a click moves the playhead, a drag draws the loop, its ends resize it, its middle moves it,
# a double-click turns it on and off. Time (14 px): minutes and seconds, a plain drag draws the punch range, its ends
# resize it, a double-click turns punch on and off. Markers (16 px): a double-click in empty space adds one and asks its
# name, a click on a flag takes the playhead there, a drag moves it (one undo step), a double-click renames it.
#
# One silent test copy with the made-up band of Tests/fixtures/stage_old_session.xml (nothing of the real band's
# session is read). Nothing is recorded and nothing plays. Pictures go to the folder given (default
# Design/build/stage4/ruler) to be looked at.
#   python3 Tests/studio_ruler.py [picture folder]
import json, os, shutil, sys, time
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import lr

SHOTS = sys.argv[1] if len(sys.argv) > 1 else lr.REPO + '/Design/build/stage4/ruler'
DRIVE = lr.WORK + '/drive-ruler'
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
def ruler(): return dump()['frame']['rulerBlock']
def state(): return lr.get('/state')['studio']
def mid(r): return r['y'] + r['h'] // 2
def shot(name): run('wait 300', 'shot %s/%s.png' % (SHOTS, name))
def click(x, y, mods=''): run('mouse ruler down %d %d %s' % (x, y, mods), 'mouse ruler up %d %d %s' % (x, y, mods), 'wait 250')
def double(x, y): run('mouse ruler double %d %d' % (x, y), 'wait 400')
def drag(x1, y, x2, mods=''):
    run('mouse ruler down %d %d %s' % (x1, y, mods), 'mouse ruler drag %d %d %s' % ((x1 + x2) // 2, y, mods),
        'mouse ruler drag %d %d %s' % (x2, y, mods), 'mouse ruler up %d %d %s' % (x2, y, mods), 'wait 300')

lr.fixture_band(lr.REPO + '/Tests/fixtures/stage_old_session.xml')
shutil.rmtree(DRIVE, ignore_errors=True); os.makedirs(DRIVE)
os.environ['LIVEROOM_STUDIO_TEST'] = DRIVE
viewFile = os.path.join(lr.DATA, 'studio-view.xml')
if os.path.exists(viewFile): os.remove(viewFile)
lr.start(wait_for_kit=False, args=('--size', '1440', '900'))
try:
    time.sleep(2)
    band = {m['name']: m['id'] for m in lr.get('/state')['members']}
    lr.studio('new', name='Ruler %d' % (time.time() % 100000), wait=1.0)
    run('do tab studio', 'size 1440 900', 'wait 800')
    lr.studio('addTrack', name='Electric solo', kind='audio', source='wet', member=band['Yash'], wait=0.3)
    run('do grid bar', 'wait 300')
    spb = int(lr.SR * 60 / 120)          # a beat at 120 bpm
    bar = 4 * spb

    print('== the block at 1440')
    r = ruler(); f = dump()['frame']
    check('three rows: bars 20, time 14, markers 16; the block 50 high', (r['bars']['h'], r['time']['h'], r['markers']['h'], r['height']) == (20, 14, 16, 50),
          (r['bars'], r['time'], r['markers'], r['height']))
    check('...one under the other', r['time']['y'] == 20 and r['markers']['y'] == 34)
    texts = [t['text'] for t in r['texts']]
    check('bar numbers in the bars row', '1' in texts and '2' in texts and all(t['rect']['y'] < 20 for t in r['texts'] if t['text'] in ('1', '2')), texts[:20])
    check('minutes and seconds in the time row', any(':' in t['text'] and 20 <= t['rect']['y'] < 34 for t in r['texts']), texts[:30])
    print('   (corner: %s, count area: %s)' % (f.get('corner'), f.get('count')))
    # where bars 2 and 4 start, from the bar numbers drawn (4 px after the line)
    xs = {t['text']: t['rect']['x'] - 4 for t in r['texts'] if t['rect']['y'] < 20}
    X2, X3, X4, X5 = xs['2'], xs['3'], xs['4'], xs['5']

    print('== the bars row')
    click(X3 + 2, mid(r['bars']))
    check('a click moves the playhead (bar 3, snapped)', state()['position'] == 2 * bar, state()['position'])
    drag(X2, mid(r['bars']), X4)
    s = state()
    check('a drag in empty bars draws the loop, on (bars 2 to 4)', s['loopOn'] and (s['loopStart'], s['loopEnd']) == (bar, 3 * bar), (s['loopOn'], s['loopStart'], s['loopEnd']))
    check('...the playhead did not move', s['position'] == 2 * bar, s['position'])
    drag(X4, 3, X5)
    s = state(); check('the loop\'s end dragged: bars 2 to 5', (s['loopStart'], s['loopEnd']) == (bar, 4 * bar), (s['loopStart'], s['loopEnd']))
    drag((X2 + X5) // 2, 3, (X2 + X5) // 2 + (X3 - X2))
    s = state(); check('the loop\'s middle dragged a bar on: bars 3 to 6', (s['loopStart'], s['loopEnd']) == (2 * bar, 5 * bar), (s['loopStart'], s['loopEnd']))
    r = ruler(); double((r['loop']['x1'] + r['loop']['x2']) // 2, 3)
    check('a double-click on the loop turns it off', not state()['loopOn'])
    check('...the ruler draws it off', not ruler()['loop']['on'])
    shot('01-loop-off-1440')
    r = ruler(); double((r['loop']['x1'] + r['loop']['x2']) // 2, 3)
    check('...and on again', state()['loopOn'])

    print('== the time row')
    r = ruler()
    drag(X2, mid(r['time']), X3)
    s = state()
    check('a plain drag in the time row draws the punch range, on', s['punchOn'] and (s['punchStart'], s['punchEnd']) == (bar, 2 * bar), (s['punchOn'], s['punchStart'], s['punchEnd']))
    check('...the loop did not change', (s['loopStart'], s['loopEnd']) == (2 * bar, 5 * bar))
    drag(X3, mid(r['time']), X4)
    s = state(); check('the punch range\'s end dragged: bars 2 to 4', (s['punchStart'], s['punchEnd']) == (bar, 3 * bar), (s['punchStart'], s['punchEnd']))
    double(X5 + 20, mid(r['time']))
    check('a double-click in the time row turns punch off', not state()['punchOn'])
    check('...drawn dim', not ruler()['punch']['on'])
    double(X5 + 20, mid(r['time']))
    check('...and on again', state()['punchOn'])
    drag(X4 + 10, mid(r['bars']), X5 + 10, 'alt')
    s = state(); check('Alt-drag in the bars row still draws the punch range', (s['punchStart'], s['punchEnd']) == (3 * bar, 4 * bar), (s['punchStart'], s['punchEnd']))
    shot('02-loop-punch-1440')

    print('== the markers row')
    r = ruler()
    double(X2 + 2, mid(r['markers']))
    run('type Verse', 'editkey return', 'wait 400')
    flags = ruler()['flags']
    check('a double-click in empty markers asks a name: "Verse" at bar 2', [(m['name'], m['t']) for m in flags] == [('Verse', bar)], flags)
    double(X4 + 2, mid(r['markers'])); run('type Chorus', 'editkey return', 'wait 400')
    flags = ruler()['flags']
    check('...a second, "Chorus" at bar 4', [m['name'] for m in flags] == ['Verse', 'Chorus'], flags)
    lr.studio('stop', wait=0.2)
    click(flags[1]['x'] - ruler()['bars']['x'] + 2, mid(r['markers']))
    check('a click on a flag takes the playhead there', state()['position'] == 3 * bar, state()['position'])
    fx = flags[1]['x'] + 2
    drag(fx, mid(r['markers']), fx + (X5 - X4))
    flags = ruler()['flags']
    check('the flag dragged a bar on: Chorus at bar 5', [(m['name'], m['t']) for m in flags] == [('Verse', bar), ('Chorus', 4 * bar)], flags)
    lr.studio('undo', wait=0.4)
    check('...one undo puts it back at bar 4', [m['t'] for m in ruler()['flags']] == [bar, 3 * bar], ruler()['flags'])
    double(ruler()['flags'][0]['x'] + 2, mid(r['markers'])); run('type Intro', 'editkey return', 'wait 400')
    check('a double-click on a flag renames it', [m['name'] for m in ruler()['flags']] == ['Intro', 'Chorus'], ruler()['flags'])
    names = [t for t in ruler()['texts'] if 34 <= t['rect']['y']]
    check('the names are drawn in the markers row', sorted(t['text'] for t in names) == ['Chorus', 'Intro'], names)
    shot('03-markers-1440')

    print('== while recording nothing changes but the playhead')
    lr.cmd(a='input', id=band['Yash'], ch=0, wait=0.2)
    lr.studio('signal', member=band['Yash'], mode='silence', wait=0.2)
    lr.studio('countIn', bars=0, wait=0.2)
    before = (state()['loopStart'], state()['loopEnd'])
    lr.studio('recordBand', wait=0.8)
    if state().get('recording'):
        r = ruler(); drag(X2, mid(r['bars']), X3)
        check('a drag in the bars row during a take leaves the loop', (state()['loopStart'], state()['loopEnd']) == before, (state()['loopStart'], state()['loopEnd']))
        lr.studio('stop', wait=1.5)
    else:
        check('a band take started', False, state().get('message'))

    print('== 1240 x 660')
    run('size 1240 660', 'wait 800')
    r = ruler()
    check('1240: the block still 50 high in three rows', r['height'] == 50 and r['markers']['h'] == 16, r)
    shot('04-ruler-1240')
finally:
    lr.stop()

print('%d failed' % len(fails))
for f in fails: print('   ', f)
sys.exit(1 if fails else 0)

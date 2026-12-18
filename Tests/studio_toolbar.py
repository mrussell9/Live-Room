# The Studio's toolbar (step V2 of docs/stage4-plan.md; Design/05-studio.md section 2; Revision S1: two rows, the
# transport in the 52 px top bar and the song tabs and tools in a 44 px row under it, neither wrapping);
# Go to start, Stop, Play, Record take with what it will record and the "n left out" sign, the counters (typed), tempo,
# signature, Loop, Punch, Click, Count-in, Pointer and Split, Snap, Grid, Follow, zoom, the three panel buttons, Export
# and the overflow menu; what gives way at 1240 x 660 (the song tabs become one menu, "bpm" goes, zoom goes into the
# overflow, Record take says only its target, and the time counter stays); the count-in named whole ("No count-in").
#
# One silent test copy with the made-up band of Tests/fixtures/stage_old_session.xml (nothing of the real band's
# session is read: lr.fixture_band). A made-up tone stands in for Yash's and John's inputs for one band take started
# from the toolbar's own button. Pictures go to the folder given (default Design/build/stage4/toolbar) to be looked at.
#   python3 Tests/studio_toolbar.py [picture folder]
import json, os, shutil, sys, time
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import lr

SHOTS = sys.argv[1] if len(sys.argv) > 1 else lr.REPO + '/Design/build/stage4/toolbar'
DRIVE = lr.WORK + '/drive-toolbar'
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
def frame(): return dump()['frame']
def bar(): return frame()['toolbar']
def control(b, name): return next(c for c in b['controls'] if c['name'] == name)
def right(r): return r['x'] + r['w']
def bottom(r): return r['y'] + r['h']
def studio(): return lr.get('/state')['studio']
def tracks(): return studio()['tracks']
def click(name, wait=400):
    r = control(bar(), name)['rect']; x, y = r['x'] + r['w'] // 2, r['y'] + r['h'] // 2
    run('mouse view down %d %d' % (x, y), 'mouse view up %d %d' % (x, y), 'wait %d' % wait)
def shot(name): run('wait 300', 'shot %s/%s.png' % (SHOTS, name))

TOP, TOOL = 52, 44   # (Revision S1: the top bar, the toolbar row under it)
TOP_ROW = ('Go to start', 'Stop', 'Play', 'Record take', 'Left out')

def row_fits(label):
    f = frame(); b = f['toolbar']; size = f['size']
    shown = [c for c in b['controls'] if c['visible']]
    top = [c for c in shown if c['name'] in TOP_ROW]; tools = [c for c in shown if c['name'] not in TOP_ROW]
    check('%s: the transport stands inside the top bar' % label, all(0 <= c['rect']['y'] and bottom(c['rect']) <= TOP for c in top),
          [(c['name'], c['rect']) for c in top if not (0 <= c['rect']['y'] and bottom(c['rect']) <= TOP)])
    check('%s: every tool stands inside the row under it' % label, all(TOP <= c['rect']['y'] and bottom(c['rect']) <= TOP + TOOL for c in tools),
          [(c['name'], c['rect']) for c in tools if not (TOP <= c['rect']['y'] and bottom(c['rect']) <= TOP + TOOL)])
    check('%s: ...inside the window, the tools right of the song tabs' % label,
          all(right(c['rect']) <= size['w'] for c in shown) and all(c['rect']['x'] >= right(f['songs']) for c in tools), [(c['name'], c['rect']) for c in shown if right(c['rect']) > size['w']])
    for row, extra in ((top, [(b['counterRect']['x'], right(b['counterRect']), 'counters')]), (tools, [])):
        boxes = sorted([(c['rect']['x'], right(c['rect']), c['name']) for c in row] + extra)
        overlaps = [(p[2], q[2]) for p, q in zip(boxes, boxes[1:]) if q[0] < p[1]]
        check('%s: no two controls overlap in a row' % label, not overlaps, overlaps)
    c = b['counterRect']; check('%s: the counters are 34 high, inside the top bar' % label, c['h'] == 34 and c['y'] >= 0 and bottom(c) <= TOP, c)
    for name in ('Go to start', 'Stop', 'Play', 'Record take'):
        r = control(b, name)['rect']; check('%s: %s is 34 high' % (label, name), r['h'] == 34, r)
    s = f['songs']
    check('%s: the song tabs stand in the row under the top bar, their last control not cut' % label,
          s['y'] >= TOP and bottom(s) <= TOP + TOOL and (dump()['songs']['compact'] or dump()['songs']['otherRight'] <= s['w']), (s, dump()['songs']))
    return f

lr.fixture_band(lr.REPO + '/Tests/fixtures/stage_old_session.xml')
shutil.rmtree(DRIVE, ignore_errors=True); os.makedirs(DRIVE)
os.environ['LIVEROOM_STUDIO_TEST'] = DRIVE
viewFile = os.path.join(lr.DATA, 'studio-view.xml')
if os.path.exists(viewFile): os.remove(viewFile)
lr.start(wait_for_kit=False, args=('--size', '1440', '900'))
try:
    time.sleep(2)
    band = {m['name']: m['id'] for m in lr.get('/state')['members']}
    YASH, JOHN = band['Yash'], band['John']
    lr.studio('new', name='Toolbar %d' % (time.time() % 100000), wait=1.0)
    first = studio()['project']
    lr.studio('newSong', name='Harbour lights', wait=1.0)
    lr.studio('switchSong', name=first, wait=1.0)
    print('   (song tabs: %s)' % studio().get('songs'))
    run('do tab studio', 'size 1440 900', 'wait 800')
    for name, who in (('Electric solo', YASH), ('Vocals double', JOHN)): lr.studio('addTrack', name=name, kind='audio', source='wet', member=who, wait=0.3)
    run('do fit', 'wait 300')

    print('== 1440 x 900')
    f = row_fits('1440')
    b = f['toolbar']
    names = [c['name'] for c in b['controls'] if c['visible']]
    order = ['Go to start', 'Stop', 'Play', 'Record take', 'Loop', 'Punch in/out', 'Click', 'Count-in', 'Smart pointer', 'Split tool', 'Snap', 'Grid', 'Follow',
             'Inspector', 'Lower zone', 'Browser', 'Export']
    check('every control of section 2 is there, in its order', [n for n in names if n in order] == order, names)
    check('the counters stand right of Record take in the top bar', right(control(b, 'Record take')['rect']) <= b['counterRect']['x'] and b['counterRect']['y'] < TOP)
    check('both counters, the tempo and the signature show', b['counter']['timeShown'] and b['counter']['tempo'] == '120.0' and b['counter']['signature'] == '4/4', b['counter'])
    rec = control(b, 'Record take')
    check('nothing armed: "Record take · Band"', rec['label'] == 'Record take · Band', rec['label'])
    check('...its help: records everyone in the band', rec['helpName'] == 'Record take · Band' and rec['help'].startswith('Records everyone in the band'), (rec['helpName'], rec['help']))
    out = control(b, 'Left out')
    check('no one has an input: the left-out sign shows how many', out['visible'] and out['label'].endswith(' not recorded') and 'will not be recorded' in out['help'], (out['label'], out['help']))
    check('...it stands in the top bar, right of the counters', out['rect']['x'] >= right(b['counterRect']) and out['rect']['y'] < TOP, (b['counterRect'], out['rect']))
    zoom_shown = b['zoomShown']
    print('   (zoom shown at 1440 with the panels closed: %s)' % zoom_shown)
    shot('01-toolbar-1440')

    print('== the panel buttons')
    click('Inspector'); f = frame(); b = f['toolbar']
    check('the inspector button opens the inspector and is lit', f['inspector'] is not None and control(b, 'Inspector')['on'], f['inspector'])
    click('Lower zone'); f = frame(); b = f['toolbar']
    check('the lower zone button opens the zone (its last tab) and is lit', f['zone']['tab'] != 'closed' and control(b, 'Lower zone')['on'], f['zone']['tab'])
    click('Lower zone'); check('...pressed again, closes it', frame()['zone']['tab'] == 'closed' and not control(bar(), 'Lower zone')['on'])
    click('Browser'); f = frame(); b = f['toolbar']
    check('the browser button opens the browser beside the inspector at 1440', f['browser'] is not None and f['inspector'] is not None and control(b, 'Browser')['on'])
    row_fits('1440 with both panels')
    shot('02-panels-1440')
    click('Browser'); click('Inspector')
    check('...each closes its panel again', frame()['inspector'] is None and frame()['browser'] is None)

    print('== the tools and switches')
    click('Split tool'); check('Split: the split tool, lit; the pointer not', dump()['splitTool'] and control(bar(), 'Split tool')['on'] and not control(bar(), 'Smart pointer')['on'])
    click('Smart pointer'); check('Pointer: back to the smart pointer', not dump()['splitTool'] and control(bar(), 'Smart pointer')['on'])
    snap = dump()['snap']; click('Snap'); check('Snap switches snap', dump()['snap'] != snap); click('Snap')
    run('do grid auto', 'wait 300'); g = control(bar(), 'Grid')
    check('Grid Auto: the button reads "Auto \u00b7 " and the grid in force', g['label'].startswith('Auto \u00b7 ') and len(g['label']) > 7, g['label'])
    row_fits('1440 with Grid Auto')
    run('do grid beat', 'wait 300'); check('...back to a beat, by its note name', control(bar(), 'Grid')['label'] == '1/4 note', control(bar(), 'Grid')['label'])

    print('== typing a position')
    c = bar()['counter']['barCell']; x, y = c['x'] + c['w'] // 2, c['y'] + c['h'] // 2
    run('mouse view double %d %d' % (x, y), 'wait 200', 'type 5.3', 'editkey return', 'wait 400')
    spb = lr.SR * 60 // 120
    check('the bars counter double-clicked, "5.3" typed: the playhead at bar 5 beat 3', studio()['position'] == (4 * 4 + 2) * spb, studio()['position'])
    check('...and the counter reads 5.3', bar()['counter']['bars'] == '5.3', bar()['counter'])
    c = bar()['counter']['timeCell']; x, y = c['x'] + c['w'] // 2, c['y'] + c['h'] // 2
    run('mouse view double %d %d' % (x, y), 'wait 200', 'type 0:03.5', 'editkey return', 'wait 400')
    check('the time counter, "0:03.5" typed: the playhead at 3.5 s', studio()['position'] == int(3.5 * lr.SR), studio()['position'])
    run('mouse view double %d %d' % (x, y), 'wait 200', 'type nonsense', 'editkey return', 'wait 300')
    check('...text that is no time leaves it where it was', studio()['position'] == int(3.5 * lr.SR), studio()['position'])
    click('Go to start'); check('Go to start: the playhead at 0', studio()['position'] == 0, studio()['position'])

    print('== Record take names its target')
    solo = next(t for t in tracks() if t['name'] == 'Electric solo')
    lr.studio('set', track=solo['id'], name='armed', value=True, wait=0.6)
    run('wait 600'); rec = control(bar(), 'Record take')
    check('one track armed: "Record take · 1 track"', rec['label'] == 'Record take · 1 track', rec['label'])
    check('...its help names it: records only Electric solo', 'Records only Electric solo' in rec['help'], rec['help'])
    vd = next(t for t in tracks() if t['name'] == 'Vocals double')
    lr.studio('set', track=vd['id'], name='armed', value=True, wait=0.6)
    run('wait 600'); rec = control(bar(), 'Record take')
    check('two armed: "Record take · 2 tracks", naming both', rec['label'] == 'Record take · 2 tracks' and 'Electric solo and Vocals double' in rec['help'], (rec['label'], rec['help']))
    row_fits('1440, two tracks armed')
    for t in (solo, vd): lr.studio('set', track=t['id'], name='armed', value=False, wait=0.3)
    run('wait 600'); check('...disarmed: "Band" again', control(bar(), 'Record take')['label'] == 'Record take · Band')

    print('== a band take from the toolbar')
    lr.studio('countIn', bars=0)
    run('wait 600'); check('the count-in button says "No count-in", whole', control(bar(), 'Count-in')['label'] == 'No count-in', control(bar(), 'Count-in'))
    for who in (YASH, JOHN):
        lr.cmd(a='input', id=who, ch=0, wait=0.2)
        lr.studio('signal', member=who, mode='sine', level=0.05, frequency=440, period=1, delay=0, wait=0.2)
    run('wait 600'); out = control(bar(), 'Left out')
    check('Yash and John given an input: fewer left out', out['label'] != control(b, 'Left out')['label'], (out['label'], control(b, 'Left out')['label']))
    before = len(studio()['bandTakes'])
    click('Record take', wait=1500)
    s = studio(); b = bar()
    check('Record take pressed with nothing armed: a band take is recording', s.get('recording') and dump()['recordingBand'], s.get('message'))
    check('...Record take is lit, the left-out sign leaves the toolbar', control(b, 'Record take')['on'] and not control(b, 'Left out')['visible'])
    check('...Export, Count-in and the tools are locked', not control(b, 'Export')['enabled'] and not control(b, 'Count-in')['enabled'] and not control(b, 'Split tool')['enabled'])
    shot('03-recording-1440')
    click('Stop', wait=1200)
    s = studio()
    check('Stop: one band take more, the playhead back at the start', len(s['bandTakes']) == before + 1 and s['position'] == 0, (len(s['bandTakes']), s['position']))
    check('...Export is back', control(bar(), 'Export')['enabled'])

    print('== 1240 x 660')
    run('size 1240 660', 'wait 800')
    f = row_fits('1240'); b = f['toolbar']; songs = dump()['songs']
    check('the song tabs show whole, or as one song menu where they have no room', not songs['compact'] or (not songs['addShown'] and not songs['otherShown']), songs)
    check('...the time counter gives way first (as the mock-up at 1240), then "bpm"; the bars count stays', b['counter']['bars'] and (not b['counter']['timeShown'] or b['counter']['unitShown']), b['counter'])
    check('...zoom shows, or is in the overflow menu, which then shows', b['zoomShown'] or control(b, 'More')['visible'])
    check('...Record take says "Record take" for the band where it is short of room', control(b, 'Record take')['label'] in ('Record take', 'Record take · Band'), control(b, 'Record take')['label'])
    print('   (Record take at 1240: %r)' % control(b, 'Record take')['label'])
    if not b['counter']['timeShown']:   # (only where the time counter has given way)
        c = b['counter']['barCell']; x, y = c['x'] + c['w'] // 2, c['y'] + c['h'] // 2
        bars_text = b['counter']['bars']
        run('mouse view down %d %d' % (x, y), 'mouse view up %d %d' % (x, y), 'wait 300')
        check('...a click on the bars counter shows the time in its place', ':' in bar()['counter']['bars'] and ':' not in bars_text, (bars_text, bar()['counter']['bars']))
        run('mouse view down %d %d' % (x, y), 'mouse view up %d %d' % (x, y), 'wait 300')
        check('...another, the bars again', ':' not in bar()['counter']['bars'], bar()['counter']['bars'])
    shot('04-toolbar-1240')
    click('Inspector'); f = row_fits('1240 with the inspector')
    shot('05-inspector-1240')
    click('Browser'); f = frame()
    check('...the browser button at 1240: the browser, and the inspector gives way', f['browser'] is not None and f['inspector'] is None and control(f['toolbar'], 'Browser')['on'] and not control(f['toolbar'], 'Inspector')['on'])
    click('Browser')
finally:
    lr.stop()
print('%d failed' % len(fails)); sys.exit(1 if fails else 0)

# The Studio's lanes and clips (step V5 of docs/stage4-plan.md; Design/05-studio.md sections 5, 6 and 12): a clip's
# name strip and handles at medium height, none at small; a click in the upper half of an empty lane moves the playhead
# while a drag in the lower half selects; take lanes (Option-click hears one take alone until the next click, a double-
# click uses the whole take, the comp's pieces say which take they are); "Not being recorded: ..." on a left-out row
# during a band take and "Not in Take n" after it; the red wash on the rows being recorded; the Song master's lane
# pinned at the foot, a click there choosing the master.
#
# One silent test copy with the made-up band of Tests/fixtures/stage_old_session.xml (nothing of the real band's
# session is read). Made-up tones stand in for Yash's and John's inputs. Pictures go to the folder given (default
# Design/build/stage4/lanes) to be looked at.
#   python3 Tests/studio_lanes.py [picture folder]
import json, os, shutil, sys, time
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import lr

SHOTS = sys.argv[1] if len(sys.argv) > 1 else lr.REPO + '/Design/build/stage4/lanes'
DRIVE = lr.WORK + '/drive-lanes'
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
def lanes(): return dump()['frame']['lanesInfo']
def row(name): return next((r for r in lanes()['rows'] if r['name'] == name), None)
def state(): return lr.get('/state')['studio']
def track(name): return next(t for t in state()['tracks'] if t['name'] == name)
def shot(name): run('wait 300', 'shot %s/%s.png' % (SHOTS, name))
def click(x, y, mods=''): run('mouse lanes down %d %d %s' % (x, y, mods), 'mouse lanes up %d %d %s' % (x, y, mods), 'wait 300')
def take(seconds):
    lr.studio('recordTake', wait=0.4); time.sleep(seconds); lr.studio('stop', wait=1.5)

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
    lr.studio('new', name='Lanes %d' % (time.time() % 100000), wait=1.0)
    run('do tab studio', 'size 1440 900', 'wait 800', 'do grid bar')
    for who in (YASH, JOHN):
        lr.cmd(a='input', id=who, ch=0, wait=0.2)
        lr.studio('signal', member=who, mode='sine', level=0.05, frequency=330, period=1, delay=0, wait=0.2)
    lr.studio('countIn', bars=0, wait=0.2)

    print('== a band take, then a take without John')
    take(2.0)
    check('Take 1 recorded', len(state()['bandTakes']) == 1, state().get('message'))
    # open the band's folder by its triangle, so its tracks are rows
    f = dump()['frame']; h = next(x for x in f['headerList']['headers'] if x['kind'] == '')
    r = h['open']['rect']; x, y = f['headers']['x'] + r['x'] + r['w'] // 2, f['headers']['y'] + r['y'] + r['h'] // 2
    run('mouse view down %d %d' % (x, y), 'mouse view up %d %d' % (x, y), 'wait 400')
    check('the band\'s folder opened', len(lanes()['rows']) > 1, [r2['name'] for r2 in lanes()['rows']])
    lr.cmd(a='input', id=JOHN, ch=-1, wait=0.3)
    lr.studio('recordTake', wait=0.6); time.sleep(1.0)
    l = lanes()
    john = [r for r in l['rows'] if r['words'].startswith('Not being recorded')]
    print('   (rows while recording: %s)' % [(r['name'], r['words'], r['recordingWash']) for r in l['rows']])
    check('during the take, John\'s row says why it is not being recorded', len(john) >= 1 and 'After Stop, choose one on the Stage.' in john[0]['words'], [r['words'] for r in l['rows']])
    check('...the rows being recorded carry the red wash', any(r['recordingWash'] for r in l['rows']) and not any(r['recordingWash'] for r in john))
    shot('01-recording-1440')
    lr.studio('stop', wait=1.5)
    l = lanes()
    notin = [r for r in l['rows'] if r['words'].startswith('Not in Take 2')]
    check('after it, John\'s row says "Not in Take 2" and why', len(notin) >= 1 and ':' in notin[0]['words'], [(r['name'], r['words']) for r in l['rows']])
    check('...no row carries the wash', not any(r['recordingWash'] for r in l['rows']))
    check('...and that row shows no clips of the other takes, only the words', len(notin) >= 1 and notin[0]['clipsShown'] == 0, notin[:1])
    shot('02-not-in-take-1440')

    print('== a track recorded over twice: take lanes')
    lr.studio('addTrack', name='Solo overdub', kind='audio', source='wet', member=YASH, wait=0.4)
    lr.studio('arm', member=YASH, on=True, wait=0.3)
    lr.studio('locate', pos=0, wait=0.2)
    take(1.6)
    lr.studio('locate', pos=0, wait=0.2)
    take(1.6)
    lr.studio('arm', member=YASH, on=False, wait=0.3)
    solo = row('Solo overdub')
    check('two takes on the overdub track', solo is not None and any(c['takes'] >= 2 for c in solo['clips']), solo)
    c = max(solo['clips'], key=lambda c: c['w'])
    print('   (overdub clip: %s)' % c)
    check('medium height: a 13 px name strip and handles', c['title'] == 13 and c['handles'], c)
    run('do deselect', 'mouse lanes move 5 5', 'wait 300')
    c = next(x for x in row('Solo overdub')['clips'] if x['id'] == c['id'])
    check('...no takes badge on a clip neither chosen nor under the pointer', not c['badgeShown'], c)
    click(c['x'] + c['w'] - 20, c['y'] + c['h'] // 2 + 2)   # clear of the gain handle and the badge
    c = next(x for x in row('Solo overdub')['clips'] if x['id'] == c['id'])
    check('...chosen, it shows the takes badge', c['badgeShown'], c)
    check('...the takes badge at the bottom left', c['takesBadge'] is not None and c['takesBadge'][0] - c['x'] <= 4 and c['takesBadge'][1] + c['takesBadge'][3] >= c['y'] + c['h'] - 3, c)
    check('...the gain handle at the top centre', c['gainHandle'] is not None and abs(c['gainHandle'][0] + c['gainHandle'][2] // 2 - (c['x'] + c['w'] // 2)) <= 1 and c['gainHandle'][1] <= c['y'] + 16, c)

    run('do takes %d on' % solo['id'], 'wait 400')
    solo = row('Solo overdub')
    lanes_ = [s for s in solo['subs'] if s['kind'] == 'take']
    check('the take lanes open under the track', len(lanes_) >= 2, solo['subs'])
    shot('03-take-lanes-1440')
    first = next(s for s in lanes_ if s['pass'] == 1)

    # hearing one take alone is findable: the hover help on a take lane, and a play button at each take lane's left
    run('mouse lanes move %d %d' % (c['x'] + c['w'] // 3, first['y'] + first['height'] // 2), 'wait 200')
    check('the hover help over a take lane says Option-click hears it alone',
          lanes()['help'] == 'Take 1 | Click a part to use it \u00b7 Option-click to hear this take alone', lanes()['help'])
    h = next(x for x in dump()['frame']['headerList']['headers'] if x['name'] == 'Solo overdub')
    tl = {t['pass']: t for t in h.get('takeLanes', [])}
    check('each take lane has a play button at its left and Use this take at its right, in the header',
          sorted(tl) == sorted(s['pass'] for s in lanes_) and all(t['play']['x'] < t['use']['x'] and t['play']['w'] >= 16 for t in tl.values()), tl)
    def header_click(r):
        o = dump()['frame']['headers']; x, y = o['x'] + r['x'] + r['w'] // 2, o['y'] + r['y'] + r['h'] // 2
        run('mouse view down %d %d' % (x, y), 'mouse view up %d %d' % (x, y), 'wait 400')
    header_click(tl[2]['play'])
    l = lanes()
    check('take 2\'s play button: take 2 heard alone', (l['auditionTrack'], l['auditionPass']) == (solo['id'], 2), (l['auditionTrack'], l['auditionPass']))
    h = next(x for x in dump()['frame']['headerList']['headers'] if x['name'] == 'Solo overdub')
    check('...its button shows it (a stop square)', [t['alone'] for t in h['takeLanes'] if t['pass'] == 2] == [True], h['takeLanes'])
    shot('03b-take-alone-1440')
    header_click(tl[2]['play'])
    check('...clicked again: your chosen parts are heard again', lanes()['auditionTrack'] == 0, lanes()['auditionTrack'])
    x = c['x'] + c['w'] // 3
    click(x, first['y'] + first['height'] // 2, 'alt')
    l = lanes()
    check('Option-click on take 1\'s lane: take 1 heard alone', (l['auditionTrack'], l['auditionPass']) == (solo['id'], 1), (l['auditionTrack'], l['auditionPass']))
    click(x, first['y'] + first['height'] // 2)
    check('...the next click ends it', lanes()['auditionTrack'] == 0)
    run('mouse lanes double %d %d' % (x, first['y'] + first['height'] // 2), 'wait 400')
    solo = row('Solo overdub')
    heard = [c2['pass'] for c2 in solo['clips'] if not c2['mute']]
    check('a double-click on take 1\'s lane uses it throughout', heard and all(p == 1 for p in heard), [(c2['pass'], c2['mute']) for c2 in solo['clips']])
    run('do takes %d off' % solo['id'], 'wait 300')

    print('== small height')
    lr.studio('set', track=solo['id'], name='height', value=24, wait=0.4)
    c = max(row('Solo overdub')['clips'], key=lambda c: c['w'])
    check('small: no name strip, no handles, no gain handle, no takes badge', c['title'] == 0 and not c['handles'] and c['gainHandle'] is None and c['takesBadge'] is None, c)
    lr.studio('set', track=solo['id'], name='height', value=44, wait=0.4)

    print('== an empty lane')
    l = lanes(); r = row('Solo overdub')
    empty_x = 1000
    lr.studio('locate', pos=0, wait=0.2)
    click(empty_x, r['y'] + 6)
    check('a click in the upper half of an empty lane moves the playhead', state()['position'] > 0, state()['position'])
    pos = state()['position']
    run('mouse lanes down %d %d' % (empty_x, r['y'] + 6), 'mouse lanes drag %d %d' % (empty_x + 80, r['y'] + 6), 'mouse lanes up %d %d' % (empty_x + 80, r['y'] + 6), 'wait 300')
    check('...a drag there does nothing (the playhead stays)', state()['position'] == pos, state()['position'])
    c = max(r['clips'], key=lambda c: c['w'])
    y = r['y'] + r['laneHeight'] - 6
    run('mouse lanes down %d %d' % (c['x'] + c['w'] + 40, y), 'mouse lanes drag %d %d' % (c['x'] + c['w'] // 2, y - 2),
        'mouse lanes drag %d %d' % (c['x'] + 10, y - 2), 'mouse lanes up %d %d' % (c['x'] + 10, y - 2), 'wait 300')
    check('a drag in the lower half draws a box that selects the clip', c['id'] in dump().get('selected', []), dump().get('selected'))
    click(c['x'] + c['w'] + 40, y)
    check('...a click there deselects', dump().get('selected', []) == [], dump().get('selected'))

    print('== the Song master\'s lane')
    l = lanes()
    check('pinned at the foot', l['masterHeight'] > 0, l['masterHeight'])
    click(400, l['height'] - l['masterHeight'] // 2)
    master = next(t for t in state()['tracks'] if t['name'] == 'Song master')
    check('a click there chooses the Song master', dump()['frame']['headerList']['chosen'] == master['id'], (dump()['frame']['headerList']['chosen'], master['id']))
    shot('04-lanes-1440')

    print('== 1240 x 660')
    run('size 1240 660', 'wait 800')
    l = lanes()
    check('1240: the master still pinned at the foot', l['masterHeight'] > 0)
    shot('05-lanes-1240')
finally:
    lr.stop()

print('%d failed' % len(fails))
for f in fails: print('   ', f)
sys.exit(1 if fails else 0)

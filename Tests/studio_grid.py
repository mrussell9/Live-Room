# The grid's lines below the beat (the owner's ask of 2026-12-13): the ruler and the lanes draw the beat's halvings
# down to the grid in force, fainter the finer; the ruler numbers the beats ("5.2") where they fit; the grid menu
# lists Arrange::gridChoices(). Labels come from Arrange::gridName, so none is written here.
#
# One silent test copy with the made-up band of Tests/fixtures/stage_old_session.xml (nothing of the real band's
# session is read). Nothing is recorded and nothing plays. Pictures go to the folder given (default
# Design/build/stage4/grid) to be looked at.
#   python3 Tests/studio_grid.py [picture folder]
import json, os, shutil, sys, time
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import lr

SHOTS = sys.argv[1] if len(sys.argv) > 1 else lr.REPO + '/Design/build/stage4/grid'
DRIVE = lr.WORK + '/drive-grid'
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
    lr.studio('new', name='Grid %d' % (time.time() % 100000), wait=1.0)
    run('do tab studio', 'size 1440 900', 'wait 800')
    lr.studio('addTrack', name='Electric solo', kind='audio', source='wet', member=band['Yash'], wait=0.3)
    def lanes(): return dump()['frame']['lanesInfo']
    def beat_labels(): return [t['text'] for t in ruler()['texts'] if '.' in t['text'] and t['rect']['y'] < 20]
    def at(pps, grid):
        run('do grid %s' % grid, 'do zoom %d' % pps, 'do scroll 0 0', 'wait 400'); return lanes()

    print('== the grid menu lists every choice, from gridChoices')
    l = lanes(); choices = l['gridChoices']
    print('   (choices: %s)' % choices)
    check('six fixed choices, the finest two new', len(choices) == 6, choices)

    print('== Auto, zoomed far in (120 bpm, 1000 px a second: a beat is 500 px)')
    l = at(1000, 'auto')
    check('Auto picks the finest choice', l['gridInForce'] == choices[-1], l['gridInForce'])
    check('...and the lanes draw four levels below the beat (1/2, 1/4, 1/8, 1/16)', l['gridLevels'] == 4, l['gridLevels'])
    labels = beat_labels()
    check('the ruler numbers the beats, "1.2", "1.3", "1.4"', all(b in labels for b in ('1.2', '1.3', '1.4')), labels)
    shot('01-zoomed-in-1440')

    print('== Auto at 100 px a second (a beat is 50 px)')
    l = at(100, 'auto')
    check('Auto picks the 1/4 beat (12.5 px)', l['gridInForce'] == choices[3], l['gridInForce'])
    check('...two levels below the beat', l['gridLevels'] == 2, l['gridLevels'])
    check('...beats numbered where 50 px holds them', '1.2' in beat_labels(), beat_labels())
    shot('02-auto-100-1440')

    print('== Auto at 50 px a second (a beat is 25 px)')
    l = at(50, 'auto')
    check('one level below the beat', l['gridLevels'] == 1, (l['gridLevels'], l['gridInForce']))
    check('...no beat numbers: 25 px is too narrow', beat_labels() == [], beat_labels())

    print('== a fixed grid draws down to itself, never finer')
    l = at(1000, '0')
    check('Bar at 1000 px a second: nothing below the beat', l['gridLevels'] == 0 and l['gridInForce'] == choices[0], (l['gridLevels'], l['gridInForce']))
    l = at(1000, '3')
    check('1/4 beat: two levels', l['gridLevels'] == 2, l['gridLevels'])
    l = at(300, '5')
    check('1/16 beat at 300 px a second (a beat 150 px): only as far as lines stand 6 px apart (1/16 beat is 9 px: four levels)', l['gridLevels'] == 4, l['gridLevels'])
    l = at(100, '5')
    check('...at 100 px a second (1/16 beat 3 px): three levels', l['gridLevels'] == 3, l['gridLevels'])

    print('== 1240 x 660, zoomed in')
    run('size 1240 660', 'wait 800')
    l = at(1000, 'auto')
    check('1240: four levels and beat numbers', l['gridLevels'] == 4 and '1.2' in beat_labels(), (l['gridLevels'], beat_labels()))
    shot('03-zoomed-in-1240')
finally:
    lr.stop()

print('%d failed' % len(fails))
for f in fails: print('   ', f)
sys.exit(1 if fails else 0)

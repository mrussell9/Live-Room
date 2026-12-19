# Closing the Effects tab gives the plugin's view back before the place is hidden (plugin-host's review R5 of
# docs/stage4-plan.md, finding 1): hiding a place that still shows an effect takes a picture of it, only to throw it away.
# With the real place (no placeholder): an effect open in the Effects tab, then the zone swapped to the Song mixer (X),
# opened again and closed with its own key (D); each time the place's picture log gains nothing.
#
# One silent test copy with the made-up band of Tests/fixtures/stage_old_session.xml (nothing of the real band's
# session is read); the effect is macOS's own AUDelay; nothing is played.
#   python3 Tests/studio_effects_close.py
import json, os, shutil, sys, time
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import lr

DRIVE = lr.WORK + '/drive-effectsclose'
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
def track(name): return next(t for t in lr.get('/state')['studio']['tracks'] if t['name'] == name)
def place():
    f = DRIVE + '/place.json'
    if os.path.exists(f): os.remove(f)
    run('do effects place state ' + f, 'wait 200')
    for _ in range(30):
        if os.path.exists(f): return json.load(open(f))
        time.sleep(0.1)
    return {}
def pictures(p): return [x for x in (p.get('pictureLog') or '').split('; ') if x]
def zone():
    f = DRIVE + '/out.json'
    if os.path.exists(f): os.remove(f)
    run('dump ' + f); return json.load(open(f))['frame']['zone']['tab']

lr.fixture_band(lr.REPO + '/Tests/fixtures/stage_old_session.xml', apple_effects=True)
shutil.rmtree(DRIVE, ignore_errors=True); os.makedirs(DRIVE)
os.environ['LIVEROOM_STUDIO_TEST'] = DRIVE
os.environ.pop('LIVEROOM_PLUGIN_PLACEHOLDER', None)   # (the real place: it is the one that takes pictures)
lr.start(wait_for_kit=False, args=('--size', '1440', '900'))
try:
    time.sleep(2)
    lr.studio('new', name='Close %d' % (time.time() % 100000), wait=1.0)
    run('do tab studio', 'size 1440 900', 'wait 800')
    lr.studio('addTrack', name='Guitar', kind='audio', source='wet', wait=0.3)
    lr.studio('addEffect', track=track('Guitar')['id'], plugin='AUDelay', wait=1.0)
    g = track('Guitar')

    for how, close in (('X (the Song mixer takes the zone)', 'key x'), ('D (its own key closes the zone)', 'key d')):
        run('do effects open %d %d' % (g['id'], g['effects'][0]['id']), 'wait 1500')
        p = place()
        check('an effect open in the Effects tab: its view in the place', zone() == 'Effects' and p.get('state') == 'ready', (zone(), p.get('state')))
        before = pictures(p)
        run(close, 'wait 800'); p = place()
        print('   (%s: pictures before %s, after %s; zone %s)' % (how, before, pictures(p), zone()))
        check('closed with %s: the effect handed back, no picture taken of it' % how, zone() != 'Effects' and pictures(p) == before and p.get('state') == 'nobody', (pictures(p), p.get('state')))
finally:
    lr.stop()

print('%d failed' % len(fails))

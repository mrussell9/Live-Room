# Studio: one separation with the real models, end to end through the app (docs/stem-split-plan.md H3; Design/05-studio.md U).
#
#   A made-up song (LIVEROOM_TEST_SONG, a WAV) is imported into a new song with Separate ticked, in a silent test copy whose
#   own <data>/Models holds the real pack (LIVEROOM_TEST_MODELS, linked, not copied). The helper runs at its own priority, as
#   it would for the band. Says: how long it took, the helper's peak memory, the folder laid, and how far the parts added up
#   are from the Original (the null). Pictures of the finished song and of the drummer's Mix page in Design/build/stem-split/.
#   Skipped unless both are set and the helper is in the bundle. Takes minutes of GPU: run it by hand, once.
#
#   LIVEROOM_TEST_MODELS=<pack folder> LIVEROOM_TEST_SONG=<made-up song.wav> python3 Tests/separate_real.py
import json, os, shutil, subprocess, sys, time
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import lr
import media

APP_DIR = os.path.dirname(lr.APP)
HELPER = APP_DIR + '/liveroom-media'
OUT = lr.REPO + '/Design/build/stem-split'
DRIVE = lr.WORK + '/drive-real'
PACK = os.environ.get('LIVEROOM_TEST_MODELS', '')
SONG = os.environ.get('LIVEROOM_TEST_SONG', '')

if not os.path.exists(HELPER) or not os.path.exists(os.path.join(PACK, 'pack.json')) or not os.path.exists(SONG):
    print('SKIPPED: needs the helper in the bundle, LIVEROOM_TEST_MODELS (a pack) and LIVEROOM_TEST_SONG (a made-up WAV). Not run.')
    sys.exit(lr.SKIPPED if hasattr(lr, 'SKIPPED') else 77)

failures, count = [], [0]
def check(what, ok, detail=''):
    count[0] += 1
    print(('ok    ' if ok else 'FAIL  ') + what + ('' if ok or detail == '' else '  | %s' % (detail,))); sys.stdout.flush()
    if not ok: failures.append(what)
    return ok
def say(text=''): print(text); sys.stdout.flush()

def state():
    first = lr.get('/state')['studio']
    for _ in range(60):
        time.sleep(0.05)
        now = lr.get('/state')['studio']
        if now['tick'] >= first['tick'] + 2: return now
    return now
def by_name(st, name): return next((t for t in st['tracks'] if t['name'] == name), None)

def drive(*lines, timeout=30):
    done = DRIVE + '/done.txt'
    if os.path.exists(done): os.remove(done)
    open(DRIVE + '/run.tmp', 'w').write('\n'.join(lines) + '\n'); os.replace(DRIVE + '/run.tmp', DRIVE + '/run.txt')
    for _ in range(int(timeout * 10)):
        time.sleep(0.1)
        if not os.path.exists(DRIVE + '/run.txt') and os.path.exists(done):
            return open(done).read().strip() == 'ok'
    raise Exception('the driver did not finish: %r' % (lines,))

def shot(name):
    os.makedirs(OUT, exist_ok=True)
    drive('wait 400', 'shot %s/%s' % (OUT, name))
    say('picture ' + OUT + '/' + name)

def helpers():
    """(pid, rss in kB) of this copy's helpers"""
    out = subprocess.run(['ps', '-axo', 'pid,rss,command'], capture_output=True, text=True).stdout
    return [(int(l.split()[0]), int(l.split()[1])) for l in out.splitlines() if 'liveroom-media' in l and lr.DATA in l]

lr.made_up_band()
os.makedirs(lr.DATA + '/Models', exist_ok=True)
os.symlink(os.path.abspath(PACK), lr.DATA + '/Models/' + os.path.basename(os.path.abspath(PACK)))
shutil.rmtree(DRIVE, ignore_errors=True); os.makedirs(DRIVE)
os.environ['LIVEROOM_STUDIO_TEST'] = DRIVE
lr.start(wait_for_kit=False)
time.sleep(2.5)
try:
    started = time.time()
    lr.studio('importAudio', file=SONG, newSong=True, name='Everlong', separate=True, wait=0.5)
    peak, seen, last_say = 0, set(), 0
    STATES = ['none', 'reading', 'queued', 'takeQueued', 'waiting', 'running', 'paused', 'held', 'memory', 'stopped']
    while time.time() - started < 40 * 60:
        for _, rss in helpers(): peak = max(peak, rss)
        st = lr.get('/state')['studio']
        now = st['separatingNow']; seen.add(STATES[now['state']])
        if time.time() - last_say > 30:
            say('   %4.0f s: %s %.0f %%, helper %.0f MB (peak %.0f MB)' % (time.time() - started, STATES[now['state']], now['percent'],
                                                                         sum(r for _, r in helpers()) / 1024, peak / 1024))
            last_say = time.time()
        if not st['jobs']['jobs'] and time.time() - started > 5: break
        time.sleep(0.5)
    took = time.time() - started
    st = state()
    say('took %.0f s (%.1f min); helper peak memory %.0f MB (resident); states seen %s' % (took, took / 60, peak / 1024, sorted(seen)))
    say('message: %r' % st['notice'])
    check('finished within 40 minutes', not st['jobs']['jobs'])
    folder = by_name(st, 'Parts of Everlong')
    check('the folder Parts of Everlong is laid', folder is not None)
    if folder:
        inside = [t for t in st['tracks'] if t.get('parent') == folder['id']]
        say('   in it: %s' % [t['name'] for t in inside])
        drums = by_name(st, 'Drums')
        if drums: say('   in Drums: %s' % [t['name'] for t in st['tracks'] if t.get('parent') == drums['id']])
        check('the Original first in it, muted', inside and inside[0]['name'] == 'Everlong' and inside[0]['mute'])
    media_dir = st['folder'] + '/media'
    manifest = json.load(open(media_dir + '/Everlong.split.json'))
    original = manifest['original']['file'] if isinstance(manifest['original'], dict) else manifest['original']
    files = [p['file'] for p in manifest['parts']]
    say('   manifest parts: %s' % [(p.get('part'), p.get('stem')) for p in manifest['parts']])
    null = media.ref('null', media_dir + '/' + original, *[media_dir + '/' + f for f in files])
    say('   null: %s' % null)
    check('the parts add up to the Original (null %.1f dBFS, pass under %.1f)' % (null['nullDb'], media.PASS_DBFS),
          null.get('sameShape', True) and null['nullDb'] < media.PASS_DBFS)
    drive('do fit', 'wait 300')
    shot('real-finished-song.png')
    rows = st['partMixes']
    drummer = next((r['owner'] for r in rows if r['part'] == 'drums' and r['byRule']), None)
    if drummer is not None:
        drive('do tab stage', 'wait 300', 'do mixertab mix %d' % drummer, 'wait 600')
        shot('real-mix-page.png')
finally:
    lr.stop()

print('%d checks, %d failed' % (count[0], len(failures)))
for f in failures: print('  FAIL ' + f)
sys.exit(1 if failures else 0)

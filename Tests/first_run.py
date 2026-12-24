# What the setup guide's three checks share (first_run_flag, first_run_walk, first_run_blocked; docs/first-run-plan.md
# section 6, Design/11-first-run.md). Not a check by itself. A silent test copy on made-up bands, driven by
# `do guide ...` and `do stagetab ...` (Studio/StudioTest.cpp); pictures to Design/build/first-run/, to be looked at.
# Never here: choosing an audio device, sound that is heard, the band's data folder.
import json, os, re, shutil, sys, time
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import lr

SHOTS = lr.REPO + '/Design/build/first-run'
DRIVE = lr.WORK + '/drive'
os.makedirs(SHOTS, exist_ok=True)
count, fails = [0], []

def check(what, ok, detail=''):
    count[0] += 1
    print(('  ok    ' if ok else '  FAIL  ') + what + ((' | ' + str(detail)) if detail != '' else '')); sys.stdout.flush()
    if not ok: fails.append(what)

def done():
    lr.stop()
    print('\n%d ok, %d failed' % (count[0] - len(fails), len(fails)))
    sys.exit(1 if fails else 0)

def start(microphone=None):
    shutil.rmtree(DRIVE, ignore_errors=True); os.makedirs(DRIVE); os.environ['LIVEROOM_STUDIO_TEST'] = DRIVE
    os.environ.pop('LIVEROOM_TEST_MICROPHONE', None)
    if microphone: os.environ['LIVEROOM_TEST_MICROPHONE'] = microphone
    lr.start(wait_for_kit=False, first_run=True)
    time.sleep(2.0)

def run(*lines, timeout=60):
    """the driver's words; True if every one was taken"""
    f = DRIVE + '/done.txt'
    if os.path.exists(f): os.remove(f)
    open(DRIVE + '/run.tmp', 'w').write('\n'.join(lines) + '\n'); os.replace(DRIVE + '/run.tmp', DRIVE + '/run.txt')
    for _ in range(timeout * 10):
        time.sleep(0.1)
        if not os.path.exists(DRIVE + '/run.txt') and os.path.exists(f):
            text = open(f).read().strip()
            if text != 'ok': print('   driver:', text)
            return text == 'ok'
    raise Exception('the driver did not finish: %r' % (lines,))

def _dump(words):
    f = DRIVE + '/dump.json'
    if os.path.exists(f): os.remove(f)
    run(words + ' ' + f); return json.load(open(f, encoding='utf-8'))
def guide(): return _dump('do guide dump')
def stage(): return _dump('do stagetab dump')

def shown(g): return g['steps'][g['index']] if g['index'] < len(g['steps']) else None
def step(g, kind): return next(s for s in g['steps'] if s['kind'] == kind)

def until(what, seconds=8.0):
    """the guide's dump once what(dump) holds, or the last one after `seconds`"""
    end = time.time() + seconds
    while True:
        g = guide()
        if what(g) or time.time() > end: return g
        time.sleep(0.4)

def shot(name, size=(1440, 900)):
    run('size %d %d' % size, 'wait 600', 'shot %s/%s-%d.png' % (SHOTS, name, size[0]))
    if size != (1440, 900): run('size 1440 900', 'wait 200')

def both(name): shot(name); shot(name, (1240, 660))

def flag():
    f = lr.DATA + '/hints.xml'
    m = re.search(r'firstRun="([^"]*)"', open(f, encoding='utf-8').read()) if os.path.exists(f) else None
    return m.group(1) if m else None

def rig():
    """every instrument and microphone of /state, by id"""
    return {r['id']: r for m in lr.get('/state')['members'] for r in m['rig']}

# The desktop's "MIDI tools" button (in the bottom bar, for an instrument played over MIDI) and its Hi-hat Pedal
# window (drums only): pedal positions sent on their own are told apart from those sent with a hit, and the
# window says whether the pedal streams. The pedal and hits here are made up (test commands), not from a kit.
# Run: python3 Tests/hat_window.py [folder for pictures]
import lr, os, re, subprocess, sys, time, math
from lr import *
fails = []
def check(what, ok, detail=''):
    print(('  ok    ' if ok else '  FAIL  ') + what + ((' | ' + str(detail)) if detail != '' else '')); sys.stdout.flush()
    if not ok: fails.append(what)

shots = sys.argv[1] if len(sys.argv) > 1 else lr.WORK + '/hat_window'
os.makedirs(shots, exist_ok=True)

def trace(pedal):
    """what the window makes of the pedal, once that many pedal messages are in (commands reach the copy late when it is busy)"""
    for _ in range(40):
        t = get('/hattrace')
        if t['pedal'] >= pedal: break
        time.sleep(0.25)
    return t

def launch(args):
    env = dict(os.environ, LIVEROOM_STUDIO_SILENT='1', LIVEROOM_TEST_STAND_IN='1', LIVEROOM_TEST_NO_MIDI='1', LIVEROOM_DATA_DIR=lr.DATA, LIVEROOM_REMOTE_PAGE=REPO + '/Assets/remote.html')
    log = open(lr.WORK + '/app.log', 'w')
    lr.refuse_if_another_copy()
    p = subprocess.Popen([APP] + args, env=env, stdout=log, stderr=log)
    open(lr.WORK + '/pid', 'w').write(str(p.pid))
    began = time.time()
    for _ in range(80):
        time.sleep(0.25)
        out = subprocess.run(['lsof', '-nP', '-iTCP', '-sTCP:LISTEN', '-a', '-p', str(p.pid)], capture_output=True, text=True).stdout
        m = re.search(r'127\.0\.0\.1:(\d+) \(LISTEN\)', out)
        if m and int(m.group(1)) != 8750:
            lr.BASE = 'http://127.0.0.1:%d' % int(m.group(1)); return began
    raise Exception('the test copy would not start')

fresh_band()
try:
    drummer = re.search(r'<Member id="(\d+)" type="0"', session_text()).group(1)   # (selected, so the bottom bar shows the drums' row)
    began = launch(['--select', drummer, '--hat-pedal', '--hat-shot', shots + '/hat'])
    t = get('/hattrace')
    check('nothing yet, and it says what to do', t['pedal'] == 0 and 'Nothing from the pedal yet' in t['verdict'], t['verdict'])

    print('hits only, each with the pedal a millisecond before (as the first recording of the real kit looked)')
    for _ in range(120):   # (until the drummer's plugin has loaded: the app is too busy to take commands on time before)
        time.sleep(0.5)
        if any('Superior' in (r.get('plugin') or '') and not r['loading'] for m in get('/state')['members'] for r in m['rig']): break
    time.sleep(2.0)
    t0 = time.time()
    def ms(): return int((time.time() - t0) * 1000)
    for k in range(6):
        at = ms(); cmd(a='drumPedal', at=[120, 110, 100, 45, 0, 124][k], ms=at); cmd(a='drumHit', note=[42, 42, 46, 46, 26, 22][k], vel=90, ms=at + 1, wait=0.3)
    t = trace(6)
    check('six pedal messages, all with a hit', (t['pedal'], t['alone'], t['withHit'], t['hits']) == (6, 0, 6, 6), t)
    check('it does not claim the pedal streams', 'only spoken alongside a hit' in t['verdict'], t['verdict'])

    print('then the pedal moved on its own, up and down')
    for k in range(120):
        cmd(a='drumPedal', at=int(63.5 - 63.5 * math.cos(k / 120 * 4 * math.pi)), ms=ms(), wait=0.04)
    t = trace(126)
    check('those count as sent on their own', t['alone'] == 120 and t['withHit'] == 6, t)
    check('lowest and highest are kept', (t['lowest'], t['highest']) == (0, 127), t)
    check('and it says the pedal streams', t['verdict'].startswith('The pedal streams'), t['verdict'])

    print('more hits while it rests closed')
    for k in range(4):
        at = ms(); cmd(a='drumPedal', at=122, ms=at); cmd(a='drumHit', note=42, vel=80, ms=at + 1, wait=0.35)
    t = trace(130)
    check('counted apart again', (t['alone'], t['withHit'], t['hits']) == (120, 10, 10), t)
    time.sleep(2.5)   # (a picture is kept every two seconds)
    print('played for %.1f s' % (time.time() - t0))
    made = sorted(f for f in os.listdir(shots) if f.endswith('.png'))
    check('pictures of the window and of the bar were kept', any(f.startswith('hat-main-') for f in made) and any(re.match(r'hat-\d', f) for f in made), made)
finally:
    stop()
print('pictures in ' + shots)
print('\n%d failed' % len(fails) if fails else '\nall passed'); sys.exit(1 if fails else 0)

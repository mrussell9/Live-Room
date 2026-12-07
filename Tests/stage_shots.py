# Pictures of the Stage tab (redesign stage 3) for comparing with Design/mockups/stage.html, plus checks that
# the markers, toolbar and inspector drive the engine. Silent test copy with its own data folder (Tests/lr.py);
# never the real app.
#   python3 Tests/stage_shots.py            the band (a copy of the real one), then an empty band
# Pictures go to Design/build/stage3/.
import json, os, re, shutil, subprocess, sys, time
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import lr

OUT = lr.REPO + '/Design/build/stage3'
DRIVE = lr.WORK + '/drive'
os.makedirs(OUT, exist_ok=True)

def start_copy(wait_for_band=True, size=None):
    """starts the copy with the test driver on; returns once it answers (and, with a band, once its plugins have loaded)"""
    shutil.rmtree(DRIVE, ignore_errors=True); os.makedirs(DRIVE)
    os.environ['LIVEROOM_STUDIO_TEST'] = DRIVE
    if wait_for_band:
        return lr.start(wait_for_kit=False)
    env = dict(os.environ, LIVEROOM_STUDIO_SILENT='1', LIVEROOM_TEST_STAND_IN='1', LIVEROOM_TEST_NO_MIDI='1', LIVEROOM_DATA_DIR=lr.DATA)
    log = open(lr.WORK + '/app.log', 'w')
    p = subprocess.Popen([lr.APP], env=env, stdout=log, stderr=log)
    open(lr.WORK + '/pid', 'w').write(str(p.pid))
    for _ in range(60):
        time.sleep(0.5)
        out = subprocess.run(['lsof', '-nP', '-iTCP', '-sTCP:LISTEN', '-a', '-p', str(p.pid)], capture_output=True, text=True).stdout
        m = re.search(r'127\.0\.0\.1:(\d+) \(LISTEN\)', out)
        if m and int(m.group(1)) != 8750:
            lr.BASE = 'http://127.0.0.1:%s' % m.group(1); time.sleep(2); return p.pid
    raise Exception('the test copy would not start')

def run(*lines, timeout=30):
    done = DRIVE + '/done.txt'
    if os.path.exists(done): os.remove(done)
    open(DRIVE + '/run.txt', 'w').write('\n'.join(lines) + '\n')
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
def rig_of(i): return next(r for m in state()['members'] for r in m['rig'] if r['id'] == i)

# --- the band (a copy of the real one)
lr.fresh_band()
start_copy()
try:
    time.sleep(3)   # (plugins settle)
    run('do tab stage', 'wait 600', 'shot %s/perform.png' % OUT)
    d = dump()
    check('the Stage opens in Perform', d['mode'] == 'perform')
    names = [i['name'] for i in d['toolbar']]
    check('Perform has no Add player, Update or Save as new (%s)' % names, not any(n.startswith('+') or n in ('Update', 'Save as new') for n in names))
    before = state()
    run('do stagetab key P', 'wait 300', 'shot %s/edit-toolbar.png' % OUT)
    d = dump()
    names = [i['name'] for i in d['toolbar']]
    check('P switches to Edit, with Add player, Update and Save as new (%s)' % names, d['mode'] == 'edit' and 'Update' in names and 'Save as new' in names)
    check('switching mode changes nothing in /state', [m['rig'] for m in state()['members']] == [m['rig'] for m in before['members']])
    run('do stagetab key escape', 'wait 200')
    check('Escape goes back to Perform', dump()['mode'] == 'perform')
    run('do stagetab scene new First song', 'do stagetab scene new Second song', 'wait 300')
    sc = dump()['scenes']
    check('Save as new twice makes two named scenes (%s)' % sc, sc[-2:] == ['First song', 'Second song'])
    run('do stagetab scene recall 0', 'wait 300', 'shot %s/perform-scenes.png' % OUT)
    check('the scene recalled is current', dump()['scene'] == 0)
    run('do stagetab tempo 98', 'do stagetab signature 3', 'wait 300')
    d = dump()
    check('tempo and time signature reach the engine', abs(d['bpm'] - 98) < 0.05 and d['beatsPerBar'] == 3)
    check('the arrow keys no longer step the setlist', not run('do stagetab windowkey cursor right') or dump()['scene'] == 0)
    for extra in sys.argv[1:]:
        run(*extra.split(';'))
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

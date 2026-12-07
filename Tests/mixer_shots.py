# Pictures of the Mixer tab (redesign stage 2) for comparing with Design/mockups/mixer.html, plus a few checks
# that the strips drive the engine. Silent test copy with its own data folder (Tests/lr.py); never the real app.
#   python3 Tests/mixer_shots.py            the band (a copy of the real one: three players), then an empty band
# Pictures go to Design/build/stage2/.
import json, os, re, shutil, subprocess, sys, time
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import lr

OUT = lr.REPO + '/Design/build/stage2'
DRIVE = lr.WORK + '/drive'
os.makedirs(OUT, exist_ok=True)

def start_copy(wait_for_band=True):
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
        if os.path.exists(done):
            text = open(done).read()
            if text.strip() != 'ok': print('driver:', text.strip())
            return text.strip() == 'ok'
    raise Exception('the driver did not finish: %r' % (lines,))

def dump():
    f = DRIVE + '/mixer.json'
    run('do mixertab dump ' + f)
    return json.load(open(f))

failures = []
def check(what, ok):
    print(('ok    ' if ok else 'FAIL  ') + what)
    if not ok: failures.append(what)

def players(state): return [m for m in state['members']]

# --- a band of three players
lr.fresh_band()
start_copy()
try:
    time.sleep(3)   # (plugins settle)
    run('do mixertab mix 0', 'wait 600', 'shot %s/main-wide.png' % OUT)
    d = dump()
    check('the Main mix is shown', d['mix'] == 0 and d['mixName'] == 'Main mix')
    check('at least three players have mix buttons', len(d['mixButtons']) >= 4)
    ids = [s['id'] for s in d['strips']]
    some = ids[0]

    # the Main mix fader is the channel's level for everyone
    run('do mixertab fader %d -12' % some, 'wait 300')
    rig = {r['id']: r for m in lr.get('/state')['members'] for r in m['rig']}
    check('Main mix fader sets the channel level (db -12)', abs(rig[some]['db'] - (-12)) < 0.05)
    run('do mixertab fader %d 0' % some, 'wait 200')

    # a player's mix: the same fader is that player's send
    owner = d['mixButtons'][1]['id']
    run('do mixertab mix %d' % owner, 'wait 600', 'shot %s/player-mix.png' % OUT)
    d2 = dump()
    check('the player mix is shown', d2['mix'] == owner)
    run('do mixertab fader %d -20' % some, 'wait 300')
    state = lr.get('/state')
    me = next(m for m in state['members'] if m['id'] == owner)
    send = next(s for s in me['mix']['sends'] if s['id'] == some)
    rig = {r['id']: r for m in state['members'] for r in m['rig']}
    check('player-mix fader sets the send (-20)', abs(send['db'] - (-20)) < 0.05)
    check('and leaves the channel level alone', abs(rig[some]['db']) < 0.05)

    # phone to Mac: a send set from the phone shows on the strip
    lr.cmd(a='send', owner=owner, id=some, db=-7)
    time.sleep(0.5)
    d3 = dump()
    strip = next(s for s in d3['strips'] if s['id'] == some)
    check('a phone send shows on the strip within 0.5 s (%s)' % strip['fader'], abs(strip['fader'] - (-7)) < 0.05)

    # the Song strip: in a player's mix its fader is playback's level in their headphones
    run('do mixertab fader -2 -9', 'wait 300')
    song = next(s for s in dump()['strips'] if s['id'] == -2)
    check('the Song strip in a player mix has a fader (%s)' % song['fader'], song['fader'] is not None and abs(song['fader'] - (-9)) < 0.05)

    run('do mixertab width narrow', 'wait 400', 'shot %s/player-mix-narrow.png' % OUT)
    run('do mixertab mix 0', 'wait 400', 'shot %s/main-narrow.png' % OUT)
    run('do mixertab width wide', 'wait 300')

    # Sends (Main mix): closed at first; opened, a bar sets that player's send
    d = dump()
    first = next(s for s in d['strips'] if s['id'] == some)
    sends = next(x for x in first['sections'] if x['title'] == 'Sends')
    check('Sends start closed in the Main mix', not sends['open'])
    song = next(s for s in d['strips'] if s['id'] == -2)
    check('the Song strip in the Main mix has no fader and says Headphones only', song['fader'] is None and song['sub'] == 'Headphones only')
    run('do mixertab section sends open', 'wait 300', 'shot %s/main-wide-sends.png' % OUT)
    run('do mixertab send %d %d -15' % (some, owner), 'wait 300')
    me = next(m for m in lr.get('/state')['members'] if m['id'] == owner)
    send = next(x for x in me['mix']['sends'] if x['id'] == some)
    check('a Sends bar sets that player\'s send (-15: %s)' % send['db'], abs(send['db'] - (-15)) < 0.05)
    run('do mixertab width narrow', 'wait 400', 'shot %s/main-narrow-sends.png' % OUT)
    run('do mixertab width wide', 'do mixertab section sends closed', 'wait 300')

    # a big band: more channels than fit (the strips scroll sideways), and a ninth player, who gets no mix
    for kind in ['Guitar', 'Keys', 'Bass', 'Vocals', 'Guitar', 'Keys', 'Vocals', 'Bass', 'Guitar', 'Keys']:
        lr.cmd(a='addMember', type=kind, wait=0.3)
    time.sleep(1.5)
    d = dump()
    check('more channels than fit: the strips scroll (%d > %d)' % (d['contentWidth'], d['viewWidth']), d['contentWidth'] > d['viewWidth'])
    ninth = [b for b in d['mixButtons'] if not b['enabled']]
    check('a ninth player has a disabled mix button', len(d['mixButtons']) < 10 or len(ninth) >= 1)
    run('do mixertab scroll 400', 'wait 300', 'shot %s/main-wide-scrolled.png' % OUT)
    run('do mixertab width narrow', 'do mixertab mix %d' % owner, 'wait 400', 'shot %s/player-mix-narrow-many.png' % OUT)
    run('do mixertab width wide', 'do mixertab mix 0', 'wait 300')
    for extra in sys.argv[1:]:
        run(*extra.split(';'))
    run('do mixertab dump %s/last-dump.json' % lr.WORK)
finally:
    lr.stop()

# --- no players: the empty state
lr.fresh_band()
session = lr.session_text()
session = re.sub(r'<Member\b.*?</Member>\s*', '', session, flags=re.S)
session = re.sub(r'<Member\b[^>]*/>\s*', '', session)
lr.write_session(session)
start_copy(wait_for_band=False)
try:
    time.sleep(2)
    run('do mixertab mix 0', 'wait 600', 'shot %s/empty.png' % OUT)
    d = dump()
    check('the empty state shows with no players', d['empty'] and len(d['strips']) == 0)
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

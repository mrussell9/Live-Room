# The setup guide's launch rule and its strip (Design/11-first-run.md; docs/first-run-plan.md section 1 and G4/G5), on a
# made-up band in a silent test copy, nothing of the real band's read. The guide's fuller checks (first_run_flag,
# first_run_walk, first_run_blocked) are qa-tester's; this is the builder's proof of the launch rule, with the pictures of
# the strip it was looked at in (Design/build/first-run/).
#   python3 Tests/first_run_launch.py            the rule and a walk through the steps, pictures at 1440 x 900 and 1240 x 660
import json, os, shutil, sys, time
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import lr

SHOTS = lr.REPO + '/Design/build/first-run'
DRIVE = lr.WORK + '/drive'
os.makedirs(SHOTS, exist_ok=True)
fails = []
def check(what, ok, detail=''):
    print(('  ok    ' if ok else '  FAIL  ') + what + ((' | ' + str(detail)) if detail != '' else '')); sys.stdout.flush()
    if not ok: fails.append(what)

def start(env=None):
    shutil.rmtree(DRIVE, ignore_errors=True); os.makedirs(DRIVE); os.environ['LIVEROOM_STUDIO_TEST'] = DRIVE
    for k in ('LIVEROOM_TEST_MICROPHONE',): os.environ.pop(k, None)
    os.environ.update(env or {})
    pid = lr.start(wait_for_kit=False, first_run=True)
    time.sleep(1.5)
    return pid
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
def guide():
    f = DRIVE + '/guide.json'
    if os.path.exists(f): os.remove(f)
    run('do guide dump ' + f); return json.load(open(f))
def stage():
    f = DRIVE + '/stage.json'
    if os.path.exists(f): os.remove(f)
    run('do stagetab dump ' + f); return json.load(open(f))
def shot(name, size=(1440, 900)):
    run('size %d %d' % size, 'wait 500', 'shot ' + SHOTS + '/' + name + '.png')
def flag():
    f = lr.DATA + '/hints.xml'
    text = open(f, encoding='utf-8').read() if os.path.exists(f) else ''
    import re
    m = re.search(r'firstRun="([^"]*)"', text)
    return m.group(1) if m else None
def shown(g): return g['steps'][g['index']] if g['index'] < len(g['steps']) else None

# 1. An empty band with no flag: the guide opens, on Band when the interface is found (or on Interface), and "started" is written
lr.own_band(first_run=True)
start()
run('do tab stage', 'wait 600')
g = guide()
check('an empty band with no flag opens the guide', g['open'], g.get('flag'))
check('the flag reads "started" while it is open (quitting half way brings it back)', flag() == 'started', flag())
s = shown(g)
check('it opens on the first step not done', s is not None and s['state'] in ('toDo', 'blocked'), s and (s['kind'], s['state'], s['title']))
shot('01-first-launch-1440')
shot('01-first-launch-1240', (1240, 660))

# the Band step, as if the interface was found: the guide's own words about adding players
run('do guide show 1', 'wait 300')
shot('02-band-empty-1440')
check('the Band step says to add everyone', shown(guide())['title'] == 'Add everyone who is playing')

# 2. A guitarist: added through the real Add player tile, then That's everyone
run('do stagetab add guitar', 'wait 800')
g = guide(); s = shown(g)
check('one player added: "... is in the band. Anyone else?"', s['kind'] == 'band' and 'Anyone else?' in s['title'], s['title'])
shot('03-anyone-else-1440')
run('do guide press thatsEveryone', 'wait 600')
g = guide(); s = shown(g)
check('That\'s everyone: the first player\'s plug-in part', s['kind'] == 'player' and s['part'] == 'plugIn', (s['kind'], s['part'], s['title']))
pid_player = s['player']; member = s['member']

# 3. Plug in: Show me opens INPUT, a made-up signal on input 3 lights its socket (U1) and the ring goes on it
lr.studio('pretendInputs', count=8)
lr.studio('inputSignal', input=0, mode='sine', level=0.25, frequency=220.0, period=1, delay=0)
run('do guide press showMe', 'wait 1200')
g = guide()
check('Show me: "Your turn" and a ring', g['yourTurn'] and g['ring'] == 'inputSockets', (g['yourTurn'], g['ring'], g.get('ringArea')))
shot('04-plug-in-ring-1440')
shot('04-plug-in-ring-1240', (1240, 660))
run('size 1440 900', 'do stagetab insocket 0', 'wait 300')
lr.studio('signal', member=member, mode='sine', level=1.0, frequency=220.0, period=1, delay=0)
time.sleep(1.5)
shot('05-too-loud-1440')
lr.studio('signal', member=member, mode='off', period=1, delay=0)
lr.studio('inputSignal', input=0, mode='off', period=1, delay=0)
time.sleep(1.5)
if guide()['shownButtons'][-1:] == ['Next']: run('do guide press next', 'wait 500')   # (held while too loud: until Next)
run('wait 1500')
g = guide(); s = shown(g)
check('sound came in: plug in ticks, on to headphones or hear yourself', s['kind'] == 'player' and s['part'] in ('headphones', 'hear'), (s['part'], s['title']))
if s['part'] == 'headphones':
    run('do guide press showMe', 'wait 800')
    shot('06-headphones-1240', (1240, 660))
    run('size 1440 900', 'do stagetab socket 1001', 'wait 800')   # (the second pair: outputs 3-4)
    g = guide(); s = shown(g)
check('then hear yourself', s['part'] == 'hear', (s['part'], s['title']))
lr.studio('signal', member=member, mode='sine', level=0.2, frequency=220.0, period=1, delay=0)
time.sleep(1.0)
shot('07-hear-yourself-1440')
shot('07-hear-yourself-1240', (1240, 660))
run('size 1440 900')
run('do guide press notYet', 'wait 400')
shot('07b-not-yet-1440')
lr.studio('signal', member=member, mode='off', period=1, delay=0)
run('do guide press heard', 'wait 1800')
g = guide(); s = shown(g)
check('Yes, I hear it: the player ticks, on to Record', s is not None and s['kind'] == 'record', s and (s['kind'], s['title']))
shot('08-record-1440')

# 4. Record take (the phone's command, as a phone would), Stop, Play
lr.cmd(a='bandRecord', wait=2.5)
g = guide(); s = shown(g)
check('while recording: Record\'s recording form', s['kind'] == 'record' and s['recording'], (s['title'], s['recording']))
shot('09-recording-1440')
lr.cmd(a='bandStop', wait=1.5)
run('wait 1500')
g = guide(); s = shown(g)
check('a take kept: on to Play back', s['kind'] == 'playBack', (s['kind'], s['title']))
lr.cmd(a='bandPlay', wait=3.0)
run('wait 1500')
g = guide(); s = g['steps'][[x['kind'] for x in g['steps']].index('playBack')]
check('played two seconds: Play back ticks', s['state'] == 'done', s['state'])
shot('10-played-back-1440')
lr.cmd(a='bandStop', wait=0.5)
run('do guide press notNow', 'wait 1600')
g = guide()
check('the finished line', g['finished'], g['finishedTitle'])
shot('11-finished-1440')
shot('11-finished-1240', (1240, 660))
run('size 1440 900')

# 5. Skip: the confirm in place, then "skipped"; a second launch shows nothing
run('do guide open', 'wait 300', 'do guide skip', 'wait 200')
shot('12-skip-confirm-1440')
run('do guide confirm', 'wait 300')
check('Skip writes "skipped"', flag() == 'skipped', flag())
lr.stop(); start()
check('a skipped guide does not open at the next launch', not guide()['open'])
lr.stop()

# 6. Done writes "finished"; a band with players and no flag: nothing, "notNeeded" written
lr.fixture_band(lr.MADE_UP_BAND, first_run=True)
start()
check('a band with players and no flag: no guide', not guide()['open'])
check('... and "notNeeded" is written', flag() == 'notNeeded', flag())
lr.stop()

# 7. Blocked forms: the Mac refusing the microphone (as a test copy can pretend), at both sizes
lr.own_band(first_run=True)
start({'LIVEROOM_TEST_MICROPHONE': 'refused'})
run('do tab stage', 'wait 600')
g = guide(); s = shown(g)
check('microphone refused: Interface is blocked', s['kind'] == 'interface' and s['state'] == 'blocked', (s['title'], s['state']))
check('... and says to quit and open again (G10 not established)', 'quit Live Room and open it again' in s['line'], s['line'])
shot('13-blocked-microphone-1440')
shot('13-blocked-microphone-1240', (1240, 660))
lr.stop()

print('\n%d failed' % len(fails) if fails else '\nall passed')
sys.exit(1 if fails else 0)

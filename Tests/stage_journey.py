# The whole way, with the real plugins: the room, a player's gear, their plugin in Live Room's window, another player's, and
# back (Design/03-stage.md revisions S and T). A silent test copy of the band with its own data folder (Tests/lr.py), never
# the real app; nothing is recorded and no sound is played. The pieces have tests of their own: Tests/stage_gear.py (Gear),
# Tests/stage_screen.py (the screen, with a placeholder), Tests/plugin_screen.py (the plugin's view). This one holds them together.
# The files the plugins share with every other program on this Mac are compared before and after, and only read.
#   python3 Tests/stage_journey.py [picture folder]      the pictures show makers' names: keep them out of git
import glob, json, os, shutil, subprocess, sys, time
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import lr

SHOTS = sys.argv[1] if len(sys.argv) > 1 else lr.REPO + '/build-art/handoff/journey'
DRIVE = lr.WORK + '/drive-stagejourney'
NEW_ROOM = lr.REPO + '/build-art/still-catalogue'
fails = []
def check(what, ok, detail=''):
    print(('ok    ' if ok else 'FAIL  ') + what + ((' | %s' % (detail,)) if detail != '' and not ok else '')); sys.stdout.flush()
    if not ok: fails.append(what)
def run(*lines, timeout=90):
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
def screen():
    f = DRIVE + '/out.json'
    if os.path.exists(f): os.remove(f)
    run('do stagetab dump ' + f); return json.load(open(f))['screen']
def do(line, wait=900): return run('do stagetab ' + line, 'wait %d' % wait)
def shot(name, plugin=False):
    f = '%s/%s.png' % (SHOTS, name)
    run(('do stagetab screen plugin windowshot ' if plugin else 'shot ') + f, 'wait 400')   # (a plugin's own view is only in the picture the system makes)
def live(wanted, seconds=8):
    end = time.time() + seconds
    while True:
        s = screen()
        if bool(s['plugin'].get('live')) == wanted or time.time() > end: return s
        time.sleep(0.2)
def rigs(): return {r['id']: r for m in lr.get('/state')['members'] for r in m['rig']}
def shared():
    home = os.path.expanduser('~/Library/')
    files = glob.glob(home + 'Application Support/Neural DSP/*/*.settings') + [home + 'Application Support/Toontrack/Superior3/' + n for n in ('DefaultProject', 'BoxState')]
    return {os.path.basename(f): open(f, 'rb').read() for f in files if os.path.exists(f)}

if '<true/>' in subprocess.run('ioreg -n Root -d1 -a | grep -A1 CGSSessionScreenIsLocked', shell=True, capture_output=True, text=True).stdout:
    print('      (the screen is locked: the pictures may not show what the plugins draw)')
os.makedirs(SHOTS, exist_ok=True)
lr.made_up_band()
shutil.rmtree(DRIVE, ignore_errors=True); os.makedirs(DRIVE)
os.environ['LIVEROOM_STUDIO_TEST'] = DRIVE
os.environ.pop('LIVEROOM_PLUGIN_PLACEHOLDER', None)
if os.path.exists(NEW_ROOM + '/stage.json'): os.environ.setdefault('LIVEROOM_STAGE_ART', NEW_ROOM)   # (never a picture of the older room)
before = shared()
lr.start(wait_for_kit=False); time.sleep(3)
try:
    for _ in range(180):
        if all(not r.get('loading') for r in rigs().values()): break
        time.sleep(0.5)
    run('do tab stage', 'size 1440 900', 'wait 2500')
    players = [(m['name'], next((r for r in m['rig'] if r['live'] and r.get('plugin')), None)) for m in lr.get('/state')['members']]
    players = [(name, r) for name, r in players if r]
    print('      the band: %s' % [(n, r['plugin']) for n, r in players])
    check('it begins in the live room', not screen()['open']); shot('00-room')
    for i, (name, r) in enumerate(players):
        print('== %s, %s' % (name, r['plugin']))
        do('select %d' % r['id']); s = screen()
        check('a click on %s: their gear, no plugin in the window' % name, s['view'] == 'gear' and s['arrived'] and not s['plugin'].get('live'), (s['view'], s['plugin'])); shot('%d1-gear' % (i + 1))
        do('screen gear press open', 300); s = live(True)
        check('Open plugin: the real %s is in the window' % r['plugin'], s['view'] == 'sound' and s['plugin'].get('live') and not s['plugin'].get('placeholder'), s['plugin'])
        print('      tall: %r' % s.get('tall')); time.sleep(1.5); shot('%d2-sound' % (i + 1), True)
        do('screen press back', 300); s = live(False)
        check('Gear: the plugin is out of the window, the gear is back', s['view'] == 'gear' and not s['plugin'].get('live'), (s['view'], s['plugin'])); shot('%d3-gear-again' % (i + 1))
        do('screen press back', 1200); check('Live room: back', not screen()['open'])
    print('== straight to the plugin, and from player to player')
    do('activate %d' % players[0][1]['id'], 300); s = live(True)
    check('a double-click: straight to the plugin', s['view'] == 'sound' and s['plugin'].get('live'), s['plugin'])
    for name, r in players[1:]:
        do('screen thin %d' % next(m['id'] for m in lr.get('/state')['members'] if m['name'] == name), 1200); s = live(True)
        check('the strip: %s, still Sound' % name, s['view'] == 'sound' and s['shown'] == r['id'] and s['plugin'].get('live'), (s['view'], s['shown'], s['plugin']))
    do('key escape', 900); check('Escape from the plugin: the gear (one level up, U2)', screen()['view'] == 'gear' and screen()['open'], screen()['view'])
    do('key escape', 1200); s = screen()
    check('Escape again: the live room, no plugin left in the window', not s['open'] and not s['plugin'].get('live'), s['plugin']); shot('90-room-again')
finally:
    lr.stop()
time.sleep(1); after = shared()
check('the files the plugins share with other programs are as they were', before == after, [n for n in before if before[n] != after.get(n)])
print('%d failed' % len(fails)); sys.exit(1 if fails else 0)

# The whole way, with the real plugins, on the player tabs (Design/10-player-tabs.md; rewritten in docs/stage-tabs-plan.md
# c1): the Band tab it opens on, the Main mix, a player's tab, their Plugins page with the plugin in Live Room's window, another player's, and back.
# A silent test copy of a made-up band with its own data folder (Tests/lr.py), never the real app; nothing is recorded and
# no sound is played. The pieces have tests of their own: Tests/stage_tabs.py (the tabs, with a placeholder),
# Tests/plugin_screen.py (the plugin's view). This one holds them together. Skipped without the tests' plugin scan.
# The files the plugins share with every other program on this Mac are compared before and after, and only read.
#   python3 Tests/stage_journey.py [picture folder]      the pictures show makers' names: keep them out of git
import glob, json, os, shutil, subprocess, sys, time
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import lr

SHOTS = sys.argv[1] if len(sys.argv) > 1 else lr.REPO + '/build-art/handoff/journey'
DRIVE = lr.WORK + '/drive-stagejourney'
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
lr.made_up_band(drums=True, real_plugins=True, guitar='Tone King Imperial MKII X', bass='Darkglass Ultimate')
shutil.rmtree(DRIVE, ignore_errors=True); os.makedirs(DRIVE)
os.environ['LIVEROOM_STUDIO_TEST'] = DRIVE
os.environ.pop('LIVEROOM_PLUGIN_PLACEHOLDER', None)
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
    def tabs():
        f = DRIVE + '/tabs.json'
        if os.path.exists(f): os.remove(f)
        run('do stagetab dump ' + f); return json.load(open(f))
    d = tabs()
    check('it begins on the Band tab (the cards of every player), no plugin in the window', d['tab'] == 'band' and not d['screen']['plugin'].get('live'), (d['tab'], d['screen']['plugin'])); shot('00-band')
    for i, (name, r) in enumerate(players):
        print('== %s, %s' % (name, r['plugin']))
        owner = next(m['id'] for m in lr.get('/state')['members'] if m['name'] == name)
        do('tab %d' % owner); do('section input', 300); d = tabs()   # (a tab opens on the page last shown: Input asked for here)
        check('%s\'s tab: on Input, no plugin in the window' % name, d['tab'] == owner and d['section'] == 'input' and not d['screen']['plugin'].get('live'), (d['tab'], d['section'], d['screen']['plugin'])); shot('%d1-input' % (i + 1))
        do('section plugins', 300); s = live(True)
        check('Plugins: the real %s is in the window' % r['plugin'], s['plugin'].get('live') and not s['plugin'].get('placeholder'), s['plugin'])
        print('      tall: %r' % s.get('tall')); time.sleep(1.5); shot('%d2-plugin' % (i + 1), True)
        do('section mix', 300); s = live(False)
        check('Mix: the plugin is out of the window', not s['plugin'].get('live'), s['plugin']); shot('%d3-mix' % (i + 1))
    print('== from player to player on Plugins')
    first = next(m['id'] for m in lr.get('/state')['members'] if m['name'] == players[0][0])
    do('tab %d' % first, 300); do('section plugins', 300); s = live(True)
    check('back on the first player\'s Plugins: the plugin in the window', s['plugin'].get('live'), s['plugin'])
    for name, r in players[1:]:
        do('tab %d' % next(m['id'] for m in lr.get('/state')['members'] if m['name'] == name), 1200); s = live(True)
        check('%s\'s tab: still Plugins, their plugin live' % name, tabs()['section'] == 'plugins' and s['shown'] == r['id'] and s['plugin'].get('live'), (s['shown'], s['plugin']))
    do('tab main', 1200); s = screen()
    check('the Main mix: no plugin left in the window', not s['plugin'].get('live'), s['plugin']); shot('90-main-mix-again')
finally:
    lr.stop()
time.sleep(1); after = shared()
check('the files the plugins share with other programs are as they were', before == after, [n for n in before if before[n] != after.get(n)])
print('%d failed' % len(fails)); sys.exit(1 if fails else 0)

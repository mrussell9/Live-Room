# The plugins' own settings files, which every program on this Mac shares, around each thing Live Room does with a
# plugin's view (Source/PluginScreen.h, Source/PluginEditors.h). Neural DSP keeps the size of its window in
#   ~/Library/Application Support/Neural DSP/<plugin>/plugin.settings   (pluginWindowSize="x y w h")
# and Superior Drummer its Scale and Size in ~/Library/Preferences/com.toontrack.superior3.plist. Live Room fits a
# plugin to the space it has, so the plugin is another size here than in its own window; the rule is that these
# files are as they were whenever no plugin is showing, and after Live Room has gone, however it went.
#
# What happened on 2026-12-10, 21:46: one run of Tests/plugin_screen.py left pluginWindowSize at the fitted size
# (966 738, 967 738) in Tone King's, Nolly's and Darkglass's plugin.settings. The cause: a kept editor was taken
# out of its window when it was let go, before PluginEditors gave it its first size back; a Neural DSP plugin
# remembers the size its view had when it left a window. Now an editor is never taken out of its window except to
# be deleted, and it gets its first size back first. The files were put back from a copy made that evening.
#
# The files are only read here, with one exception: if a step leaves one changed at the end, it is written back
# as it was read at the start, and the test fails saying so.
#   python3 Tests/plugin_files.py [--only steps,quit,crash]
# A silent test copy with its own data folder; never the real app, no input, nothing heard.
import glob, json, os, plistlib, re, shutil, signal, subprocess, sys, time, urllib.request, urllib.error
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import lr

def option(name, default):
    return sys.argv[sys.argv.index(name) + 1] if name in sys.argv else default
PARTS = option('--only', 'steps,quit,crash').split(',')
DRIVE = lr.WORK + '/drive-pluginfiles'
HOME = os.path.expanduser('~')
EMPTY = '''<?xml version="1.0" encoding="UTF-8"?>

<LiveRoom masterDb="0.0" directInputs="1" mainOutput="1000" outputCodes="1" bpm="120.0" beatsPerBar="4"
          click="0" velocityForm="3" currentScene="-1" recordStems="1" studioColourBy="0" studioColourScheme="0" anyPlugin="0"/>
'''
TK, NO, DG, SD = 'Tone King Imperial MKII X', 'Archetype Nolly X', 'Darkglass Ultimate', 'Superior Drummer 3'
BAND = [('Guitar', TK), ('Guitar', NO), ('Bass', DG), ('Drums', SD)]

fails = []
def check(what, ok, detail=''):
    print(('  ok    ' if ok else '  FAIL  ') + what + ((' | %s' % (detail,)) if detail != '' else '')); sys.stdout.flush()
    if not ok: fails.append(what)
def say(text=''): print(text); sys.stdout.flush()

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
def do(line, wait=400): return run('do stagetab ' + line, 'wait %d' % wait)
def plug():
    f = DRIVE + '/dump.json'
    if os.path.exists(f): os.remove(f)
    do('dump ' + f, 50); return json.load(open(f))['screen']['plugin']
def live(wanted=True, seconds=8.0):
    end = time.time() + seconds
    while True:
        p = plug()
        if bool(p.get('live')) == wanted or time.time() > end: return p
        time.sleep(0.15)
def rigs(): return {r['id']: r for m in lr.get('/state')['members'] for r in m['rig']}
def settle(n=240):
    for _ in range(n):
        time.sleep(0.5)
        try:
            if all(not r.get('loading') for r in rigs().values()): return
        except Exception: pass
def alive(pid): return subprocess.run(['ps', '-o', 'stat=', '-p', str(pid)], capture_output=True, text=True).stdout.strip()[:1] not in ('', 'Z')
def others():
    out = subprocess.run('ps -axo pid,command | grep "MacOS/Live Room" | grep -v grep | grep build-drums', shell=True, capture_output=True, text=True).stdout
    return [l.split()[0] for l in out.splitlines()]
def start():
    """a copy of somebody else's may be running between two of ours: waited for, never stopped"""
    for _ in range(600):
        if not others(): break
        time.sleep(1)
    os.environ['LIVEROOM_STUDIO_TEST'] = DRIVE
    os.environ.pop('LIVEROOM_EMBED_TRIAL', None); os.environ.pop('LIVEROOM_PLUGIN_PLACEHOLDER', None)
    pid = lr.start(wait_for_kit=False); time.sleep(2); settle(); return pid

# ---- the files ------------------------------------------------------------------------------------------------
NEURAL = sorted(glob.glob(HOME + '/Library/Application Support/Neural DSP/*/*.settings'))
PLISTS = [HOME + '/Library/Preferences/com.toontrack.superior3.plist', HOME + '/Library/Preferences/com.toontrack.common.plist']
TOON = [HOME + '/Library/Application Support/Toontrack/Superior3/' + n for n in ('DefaultProject', 'BoxState')]
FILES = [f for f in NEURAL + PLISTS + TOON if os.path.exists(f)]
def read(): return {f: open(f, 'rb').read() for f in FILES}
def meaning(f, data):
    """what a file says, so that a plist rewritten with the same content does not count as changed"""
    if f.endswith('.plist'):
        try: return plistlib.loads(data)
        except Exception: return data
    return data
def short(f): return f.replace(HOME + '/Library/', '')
def differences(before, now):
    out = []
    for f in FILES:
        a, b = meaning(f, before[f]), meaning(f, now.get(f, b''))
        if a == b: continue
        if isinstance(a, dict) and isinstance(b, dict):
            keys = sorted(k for k in set(a) | set(b) if a.get(k) != b.get(k))
            out.append('%s: %s' % (short(f), ', '.join('%s %r -> %r' % (k, a.get(k), b.get(k)) for k in keys)))
        else:
            size = lambda d: (re.search(rb'pluginWindowSize="([^"]*)"', d) or [None, b'?'])[1].decode()
            rest = re.sub(rb'pluginWindowSize="[^"]*"', b'', before[f]) != re.sub(rb'pluginWindowSize="[^"]*"', b'', now.get(f, b''))
            out.append('%s: pluginWindowSize %s -> %s%s' % (short(f), size(before[f]), size(now.get(f, b'')), ' AND MORE' if rest else ''))
    return out
START = read()
def same(what, shown=False):
    """shown: a plugin's view is in Live Room's window at this moment. Nothing may differ then either; if a plugin
    writes the size it has here while it shows, that is said, and what counts is that it is put back (the next
    step with no plugin showing)."""
    d = differences(START, read())
    check(what + ': the %d files are as they were' % len(FILES), not d, d)
    return not d

say('%d files watched: %s' % (len(FILES), ', '.join(short(f) for f in FILES)))
f = lr.WORK + '/empty_session.xml'; os.makedirs(lr.WORK, exist_ok=True); open(f, 'w', encoding='utf-8').write(EMPTY)
lr.fixture_band(f)
shutil.rmtree(DRIVE, ignore_errors=True); os.makedirs(DRIVE)
pid = start()
try:
    ids = []
    for kind, plugin in BAND:
        had = set(rigs())
        lr.cmd(a='addMember', type=kind, wait=0.3)
        for _ in range(40):
            new = [i for i in rigs() if i not in had]
            if new: break
            time.sleep(0.25)
        lr.cmd(a='plugin', id=new[0], name=plugin, wait=0.5); lr.cmd(a='input', id=new[0], ch=-1, wait=0.2); ids.append(new[0])
    settle()
    G1, G2, B, D = ids
    check('the band: four players, each with a plugin running', all(r.get('plugin') and not r.get('error') for r in rigs().values()) and len(rigs()) == 4, {i: r.get('plugin') for i, r in rigs().items()})
    run('do tab stage', 'size 1440 900', 'wait 600')
    same('the plugins loaded, no view made')

    if 'steps' in PARTS:
        say('\n== each step, with the files read after it')
        for name, i in (('Tone King', G1), ('Nolly', G2), ('Darkglass', B), ('Superior Drummer', D)):
            do('activate %d' % i, 200); p = live(); time.sleep(1.0)
            same('%s opened, fitted to %dx%d' % (name, p['bounds']['w'], p['bounds']['h']), shown=True)
        do('activate %d' % G1, 200); live()
        for w, h in ((1240, 660), (1920, 1080), (1440, 900)):
            run('size %d %d' % (w, h), 'wait 300'); p = live(seconds=5); time.sleep(0.8)
            same('the window made %d x %d, Tone King now %dx%d' % (w, h, p['bounds']['w'], p['bounds']['h']), shown=True)
        for i in (G2, B, D, G1, G2, G1):
            do('activate %d' % i, 150); live()
        time.sleep(0.8); same('switched between the four players six times', shown=True)
        lr.cmd(a='window', id=G1, wait=0.2)   # (a phone's "window" does nothing while it shows: the header's button is the way)
        do('screen press window', 1500); time.sleep(1.0)
        same('Tone King popped out into its own window', shown=True)
        lr.cmd(a='windowClose', id=G1, wait=1.2); live(); time.sleep(0.8)
        same('...that window closed, the plugin back in Live Room', shown=True)
        do('activate %d' % D, 200); live(); do('screen press window', 1500); time.sleep(1.0)
        same('Superior Drummer popped out', shown=True)
        lr.cmd(a='windowClose', id=D, wait=1.2); live(); time.sleep(0.8)
        lr.cmd(a='plugin', id=G2, name=TK, wait=0.5); settle(); do('activate %d' % G2, 200); live(); time.sleep(0.8)
        same('another plugin chosen for a player whose view was kept', shown=True)
        lr.cmd(a='plugin', id=G2, name='', wait=1.0)
        same('No plugin for that player')
        lr.cmd(a='plugin', id=G2, name=NO, wait=0.5); settle()
        do('select none', 800)
        same('back in the whole room, the views kept hidden')
        run('do tab mixer', 'wait 500'); same('another tab')
        run('do tab stage', 'wait 400')

    if 'quit' in PARTS:
        say('\n== quitting with a plugin showing and others kept')
        for i in (G2, B, D, G1):
            do('activate %d' % i, 150); live()
        time.sleep(0.8); shown = differences(START, read())
        say('        while Tone King shows, before quitting: %s' % (shown or 'the files are as they were'))
        lr.stop(); time.sleep(1.5)
        check('the copy has gone', not alive(pid))
        same('after Live Room quit with Tone King showing and three views kept')

    if 'crash' in PARTS:
        say('\n== a crash (the copy killed outright) with a plugin showing and others kept')
        if alive(pid): lr.stop(); time.sleep(1.5)
        pid = start()
        run('do tab stage', 'size 1440 900', 'wait 600')
        for i in (G2, B, D, G1):
            do('activate %d' % i, 150); live()
        run('size 1240 660', 'wait 300'); live(seconds=5); time.sleep(1.0)
        shown = differences(START, read())
        say('        while Tone King shows at another size, before the kill: %s' % (shown or 'the files are as they were'))
        os.kill(pid, signal.SIGKILL); time.sleep(2.0)
        check('the copy has gone', not alive(pid))
        left = differences(START, read())
        check('after the kill: the files are as they were', not left, left)
        if left: say('        LEFT CHANGED BY A CRASH: %s' % left)
        pid = start()
        run('do tab stage', 'wait 600'); do('activate %d' % G1, 200); p = live(); time.sleep(0.8)
        check('started again after the kill: the plugins load and Tone King shows', p['live'], p.get('state'))
        do('select none', 600)
finally:
    lr.stop()

time.sleep(1.5)
end = differences(START, read())
check('at the end: the %d files are as they were at the start' % len(FILES), not end, end)
if end:
    # put back as read at the start (only files whose meaning changed), and said loudly
    now = read()
    for f in FILES:
        if meaning(f, START[f]) != meaning(f, now[f]):
            open(f, 'wb').write(START[f]); say('   PUT BACK as it was at the start: %s' % short(f))
print('\nall passed' if not fails else '\n%d FAILED:\n  %s' % (len(fails), '\n  '.join(fails)))
sys.exit(1 if fails else 0)

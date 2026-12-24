# Helpers for the checks in this folder. They start a TEST COPY of Live Room (its own data folder, silent, on
# 127.0.0.1 from port 8751) and drive it over HTTP. They never touch the real app (port 8750) or its data
# folder, which is not read at all (a guard below refuses it). A copy is stopped by its own process id, never by name.
import json, os, re, shutil, signal, struct, subprocess, sys, tempfile, time, array, math, urllib.request, xml.etree.ElementTree as ET

REPO = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
WIN = sys.platform == 'win32'   # (Windows: docs/windows-port-plan.md 6.1; every Windows form below is behind this, the Mac's lines are as they were)
if WIN:
    APP = os.environ.get('LIVEROOM_TEST_APP', REPO + '/build-drums/LiveRoom_artefacts/Release/Live Room.exe')
    ROOT = os.path.join(tempfile.gettempdir(), 'liveroom-tests')
else:
    APP = os.environ.get('LIVEROOM_TEST_APP', REPO + '/build-drums/LiveRoom_artefacts/Release/Live Room.app/Contents/MacOS/Live Room')
    ROOT = os.path.join(os.environ.get('TMPDIR', '/tmp'), 'liveroom-tests')
# Each run of a check has a folder of its own (ROOT/run-<process id>): its data folder, pid, port, driver folders. Two checks run
# by two sessions at once (taking turns on the copy, _take_slot) never write into each other's band. LIVEROOM_TEST_DIR, if set,
# is used as it is. What is kept between runs (the plugin scan) stays in ROOT.
WORK = os.environ.get('LIVEROOM_TEST_DIR') or os.path.join(ROOT, 'run-%d' % os.getpid())
DATA = WORK + '/data'
_procs = {}   # (Windows) the Popen objects of the copies started here, by process id: a copy is closed and waited for through them
# The band's own data folder is never read (owner, 2026-12-14). Only this guard names it: anything that opens or copies a
# path under it is refused.
import builtins
_BAND_FOLDER = os.path.realpath(os.path.join(os.environ.get('APPDATA', ''), 'LiveRoom') if WIN else os.path.expanduser('~/Library/Application Support/LiveRoom'))   # (Windows: the real app's folder there, %APPDATA%\LiveRoom)
def _guard(path):
    try: p = os.path.realpath(os.fspath(path))
    except (TypeError, ValueError): return
    if p == _BAND_FOLDER or p.startswith(_BAND_FOLDER + os.sep):
        raise PermissionError('Tests may not read the band\'s data folder (%s): make a band with lr.own_band() or lr.fixture_band()' % path)
_open = builtins.open
def _guarded_open(file, *a, **k):
    if not isinstance(file, int): _guard(file)
    return _open(file, *a, **k)
builtins.open = _guarded_open
for _name in ('copy', 'copy2', 'copyfile', 'copytree', 'move'):
    def _wrap(f):
        def g(src, dst, *a, **k): _guard(src); _guard(dst); return f(src, dst, *a, **k)
        return g
    setattr(shutil, _name, _wrap(getattr(shutil, _name)))
SR = 48000
BASE = None
DRUMS = None

def fresh_band():
    """REFUSED (owner, 2026-12-14: no test reads anything from the band's own data folder). It used to copy the real band's
    session, plugin list, audio settings and levels. Prints why and stops the check with exit code 77 (skipped), before
    a test copy is started. A check that wants a band makes its own: lr.made_up_band(), lr.own_band() or lr.fixture_band(<file in Tests/fixtures>)."""
    print('SKIPPED: this check begins with lr.fresh_band(), which copied the real band (its session, plugins, audio settings and\n'
          'levels) and no longer does: no test may read the band\'s data folder. It needs a band of its own, built with\n'
          'lr.made_up_band() (the made-up three-player band; drum_band() and plugin_band() for real plugins from the tests\' own\n'
          'scan), lr.own_band() (EMPTY: no players, which it adds with the phone\'s commands) or lr.fixture_band(<fixture>). Not run.')
    sys.exit(SKIPPED)

SKIPPED = 77

def _plugin_cache(): return ROOT + '/plugin-cache'

def real_plugins_cached(): return os.path.exists(_plugin_cache() + '/plugins.xml')

def need_real_plugins():
    """for a check that loads the third-party plugins on this Mac (Neural DSP, Superior Drummer...): stops it, exit code 77,
    with a clear line, unless the Mac's plugins have been scanned into the tests' own cache (python3 Tests/lr.py scan-plugins).
    Nothing is ever taken from the band's folder."""
    if not real_plugins_cached():
        print('needs real plugins: skipped. Scan them once into the tests\' own folder (%s) with: python3 Tests/lr.py scan-plugins' % _plugin_cache())
        sys.exit(SKIPPED)

def plugins_into(path, real=False):
    """puts a plugin list in the data folder `path`, so the copy scans nothing when it starts: NO_PLUGINS, or with real=True
    the Mac's plugins from the tests' own cache (skips the check, as need_real_plugins does, if there is none)"""
    if real:
        need_real_plugins()
        for name in ('plugins.xml', 'audio-units-scanned'):
            if os.path.exists(_plugin_cache() + '/' + name): shutil.copy(_plugin_cache() + '/' + name, path + '/' + name)
    else:
        open(path + '/plugins.xml', 'w', encoding='utf-8').write(NO_PLUGINS)
        open(path + '/audio-units-scanned', 'w', encoding='utf-8').write('Audio Units have been looked for.')

def need_full_speed():
    """for a check that times work against a fixed window (amp_cost, amp_engine: the reference work 5 to 50 us a piece of 64):
    stops it, exit code 77, with a clear line, while this Mac is in Low Power Mode, which runs every thread but the audio
    thread's at about half speed (docs/nam-plan.md 5d 15b: it measured 52 us here with it on, 27 us with it off). The window
    is a sane guard on a Mac at full speed; widening it would hide a slow Mac. Rerun on mains with Low Power Mode off."""
    if sys.platform != 'darwin': return
    out = subprocess.run(['pmset', '-g'], capture_output=True, text=True).stdout
    if re.search(r'lowpowermode\s+1', out):
        print('SKIPPED: this Mac is in Low Power Mode (about half speed): the timing windows of this check are for full speed. '
              'Plug in and turn Low Power Mode off (System Settings > Battery), then run it again. Not run.')
        sys.exit(SKIPPED)

def scan_plugins(timeout=1800):
    """looks for this Mac's plugins once, with a test copy of its own data folder (WORK/plugin-scan), and keeps the list
    in the tests' cache. Slow (it opens every plugin); run by hand, never by a check."""
    assert os.path.exists(APP), 'build it first: cmake --build build-drums'
    d = WORK + '/plugin-scan'; shutil.rmtree(d, ignore_errors=True); os.makedirs(d)
    env = dict(os.environ, LIVEROOM_STUDIO_SILENT='1', LIVEROOM_TEST_STAND_IN='1', LIVEROOM_TEST_NO_MIDI='1', LIVEROOM_DATA_DIR=d)
    _take_slot(); refuse_if_another_copy()
    p = subprocess.Popen([APP], env=env, stdout=subprocess.DEVNULL, stderr=subprocess.STDOUT)
    try:
        for _ in range(timeout):
            time.sleep(1)
            if p.poll() is not None: raise RuntimeError('the copy quit while scanning')
            if os.path.exists(d + '/plugins.xml') and os.path.exists(d + '/audio-units-scanned'): break
        else: raise RuntimeError('the scan did not finish')
    finally: _halt(p.pid)
    os.makedirs(_plugin_cache(), exist_ok=True)
    for name in ('plugins.xml', 'audio-units-scanned'): shutil.copy(d + '/' + name, _plugin_cache() + '/' + name)
    print('scanned: %s' % _plugin_cache())

def apple_effects_into(path):
    """for a check of the Studio's effects (Apple's own Audio Units, AUDelay, AUParametricEQ...): the plugin list in the
    data folder `path` becomes NO_PLUGINS plus the Apple Audio Units found in the tests' own scan, and nothing else (no
    third-party plugin is offered). Skips the check (exit 77) without the scan: python3 Tests/lr.py scan-plugins."""
    need_real_plugins()
    cached = open(_plugin_cache() + '/plugins.xml', encoding='utf-8').read()
    apple = [e for e in re.findall(r'<PLUGIN [^>]*/>', cached) if 'format="AudioUnit"' in e and 'manufacturer="Apple"' in e]
    if not apple:
        print('needs Apple Audio Units: skipped. None in the tests\' own plugin scan (%s)' % _plugin_cache())
        sys.exit(SKIPPED)
    text = open(path + '/plugins.xml', encoding='utf-8').read().replace('</KNOWNPLUGINS>', '\n'.join(apple) + '\n</KNOWNPLUGINS>')
    open(path + '/plugins.xml', 'w', encoding='utf-8').write(text)

def fixture_band(session_file, real_plugins=False, apple_effects=False, first_run=False):
    """a new data folder holding the given session.xml (a fixture in Tests/fixtures) and the made-up plugin list NO_PLUGINS
    (nothing is scanned), no audio.xml (the copy opens whatever the Mac offers, muted). Nothing of the real band's is read.
    real_plugins=True: the check needs the Mac's third-party plugins, from the tests' own scan (need_real_plugins).
    apple_effects=True: NO_PLUGINS plus Apple's own Audio Units from that scan (the Studio's effects checks; skipped without it)."""
    shutil.rmtree(DATA, ignore_errors=True); os.makedirs(DATA)
    plugins_into(DATA, real=real_plugins)
    if apple_effects and not real_plugins: apple_effects_into(DATA)
    shutil.copy(session_file, DATA + '/session.xml')
    if not first_run: no_guide(DATA)   # (the setup guide never opens: first_run=True for the guide's own checks)

MADE_UP_BAND = REPO + '/Tests/fixtures/made_up_band.xml'

def made_up_band(drums=False, real_plugins=False, guitar=None, bass=None):
    """the made-up band of Tests/fixtures/made_up_band.xml in a new data folder, for the checks that once copied the real
    band: Mason on drums, Yash singing (his player is the microphone) with an electric (live, built-in amp) and an acoustic,
    John on bass (built-in amp). Nothing of the real band's is read.
    drums=True: Mason's kit is Superior Drummer 3. guitar / bass: the name of a plugin for Yash's electric / John's bass
    in place of the built-in amp (as 'Archetype Nolly X', 'Darkglass Ultimate'). Each from the tests' own plugin scan
    (python3 Tests/lr.py scan-plugins): the check is skipped (exit 77) without it, or if the plugin is not in it.
    real_plugins=True: the Mac's plugins from that scan as the plugin list (for a check that picks others); otherwise
    NO_PLUGINS, and the kit has no plugin."""
    fixture_band(MADE_UP_BAND, real_plugins=drums or real_plugins or bool(guitar) or bool(bass))
    known = open(DATA + '/plugins.xml', encoding='utf-8').read()
    def described(name, instrument):
        found = [p for p in re.findall(r'<PLUGIN [^>]*/>', known) if ('name="%s' % name) in p and ('isInstrument="1"' in p) == instrument]
        found.sort(key=lambda p: 'format="VST3"' not in p)   # (the VST3, where there is one, as the band's own)
        if not found:
            print('needs real plugins: skipped. %s is not in the tests\' own plugin scan (%s)' % (name, _plugin_cache()))
            sys.exit(SKIPPED)
        return found[0]
    text = session_text()
    if drums: text = text.replace('<!-- DRUMMER-PLUGIN -->', described('Superior Drummer', True))
    for uid, name in (('made-up-yash-electric', guitar), ('made-up-john', bass)):
        if name:
            text = re.sub(r'(uid="%s">\s*)<PLUGIN [^>]*/>' % uid, lambda m: m.group(1) + described(name, False), text)
    write_session(text)

def drum_band():
    """made_up_band(drums=True): Mason's kit on Superior Drummer 3 (skipped without it in the tests' own scan)"""
    made_up_band(drums=True)

def plugin_band():
    """the made-up band on third-party plugins, as the checks of choosing and switching plugins were written against:
    Superior Drummer 3, Tone King Imperial MKII X on Yash's electric, Darkglass Ultimate on John's bass, and the Mac's
    plugins (Archetype Nolly X among them) to choose from; all from the tests' own scan (skipped without it)"""
    made_up_band(drums=True, real_plugins=True, guitar='Tone King Imperial MKII X', bass='Darkglass Ultimate')

# A band of the check's own, nothing of the real band's (owner, 2026-12-12: "made-up only"). EMPTY is a band with no
# players: a check adds its own. NO_PLUGINS is a plugin list that is not empty, with the note that Audio Units have been
# looked for: with these the copy looks for no plugin on this Mac when it starts (an empty list makes it look through
# all of them). The one entry is no plugin at all; the built-in amp is not in this list and is offered all the same.
EMPTY = '''<?xml version="1.0" encoding="UTF-8"?>

<LiveRoom masterDb="0.0" directInputs="1" mainOutput="1000" outputCodes="1" bpm="120.0" beatsPerBar="4"
          click="0" velocityForm="3" currentScene="-1" recordStems="1" studioColourBy="0" studioColourScheme="0" anyPlugin="0"/>
'''
NO_PLUGINS = '''<?xml version="1.0" encoding="UTF-8"?>

<KNOWNPLUGINS>
  <PLUGIN name="No plugin (Tests/lr.py own_band)" format="VST3" category="Fx" manufacturer="Tests" version="1"
          file="/nowhere/own_band.vst3" uniqueId="1" isInstrument="0" fileTime="0" infoUpdateTime="0" numInputs="2"
          numOutputs="2" isShell="0" hasARAExtension="0" uid="1"/>
</KNOWNPLUGINS>
'''

def own_band(path=None, session=EMPTY, first_run=False):
    """a new data folder (the test copy's own, DATA, unless another is given) that holds NO_PLUGINS, so nothing is
    scanned, and `session` as its band (EMPTY: no players; None: no band file at all). Nothing of the real band's is
    read: not its band, plugin list, audio settings or levels. The copy opens whatever device the Mac offers, muted."""
    path = path or DATA
    shutil.rmtree(path, ignore_errors=True); os.makedirs(path)
    open(path + '/plugins.xml', 'w', encoding='utf-8').write(NO_PLUGINS)
    open(path + '/audio-units-scanned', 'w', encoding='utf-8').write('Audio Units have been looked for.')
    if session is not None: open(path + '/session.xml', 'w', encoding='utf-8').write(session)
    if not first_run: no_guide(path)   # (the setup guide never opens: first_run=True for the guide's own checks)

def session_text():
    if WIN:   # (Windows: while the copy puts a newly saved band file in the old one's place, a reader is refused for a moment
              #  ("Permission denied"; met in Tests/mixer_pan.py, 2026-12-15). Asked again for up to a second, then as below.)
        for _ in range(20):
            try: return open(DATA + '/session.xml', encoding='utf-8').read()
            except PermissionError: time.sleep(0.05)
    return open(DATA + '/session.xml', encoding='utf-8').read()
def write_session(text): open(DATA + '/session.xml', 'w', encoding='utf-8').write(text)

def _halt(pid):
    """stops one copy by its process id (and only it), waiting until it has gone"""
    if WIN: return _halt_windows(pid)
    try: os.kill(pid, signal.SIGTERM)
    except ProcessLookupError: return
    for _ in range(40):
        time.sleep(0.25)
        try:
            if os.waitpid(pid, os.WNOHANG)[0] == pid: return
        except ChildProcessError: pass
        try: os.kill(pid, 0)
        except ProcessLookupError: return
    try: os.kill(pid, signal.SIGKILL)
    except ProcessLookupError: pass

def _halt_windows(pid):
    """Windows: asks the copy to close (taskkill without /F posts its window a close, as the close button does, so it saves),
    waits for it through its Popen object, then ends it by its id. Never by name."""
    p = _procs.get(pid)
    def gone():
        if p is not None: return p.poll() is not None
        return (',"%d",' % pid) not in subprocess.run(['tasklist', '/FI', 'PID eq %d' % pid, '/NH', '/FO', 'CSV'], capture_output=True, text=True).stdout
    if gone(): return
    subprocess.run(['taskkill', '/PID', str(pid)], capture_output=True)
    for _ in range(40):
        time.sleep(0.25)
        if gone(): return
    if p is not None: p.kill(); p.wait()
    else: subprocess.run(['taskkill', '/F', '/PID', str(pid)], capture_output=True)

def _listening_port(pid):
    """the 127.0.0.1 port this process listens on, or None"""
    if WIN:
        out = subprocess.run(['netstat', '-ano', '-p', 'TCP'], capture_output=True, text=True).stdout
        for line in out.splitlines():
            m = re.match(r'\s*TCP\s+127\.0\.0\.1:(\d+)\s+\S+\s+LISTENING\s+(\d+)\s*$', line)
            if m and int(m.group(2)) == pid: return int(m.group(1))
        return None
    out = subprocess.run(['lsof', '-nP', '-iTCP', '-sTCP:LISTEN', '-a', '-p', str(pid)], capture_output=True, text=True).stdout
    m = re.search(r'127\.0\.0\.1:(\d+) \(LISTEN\)', out)
    return int(m.group(1)) if m else None

def running_test_copies(mine=()):
    """process ids of test copies (Live Room from a build-drums folder) running now, leaving out `mine`"""
    if WIN:   # (Windows' process list with each program's path: the same two-part test, with backslashes)
        script = "Get-CimInstance Win32_Process | Where-Object { $_.ExecutablePath } | ForEach-Object { '{0}|{1}' -f $_.ProcessId, $_.ExecutablePath }"
        out = subprocess.run(['powershell', '-NoProfile', '-NonInteractive', '-Command', script], capture_output=True, text=True).stdout
        found = []
        for line in out.splitlines():
            pid, _, path = line.strip().partition('|')
            if '~' in path:   # (a program started by its short name, "BUILD-~1", is listed by it: its long name is what is looked for)
                import ctypes
                long_name = ctypes.create_unicode_buffer(1000)
                if ctypes.windll.kernel32.GetLongPathNameW(path, long_name, 1000): path = long_name.value
            low = path.lower().replace('/', '\\')
            if pid.isdigit() and '\\build-drums\\' in low and low.endswith('live room.exe') and int(pid) not in mine:
                found.append(int(pid))
        return found
    # (the program's own path, not the whole command line: a shell whose text names a build-drums copy is not one)
    out = subprocess.run(['ps', '-axo', 'pid=,comm='], capture_output=True, text=True).stdout
    found = []
    for line in out.splitlines():
        pid, _, program = line.strip().partition(' ')
        if '/build-drums/' in program and program.endswith('MacOS/Live Room') and int(pid) not in mine:
            found.append(int(pid))
    return found

_slot = None
def _take_slot(wait=3600):
    """the one place for a test copy, held by this run from its first copy until it ends (a check's own stop and restart in
    between included: another run cannot start a copy in the gap). Several sessions run checks in this checkout; each waits
    here for the one before it. Released when the process ends, however it ends. (Windows: not held, as before.)"""
    global _slot
    if _slot is not None or WIN: return
    import fcntl
    os.makedirs(ROOT, exist_ok=True)
    f = _open(ROOT + '/slot.lock', 'a'); told = False; end = time.time() + wait
    while True:
        try: fcntl.flock(f, fcntl.LOCK_EX | fcntl.LOCK_NB); break
        except OSError:
            if not told: print('waiting for the test copy slot (another run has it)...'); sys.stdout.flush(); told = True
            if time.time() > end: raise RuntimeError('the test copy slot was not free in %d s' % wait)
            time.sleep(2)
    _slot = f

def refuse_if_another_copy(mine=()):
    """only one test copy may run on this Mac (they share the audio interface and this folder's pid, port and data):
    raises, starting nothing, while another is running"""
    others = running_test_copies(mine)
    if others:
        raise RuntimeError('another test copy is running (process %s): only one at a time. Wait for it to finish, '
                           'or stop it by its process id if it is left over' % ', '.join(map(str, others)))

BIG_ROOM, SMALL_ROOM, SOLO_ROOM = 'woodroom-b', 'small-a', 'solo-a'   # (kept so older checks still read: the rooms went, docs/stage-tabs-plan.md c2)

def no_guide(path=None):
    """the setup guide's flag (Design/11-first-run.md, hints.xml firstRun) set to notNeeded in the data folder `path`
    (DATA), unless one is there already: a check that is not about the guide never meets it, whatever its band"""
    path = path or DATA
    f = path + '/hints.xml'
    text = open(f, encoding='utf-8').read() if os.path.exists(f) else ''
    if 'firstRun=' in text: return
    if '<Hints' in text: text = text.replace('<Hints', '<Hints firstRun="notNeeded"', 1)
    else: text = '<?xml version="1.0" encoding="UTF-8"?>\n\n<Hints firstRun="notNeeded"/>\n'
    open(f, 'w', encoding='utf-8').write(text)

def start(wait_for_kit=True, args=(), room=None, first_run=False):
    """starts the copy (again, if a plugin takes it down while loading) and finds its port and its drummer.
    wait_for_kit=False: returns as soon as the copy answers; a drummer is found if the band has one, never waited for
    (a band with no drummer starts once). A start that fails stops every copy it started, by process id, before raising.
    room: accepted and passed over (the rooms and their picker went on 2026-12-17, docs/stage-tabs-plan.md c2).
    first_run=True: the data folder's setup-guide flag is left as it is (the guide's own checks); otherwise it is set to
    notNeeded first, if absent (no_guide), so the guide never opens."""
    global BASE, DRUMS
    _take_slot()
    if not first_run and os.path.isdir(DATA): no_guide()
    DRUMS = None   # (a copy started before may have found one: this one's has to load)
    assert os.path.exists(APP), 'build it first: cmake --build build-drums'
    env = dict(os.environ, LIVEROOM_STUDIO_SILENT='1', LIVEROOM_TEST_STAND_IN='1', LIVEROOM_TEST_NO_MIDI='1', LIVEROOM_DATA_DIR=DATA, LIVEROOM_REMOTE_PAGE=REPO + '/Assets/remote.html')
    env.pop('LIVEROOM_TEST_ROOM', None)
    if os.environ.get('LIVEROOM_TEST_INSERT'): env['DYLD_INSERT_LIBRARIES'] = os.environ['LIVEROOM_TEST_INSERT']   # (a library for the copy alone: Tests/track_input_heap.py)
    started = []
    def drummer_of(state, loaded):
        for m in state['members']:
            for r in m['rig']:
                if r.get('type') == 'Drums' or 'Superior' in (r.get('plugin') or ''):
                    if not loaded or not r.get('loading'): return r['id']
        return None
    try:
        for attempt in range(5):
            refuse_if_another_copy(mine=started)
            log = open(WORK + '/app.log', 'w')
            p = subprocess.Popen([APP] + list(args), env=env, stdout=log, stderr=log)
            _procs[p.pid] = p
            started.append(p.pid)
            open(WORK + '/pid', 'w').write(str(p.pid))
            port = None
            for _ in range(60):
                time.sleep(0.5)
                if p.poll() is not None: break
                port = _listening_port(p.pid)
                if port: break
            if port is None or port == 8750:
                _halt(p.pid); continue
            BASE = 'http://127.0.0.1:%d' % port
            open(WORK + '/port', 'w').write(str(port))
            if not wait_for_kit:
                for _ in range(60):   # until it answers; the drummer (if any) by its id, loaded or not
                    if p.poll() is not None: break
                    try: DRUMS = drummer_of(get('/state'), loaded=False); break
                    except Exception: time.sleep(0.5)
                if p.poll() is None: return p.pid
                _halt(p.pid); continue
            for _ in range(120):   # until the drummer's plugin has loaded
                time.sleep(0.5)
                if p.poll() is not None: break
                try: DRUMS = drummer_of(get('/state'), loaded=True)
                except Exception: pass
                if DRUMS is not None: break
            if p.poll() is None and DRUMS is not None:
                for _ in range(60):
                    try:
                        if get('/drummap?id=%d' % DRUMS).get('pieces'): break
                    except Exception: pass
                    time.sleep(0.5)
                return p.pid
            _halt(p.pid)   # (no drummer loaded: this copy goes before the next is tried)
    except BaseException:
        for pid in started: _halt(pid)
        raise
    for pid in started: _halt(pid)
    raise Exception('the test copy would not start')

def once(args, timeout=120):
    """runs the copy with one of its command-line aids that report and quit by themselves (--test-mix, --test-limiter...)
    and returns what it printed. Its own data folder with no band in it (only the plugin list, so nothing is scanned)."""
    assert os.path.exists(APP), 'build it first: cmake --build build-drums'
    data = WORK + '/once-data'; shutil.rmtree(data, ignore_errors=True); os.makedirs(data)
    plugins_into(data)
    env = dict(os.environ, LIVEROOM_STUDIO_SILENT='1', LIVEROOM_TEST_STAND_IN='1', LIVEROOM_TEST_NO_MIDI='1', LIVEROOM_DATA_DIR=data)
    env.pop('LIVEROOM_STUDIO_TEST', None)
    _take_slot(); refuse_if_another_copy()
    p = subprocess.Popen([APP] + list(args), env=env, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True)
    _procs[p.pid] = p
    try: return p.communicate(timeout=timeout)[0]
    except subprocess.TimeoutExpired:
        _halt(p.pid); raise

import atexit
atexit.register(lambda: stop())   # (a check that falls over half-way still stops its copy)

def stop():
    """stops my copy (and only it), giving it time to save"""
    try: pid = int(open(WORK + '/pid').read())
    except Exception: return
    if WIN: return _halt_windows(pid)
    try: os.kill(pid, signal.SIGTERM)
    except ProcessLookupError: return
    for _ in range(40):
        time.sleep(0.25)
        try: os.kill(pid, 0)
        except ProcessLookupError: return
    os.kill(pid, signal.SIGKILL)

def get(path, raw=False):
    with urllib.request.urlopen(BASE + path, timeout=30) as r: data = r.read().decode('utf-8', 'replace')
    return data if raw else json.loads(data)

def cmd(wait=0.0, **c):
    req = urllib.request.Request(BASE + '/cmd', data=json.dumps(c).encode(), method='POST')
    with urllib.request.urlopen(req, timeout=30) as r: r.read()
    if wait: time.sleep(wait)

def studio(do, wait=0.15, **c): cmd(a='studio', do=do, wait=wait, **c)
def drummap(): return get('/drummap?id=%d' % DRUMS)
def drumstate(): return get('/drumstate?id=%d' % DRUMS, raw=True)
def writestate(text, wait=3.0):
    """test-only: replaces Superior Drummer's whole settings text (as an older build's phone, or the plugin's own window, would have)"""
    p = WORK + '/write.txt'; open(p, 'w').write(text); cmd(a='drumWriteFile', id=DRUMS, file=p, wait=wait)

def change(**c):
    """a drum command; returns how Live Room says it went"""
    tag = int(time.time() * 1000) % 1000000000; cmd(id=DRUMS, tag=tag, **c)
    for _ in range(40):
        r = drummap()['result']
        if r['tag'] == tag: return r
        time.sleep(0.1)
    raise Exception('no answer to %r' % (c,))

def saved():
    """makes the band 'changed' and waits until the copy has written session.xml"""
    before = os.path.getmtime(DATA + '/session.xml'); cmd(a='volume', id=DRUMS, db=-10.5); cmd(a='volume', id=DRUMS, db=-10, wait=0.2)
    for _ in range(80):
        time.sleep(0.5)
        if os.path.getmtime(DATA + '/session.xml') > before: return True
    return False

def quiet_band():
    """only the drums are heard, and not so loud that the limiter works"""
    cmd(a='volume', id=DRUMS, db=-10, wait=0.2)
    for m in get('/state')['members']:
        for r in m['rig']:
            if r['id'] != DRUMS: cmd(a='mute', id=r['id'], on=True)
    studio('new', name='Quiet %d' % (time.time() % 100000), wait=1.0)   # an empty song: nothing recorded plays under the hits

def readwav(path):
    d = open(path, 'rb').read(); i = 12; fmt = None
    while i + 8 <= len(d):
        cid = d[i:i+4]; size = struct.unpack('<I', d[i+4:i+8])[0]
        if cid == b'fmt ': fmt = struct.unpack('<HHIIHH', d[i+8:i+24])
        if cid == b'data':
            data = d[i+8:i+8+size] if size and i+8+size <= len(d) else d[i+8:]; break
        i += 8 + size + (size & 1)
    a = array.array('f'); a.frombytes(data[:len(data)//4*4]); return [a[c::fmt[1]] for c in range(fmt[1])]

def play(notes, gap=1.0, capture=None, lead=SR // 2):
    """sends [(note, velocity)...] to the drummer as if played, one per `gap` seconds, while the timeline rolls"""
    g = int(gap * SR)
    studio('locate', pos=0)
    if capture: studio('capture', seconds=len(notes) * gap + 3)
    studio('notes', member=DRUMS, delay=0, notes=[dict(pos=lead + i * g, note=n, vel=v, len=2400) for i, (n, v) in enumerate(notes)])
    studio('play'); time.sleep(len(notes) * gap + 1.2); studio('stop', wait=0.5)
    if capture: studio('capture', file=capture, wait=0.8)
    studio('notes', member=DRUMS, delay=0, notes=[])

def sent(notes):
    """what the plugin was actually handed for those hits: [(note, velocity)...]"""
    studio('midiLog', member=DRUMS, clear=True); play(notes, gap=0.25)
    f = WORK + '/sent.txt'; studio('midiLog', member=DRUMS, file=f, wait=0.4)
    return [(int(l.split()[2]), int(l.split()[3])) for l in open(f) if int(l.split()[1]) & 0xf0 == 0x90]

def sent_bytes(notes):
    studio('midiLog', member=DRUMS, clear=True); play(notes, gap=0.25)
    f = WORK + '/sent.txt'; studio('midiLog', member=DRUMS, file=f, wait=0.4)
    return [tuple(int(x) for x in l.split()[1:4]) for l in open(f)]

VELS = [10, 20, 40, 60, 80, 100, 127]
def loudness(note, vels=VELS):
    """peak level in dB of each hit"""
    f = WORK + '/cap.wav'; gap = 1.5; g = int(gap * SR); lead = SR // 2
    play([(note, v) for v in vels], gap=gap, capture=f); L = readwav(f)[0]; out = []
    for i in range(len(vels)):
        seg = L[lead + i * g - 480: lead + (i + 1) * g - 480]
        out.append(20 * math.log10(max(abs(x) for x in seg) + 1e-10) if seg else -200.0)
    return out
def row(values): return ' '.join('%6.1f' % v for v in values)

def piece(label): return next(p for p in drummap()['pieces'] if p.get('label') == label and not p['empty'])
def notes_of(label): return sorted(n for a in piece(label)['pads'] if not a['control'] for n in a['notes'])
def load_kit(name):
    p = get('/params?id=%d' % DRUMS); n = next(i for i, x in enumerate(p['presets']) if x['name'] == name)
    cmd(a='preset', id=DRUMS, n=n)
    for _ in range(60):
        time.sleep(0.5)
        try:
            if drummap().get('preset') == name: time.sleep(1.5); return
        except Exception: pass
    raise Exception('kit %s did not load' % name)

def js_curve(points, velocity):
    """the phone page's own sum for what a hit 'plays as' (remote.html: sdCurveAt and sdVel)"""
    x = velocity / 127; y = points[-1][1]
    for k in range(1, len(points)):
        if x <= points[k][0]:
            a, b = points[k - 1], points[k]; y = a[1] + (b[1] - a[1]) * ((x - a[0]) / (b[0] - a[0]) if b[0] > a[0] else 1); break
    v = y * 127; w = math.floor(v)
    return max(1, min(127, w + 1 if v - w >= 0.5 else w))   # Math.round

os.makedirs(WORK, exist_ok=True)
def _tidy_old_runs(days=1):   # (the folders of runs that ended: kept a day for their pictures, then removed)
    try:
        for n in os.listdir(ROOT):
            p = os.path.join(ROOT, n)
            if n.startswith('run-') and p != WORK and os.path.isdir(p) and time.time() - os.path.getmtime(p) > days * 86400: shutil.rmtree(p, ignore_errors=True)
    except OSError: pass
_tidy_old_runs()

if __name__ == '__main__' and sys.argv[1:] == ['scan-plugins']: scan_plugins()

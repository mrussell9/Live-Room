# Helpers for the checks in this folder. They start a TEST COPY of Live Room (its own data folder, silent, on
# 127.0.0.1 from port 8751) and drive it over HTTP. They never touch the real app (port 8750) or its data
# folder, which is only read to make the test band. A copy is stopped by its own process id, never by name.
import json, os, re, shutil, signal, struct, subprocess, sys, tempfile, time, array, math, urllib.request, xml.etree.ElementTree as ET

REPO = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
WIN = sys.platform == 'win32'   # (Windows: docs/windows-port-plan.md 6.1; every Windows form below is behind this, the Mac's lines are as they were)
if WIN:
    APP = os.environ.get('LIVEROOM_TEST_APP', REPO + '/build-drums/LiveRoom_artefacts/Release/Live Room.exe')
    WORK = os.environ.get('LIVEROOM_TEST_DIR', os.path.join(tempfile.gettempdir(), 'liveroom-tests'))
    REAL = None   # (there is no band of the owner's on this PC to copy, and none is wanted: made-up bands only)
else:
    APP = os.environ.get('LIVEROOM_TEST_APP', REPO + '/build-drums/LiveRoom_artefacts/Release/Live Room.app/Contents/MacOS/Live Room')
    WORK = os.environ.get('LIVEROOM_TEST_DIR', os.path.join(os.environ.get('TMPDIR', '/tmp'), 'liveroom-tests'))
    REAL = os.path.expanduser('~/Library/Application Support/LiveRoom')   # read only
DATA = WORK + '/data'
_procs = {}   # (Windows) the Popen objects of the copies started here, by process id: a copy is closed and waited for through them
SR = 48000
BASE = None
DRUMS = None

def fresh_band():
    """a new data folder holding a copy of the real band (without the vocal plugin, click off, no scenes, the hi-hat pedal as it comes)"""
    if REAL is None: raise RuntimeError('this check copies the band\'s own session, which is on the Mac only: it does not run on Windows (use own_band for a band of its own)')
    shutil.rmtree(DATA, ignore_errors=True); os.makedirs(DATA)
    for name in ('plugins.xml', 'audio.xml', 'levels.xml'):
        if os.path.exists(REAL + '/' + name): shutil.copy(REAL + '/' + name, DATA + '/' + name)
    tree = ET.parse(REAL + '/session.xml'); root = tree.getroot()
    root.set('click', '0')
    for scene in root.findall('Scene'): root.remove(scene)
    root.attrib.pop('secondInput', None)                                # (no second audio device, and no audio sources: a check adds its own)
    for member in root.findall('Member'):
        if member.get('source') == '1': root.remove(member)
    for member in root.findall('Member'):
        plugin = member.find('PLUGIN')
        if plugin is not None and 'Mantra' in plugin.get('name', ''):
            member.remove(plugin); member.attrib.pop('state', None)
        for pedal in member.findall('HatPedal'): member.remove(pedal)   # (the drummer's hi-hat pedal settings: each check sets its own)
        for tag in ('KitPad', 'DrumAt'):
            for own in member.findall(tag): member.remove(own)            # (the drummer's own kit setup: each check makes its own)
        member.attrib.pop('midiInput', None)                            # (and which MIDI device plays them)
        if member.find('PLUGIN') is None: member.set('input', '-1'); member.attrib.pop('inputRight', None) # (nothing on the real interface's inputs is heard straight through)
        if int(member.get('input', '-1')) >= 1000: member.set('input', '-1'); member.attrib.pop('inputRight', None) # (nor on the second device it was taken away from: the real drums' stereo pair from the kit module is on it)
    # (the real band's drummer may be without Superior Drummer at the moment: the checks borrow it from a kept copy)
    drummer = next((m for m in root.findall('Member') if m.get('type') == '0'), None)
    kept = REAL + '/session.xml.before-velocity3'
    if drummer is not None and drummer.find('PLUGIN') is None and os.path.exists(kept):
        old = next((m for m in ET.parse(kept).getroot().findall('Member') if m.get('type') == '0' and m.find('PLUGIN') is not None), None)
        if old is not None:
            drummer.append(old.find('PLUGIN')); drummer.set('state', old.get('state', '')); drummer.attrib.pop('inputRight', None); drummer.set('input', '-1')
    tree.write(DATA + '/session.xml', encoding='UTF-8', xml_declaration=True)

def fixture_band(session_file):
    """a new data folder holding the given session.xml (a fixture in Tests/fixtures), with the plugin list and audio device
    of the real band copied as fresh_band does (read only), so nothing is scanned"""
    shutil.rmtree(DATA, ignore_errors=True); os.makedirs(DATA)
    if REAL is None:   # (Windows: nothing to copy; the plugin list says nothing needs scanning, as own_band does)
        open(DATA + '/plugins.xml', 'w', encoding='utf-8').write(NO_PLUGINS)
        open(DATA + '/audio-units-scanned', 'w', encoding='utf-8').write('Audio Units have been looked for.')
    else:
        for name in ('plugins.xml', 'audio.xml'):
            if os.path.exists(REAL + '/' + name): shutil.copy(REAL + '/' + name, DATA + '/' + name)
    shutil.copy(session_file, DATA + '/session.xml')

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

def own_band(path=None, session=EMPTY):
    """a new data folder (the test copy's own, DATA, unless another is given) that holds NO_PLUGINS, so nothing is
    scanned, and `session` as its band (EMPTY: no players; None: no band file at all). Nothing of the real band's is
    read: not its band, plugin list, audio settings or levels. The copy opens whatever device the Mac offers, muted."""
    path = path or DATA
    shutil.rmtree(path, ignore_errors=True); os.makedirs(path)
    open(path + '/plugins.xml', 'w', encoding='utf-8').write(NO_PLUGINS)
    open(path + '/audio-units-scanned', 'w', encoding='utf-8').write('Audio Units have been looked for.')
    if session is not None: open(path + '/session.xml', 'w', encoding='utf-8').write(session)

def session_text(): return open(DATA + '/session.xml', encoding='utf-8').read()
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
    out = subprocess.run(['ps', '-axo', 'pid=,command='], capture_output=True, text=True).stdout
    found = []
    for line in out.splitlines():
        pid, _, command = line.strip().partition(' ')
        if '/build-drums/' in command and 'MacOS/Live Room' in command and int(pid) not in mine:
            found.append(int(pid))
    return found

def refuse_if_another_copy(mine=()):
    """only one test copy may run on this Mac (they share the audio interface and this folder's pid, port and data):
    raises, starting nothing, while another is running"""
    others = running_test_copies(mine)
    if others:
        raise RuntimeError('another test copy is running (process %s): only one at a time. Wait for it to finish, '
                           'or stop it by its process id if it is left over' % ', '.join(map(str, others)))

def start(wait_for_kit=True, args=()):
    """starts the copy (again, if a plugin takes it down while loading) and finds its port and its drummer.
    wait_for_kit=False: returns as soon as the copy answers; a drummer is found if the band has one, never waited for
    (a band with no drummer starts once). A start that fails stops every copy it started, by process id, before raising."""
    global BASE, DRUMS
    DRUMS = None   # (a copy started before may have found one: this one's has to load)
    assert os.path.exists(APP), 'build it first: cmake --build build-drums'
    env = dict(os.environ, LIVEROOM_STUDIO_SILENT='1', LIVEROOM_TEST_STAND_IN='1', LIVEROOM_TEST_NO_MIDI='1', LIVEROOM_DATA_DIR=DATA, LIVEROOM_REMOTE_PAGE=REPO + '/Assets/remote.html')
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
    if REAL is None:   # (Windows: no plugin list to copy; this one says nothing needs scanning, as own_band does)
        open(data + '/plugins.xml', 'w', encoding='utf-8').write(NO_PLUGINS)
        open(data + '/audio-units-scanned', 'w', encoding='utf-8').write('Audio Units have been looked for.')
    elif os.path.exists(REAL + '/plugins.xml'): shutil.copy(REAL + '/plugins.xml', data + '/plugins.xml')
    env = dict(os.environ, LIVEROOM_STUDIO_SILENT='1', LIVEROOM_TEST_STAND_IN='1', LIVEROOM_TEST_NO_MIDI='1', LIVEROOM_DATA_DIR=data)
    env.pop('LIVEROOM_STUDIO_TEST', None)
    refuse_if_another_copy()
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

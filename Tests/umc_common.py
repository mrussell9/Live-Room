# Shared by Tests/umc_six_amps.py (P7) and Tests/umc_guitar_doubler.py (D8): the room check of docs/nam-plan.md, steps
# P7 and D8, docs/room-check-d8-p7.md. Made-up bands only: nothing of the real band's is read but plugins.xml (the list of
# plugins on this Mac, as lr.fixture_band copies it). No audio is ever written to disk by these scripts.
#
# What is here: finding the audio device, writing the test copy's own audio.xml (device, rate, buffer size), the refusals
# (the installed app running, another test copy running), starting a test copy muted or not, and the readings both use.
import json, os, re, subprocess, sys, time
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import lr

EMPTY = lr.EMPTY
NAME = 'Neural Amp Modeler'
SD = 'Superior Drummer 3'

def say(text=''): print(text); sys.stdout.flush()

def devices():
    """[(name, inputs, outputs, builtin)] from the system's own list (read only)"""
    out = subprocess.run(['system_profiler', 'SPAudioDataType'], capture_output=True, text=True).stdout
    found, cur = [], None
    for line in out.splitlines():
        m = re.match(r'^        (\S.*):\s*$', line)
        if m: cur = {'name': m.group(1), 'in': 0, 'out': 0, 'builtin': False}; found.append(cur); continue
        if cur is None: continue
        s = line.strip()
        if s.startswith('Input Channels:'): cur['in'] = int(s.split(':')[1])
        elif s.startswith('Output Channels:'): cur['out'] = int(s.split(':')[1])
        elif s.startswith('Transport:') and 'Built-in' in s: cur['builtin'] = True
    return [(d['name'], d['in'], d['out'], d['builtin']) for d in found]

def find_device(kind, name=None):
    """the audio device to use: kind 'umc' (name holds UMC, or --device) or 'builtin' (the Mac's own output). Returns (name, ins, outs)"""
    for n, i, o, b in devices():
        if name and n == name: return n, i, o
        if not name and kind == 'umc' and 'umc' in n.lower().replace(' ', ''): return n, i, o
        if not name and kind == 'builtin' and b and o > 0: return n, i, o
    return None

def live_room_processes():
    out = subprocess.run(['ps', '-axo', 'pid=,command='], capture_output=True, text=True).stdout
    res = []
    for line in out.splitlines():
        pid, _, command = line.strip().partition(' ')
        if 'MacOS/Live Room' in command: res.append((int(pid), command))
    return res

def refuse_unless_free(on_interface):
    """exits (starting nothing) if another test copy is running; on the band's interface also if ANY other Live Room is running
    (the installed app, dist/Live Room.app, holds the interface)"""
    others = lr.running_test_copies()
    if others: sys.exit('Refused: another test copy is running (process %s). One at a time: wait, or stop it by its process id.' % ', '.join(map(str, others)))
    if on_interface:
        installed = [(p, c) for p, c in live_room_processes() if '/build-drums/' not in c]
        if installed:
            sys.exit('Refused: the band\'s installed Live Room is running (process %s). It holds the interface. Quit it yourself (Live Room > Quit), then run this again.' % installed[0][0])

def power_note():
    """(read only) how the Mac is powered, and whether Low Power Mode is on: the figures depend on it"""
    batt = subprocess.run(['pmset', '-g', 'batt'], capture_output=True, text=True).stdout
    lpm = subprocess.run(['pmset', '-g'], capture_output=True, text=True).stdout
    source = 'battery' if 'Battery Power' in batt else 'mains'
    low = re.search(r'lowpowermode\s+(\d)', lpm)
    return '%s, Low Power Mode %s' % (source, 'on' if low and low.group(1) == '1' else 'off' if low else 'not reported')

def prepare(device, rate, block):
    """a new data folder for the test copy: an empty band, the plugin list of this Mac, and its own audio.xml for this device
    at this buffer size. No input device for the built-in output (the microphone would ask for permission)."""
    f = lr.WORK + '/empty_session.xml'; open(f, 'w', encoding='utf-8').write(EMPTY)
    lr.fixture_band(f)
    ins = device[0] if device[1] > 0 and not (len(device) > 3 and device[3]) else ''
    text = ('<?xml version="1.0" encoding="UTF-8"?>\n\n<DEVICESETUP deviceType="CoreAudio" audioOutputDeviceName="%s"\n'
            '             audioInputDeviceName="%s" audioDeviceRate="%d.0" audioDeviceBufferSize="%d"/>\n' % (device[0], ins, rate, block))
    open(lr.DATA + '/audio.xml', 'w', encoding='utf-8').write(text)

def start_copy(muted, stand_in=False):
    """starts one test copy (like lr.start, which always mutes: this one can be heard) and finds its port. Stopped by lr.stop(), by process id"""
    import re as _re
    assert os.path.exists(lr.APP), 'build it first: cmake --build build-drums'
    env = dict(os.environ, LIVEROOM_TEST_NO_MIDI='1', LIVEROOM_DATA_DIR=lr.DATA, LIVEROOM_REMOTE_PAGE=lr.REPO + '/Assets/remote.html')
    for k in ('LIVEROOM_STUDIO_SILENT', 'LIVEROOM_TEST_STAND_IN', 'LIVEROOM_STUDIO_TEST'): env.pop(k, None)
    if muted: env['LIVEROOM_STUDIO_SILENT'] = '1'
    if stand_in: env['LIVEROOM_TEST_STAND_IN'] = '1'
    refuse_unless_free(False)
    log = open(lr.WORK + '/app.log', 'w')
    p = subprocess.Popen([lr.APP], env=env, stdout=log, stderr=log)
    open(lr.WORK + '/pid', 'w').write(str(p.pid))
    for _ in range(120):
        time.sleep(0.5)
        if p.poll() is not None: sys.exit('the test copy quit by itself; see ' + lr.WORK + '/app.log')
        out = subprocess.run(['lsof', '-nP', '-iTCP', '-sTCP:LISTEN', '-a', '-p', str(p.pid)], capture_output=True, text=True).stdout
        m = _re.search(r'127\.0\.0\.1:(\d+) \(LISTEN\)', out)
        if m and int(m.group(1)) != 8750:
            lr.BASE = 'http://127.0.0.1:%s' % m.group(1); break
    else:
        lr.stop(); sys.exit('the test copy did not answer')
    for _ in range(120):
        try: lr.get('/state'); break
        except Exception: time.sleep(0.5)
    return p.pid

# ---- readings and commands both scripts use
def rigs(): return {r['id']: r for m in lr.get('/state')['members'] for r in m['rig']}
def audio(): return lr.get('/state')['studio']
def amps(i): return lr.get('/amps?id=%d' % i)
def params(i): return lr.get('/params?id=%d' % i)
def index_of(i, name): return next(p['i'] for p in params(i)['params'] if p['name'] == name)
def settle(n=240):
    for _ in range(n):
        time.sleep(0.25)
        try:
            if all(not r.get('loading') for r in rigs().values()): return
        except Exception: pass
def add(kind):
    had = set(rigs()); lr.cmd(a='addMember', type=kind, wait=0.3)
    for _ in range(40):
        new = [i for i in rigs() if i not in had]
        if new: return new[0]
        time.sleep(0.25)
    raise Exception('no %s was added' % kind)
def choose(i, name):
    lr.cmd(a='plugin', id=i, name=name, wait=0.4)
    for _ in range(480):
        r = rigs()[i]
        if (r.get('plugin') or '') == name and not r.get('loading'): return r
        time.sleep(0.25)
    return rigs()[i]
def ready(i, n=200):
    for _ in range(n):
        a = amps(i)
        if a.get('isAmp') and not a['loading']: return a
        time.sleep(0.05)
    return amps(i)
def add_file(path, name=''):
    before = amps(0)['adds']; lr.cmd(a='ampAdd', file=path, name=name, wait=0.1)
    for _ in range(200):
        a = amps(0)
        if a['adds'] > before: return a['lastAdd']
        time.sleep(0.05)
    raise Exception('nothing was said about ' + path)
def add_pedal(path, **look):
    before = amps(0)['pedalAdds']; lr.cmd(a='pedalAdd', file=path, wait=0.1, **look)
    for _ in range(200):
        a = amps(0)
        if a['pedalAdds'] > before: return a['lastPedal']
        time.sleep(0.05)
    raise Exception('nothing was said about ' + path)
def board(i, *ids):
    lr.cmd(a='board', id=i, ids=','.join(ids), wait=0.25); a = ready(i); return a['lastBoard'], a
def amp_sound(i, sound): lr.cmd(a='ampSound', id=i, sound=sound, wait=0.1); return ready(i)
def cab_sound(i, sound): lr.cmd(a='cabSound', id=i, sound=sound, wait=0.1); return ready(i)
def set_param(i, name, v): lr.cmd(a='param', id=i, i=index_of(i, name), v=v, wait=0.1)
def doubler(i, on, spread=None):
    if spread is not None: set_param(i, 'Doubler spread', (spread - 5.0) / 15.0)
    set_param(i, 'Doubler', 1.0 if on else 0.0)
def transpose(i, st): set_param(i, 'Transpose', (st + 12) / 24.0)

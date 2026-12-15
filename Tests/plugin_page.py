# Which page of its own window a Neural DSP plugin shows, chosen by the host through the plugin's state
# (`selectedSection` at the top of its settings: presets::pageOf, presets::showPage, Engine::showPluginPage).
# The copy is silent and has no inputs; the plugins' own files are compared at the end.
#
#   (no option) The engine's call, Engine::showPluginPage (the test driver's `do engine page <id> pedals|amp`):
#               1. a page asked for before the plugin's window is made; 2. with the window in view (Tone King and
#               Darkglass follow; Nolly's editor is let go and made again: how long the place is without it);
#               3. with the editor kept but not in view; 4. during a take (pretended) nothing is touched;
#               5. a newly chosen plugin whose page was turned is still "as it arrived": its first preset keeps
#               nothing; 6. a scene recalled after a page was turned leaves the settings and the edited set alone
#               (Engine::readMember); 7. what is heard meanwhile: a tone through each plugin while its page is
#               turned five times. Tone King's and Nolly's stays whole. Darkglass Ultimate goes silent for 62 to
#               83 ms at each turn (it does with any settings handed to it): the owner accepted that on
#               2026-12-11, to revisit if it bothers the band, so it is printed and not checked; that Darkglass
#               turns is checked; 8. the plugin's own star (its mark that the preset was changed, in its state:
#               subModels/preset presetChanged) is not there after a preset loaded by Live Room, stays away
#               through page turns, comes with a control turned and goes with the next preset.
#               Pictures go to --out and have to be looked at; the numbers are checked from /values.
#   --star      The finding-out for the star: what each plugin does with the mark at every kind of hand-over, and
#               what a preset load sounds like (--star --heard: only that).
#   --sound     What the player hears across a page turn, measured (nothing is heard: the copy is muted, a made-up
#               tone stands in for the input and the Main mix is kept in memory), and late blocks with six amps.
#   --states    What in each plugin's state changes by itself: as it arrives, handed back unchanged, a page asked
#               for, its window opened. Prints every attribute that differs.
#   --fresh     With no page turned: what differs between the state held at a plugin's arrival and its state a
#               moment later, and whether its first preset keeps "edited settings".
#   --observe   The finding-out, which needs nothing built: can a host choose the page at all, does an open window
#               follow, and which number is which page? It only uses what a copy already does. A band is made and
#               saved; its file is then given other page numbers (the one field, nothing else: the states stay the
#               same length) for the band itself and for six scenes; the copy is started again, each plugin is
#               opened on the Stage (its window made after the state was set) and scenes are recalled with the
#               window open (the state handed over with only the page changed). Pictures of the window go to
#               --out; a person or the agent has to look at them.
#
#   --nolly     The finding-out for Nolly's open window (the mark under its row of pictures stays behind).
#
# Needs Tone King Imperial MKII X, Archetype Nolly X and Darkglass Ultimate (VST3).  Run: python3 Tests/plugin_page.py
import lr, copy, glob, json, os, shutil, struct, subprocess, sys, time
import xml.etree.ElementTree as ET

def option(name, default):
    return sys.argv[sys.argv.index(name) + 1] if name in sys.argv else default
OUT = option('--out', lr.REPO + '/build-art/handoff/plugin-page')
DRIVE = lr.WORK + '/drive-pluginpage'
EMPTY = '''<?xml version="1.0" encoding="UTF-8"?>

<LiveRoom masterDb="0.0" directInputs="1" mainOutput="1000" outputCodes="1" bpm="120.0" beatsPerBar="4"
          click="0" velocityForm="3" currentScene="-1" recordStems="1" studioColourBy="0" studioColourScheme="0" anyPlugin="0"/>
'''
TK, NO, DG = 'Tone King Imperial MKII X', 'Archetype Nolly X', 'Darkglass Ultimate'
BAND = [('Guitar', TK), ('Guitar', NO), ('Bass', DG)]
PAGES = {TK: 6, NO: 5, DG: 5}      # how many pages each window has
FIELD = b'selectedSection="'
REVERB = 37                         # Tone King's Reverb knob (as Tests/plugin_edited.py)

fails = []
def check(what, ok, detail=''):
    print(('  ok    ' if ok else '  FAIL  ') + what + ((' | %s' % (detail,)) if detail != '' else '')); sys.stdout.flush()
    if not ok: fails.append(what)
def say(text=''): print(text); sys.stdout.flush()
def run(*lines, timeout=120):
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
    f = DRIVE + '/out.json'
    if os.path.exists(f): os.remove(f)
    run('do stagetab dump ' + f); return json.load(open(f))['screen']['plugin']
def live(seconds=8.0):
    end = time.time() + seconds
    while True:
        p = plug()
        if p.get('live') or time.time() > end: return p
        time.sleep(0.15)
def picture(name):
    f = '%s/%s.png' % (OUT, name)
    if os.path.exists(f): os.remove(f)
    do('screen plugin windowshot ' + f, 500); return os.path.exists(f) and os.path.getsize(f)
def rigs(): return {r['id']: r for m in lr.get('/state')['members'] for r in m['rig']}
def settle(n=240):
    for _ in range(n):
        time.sleep(0.5)
        try:
            if all(r.get('plugin') and not r.get('loading') for r in rigs().values()): return
        except Exception: pass
def locked(): return '<true/>' in subprocess.run('ioreg -n Root -d1 -a | grep -A1 CGSSessionScreenIsLocked', shell=True, capture_output=True, text=True).stdout
def start_when_free():
    for _ in range(900):
        if not subprocess.run('ps -axo command | grep "MacOS/Live Room" | grep -v grep | grep build-drums', shell=True, capture_output=True, text=True).stdout.strip(): break
        time.sleep(1)
    shutil.rmtree(DRIVE, ignore_errors=True); os.makedirs(DRIVE); os.environ['LIVEROOM_STUDIO_TEST'] = DRIVE
    return lr.start(wait_for_kit=False)
def save_now():
    t0 = time.time(); i = next(iter(rigs())); lr.cmd(a='volume', id=i, db=-3.0); lr.cmd(a='volume', id=i, db=0.0)
    for _ in range(80):
        time.sleep(0.5)
        if os.path.getmtime(lr.DATA + '/session.xml') > t0: break
    time.sleep(0.5)

# ---- a plugin's state as Live Room saves it: JUCE's own base64 around a block "VC2!", length, XML; inside it the same again
TABLE = ".ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+"
def unpack(text):
    size, _, data = text.partition('.'); out = bytearray(int(size)); pos = 0
    for ch in data:
        v = TABLE.index(ch)
        for bit in range(6):
            if v & (1 << bit) and pos // 8 < len(out): out[pos // 8] |= 1 << (pos % 8)
            pos += 1
    return bytes(out)
def pack(data):
    chars = []
    for i in range((len(data) * 8 + 5) // 6):
        v = 0
        for bit in range(6):
            pos = i * 6 + bit
            if pos // 8 < len(data) and data[pos // 8] & (1 << (pos % 8)): v |= 1 << bit
        chars.append(TABLE[v])
    return '%d.%s' % (len(data), ''.join(chars))
def page_in(state):
    """(the page number in a saved state, or None if it is not one of these plugins' states)"""
    outer = unpack(state); a = outer.find(b'<IComponent>'); b = outer.find(b'</IComponent>')
    if a < 0 or b < 0: return None
    inner = unpack(outer[a + 12:b].decode().strip()); i = inner.find(FIELD)
    return int(chr(inner[i + len(FIELD)])) if i >= 0 else None
def with_page(state, number):
    """the same state with only the page changed: one digit for another, so every length stays as it was"""
    outer = bytearray(unpack(state)); a = outer.find(b'<IComponent>') + 12; b = outer.find(b'</IComponent>')
    text = outer[a:b].decode(); inner = bytearray(unpack(text.strip())); i = inner.find(FIELD) + len(FIELD)
    assert 0 <= number <= 9 and chr(inner[i]).isdigit() and chr(inner[i + 1]) == '"'
    inner[i] = ord(str(number)); again = pack(bytes(inner)); assert len(again) == len(text.strip())
    outer[a:b] = text.replace(text.strip(), again).encode(); out = pack(bytes(outer))
    assert unpack(out) == bytes(outer) and len(out) == len(state)
    return out
def shared():
    home = os.path.expanduser('~')
    files = sorted(glob.glob(home + '/Library/Application Support/Neural DSP/*/*.settings')) + [home + '/Library/Preferences/com.toontrack.superior3.plist', home + '/Library/Preferences/com.toontrack.common.plist'] \
            + [home + '/Library/Application Support/Toontrack/Superior3/' + n for n in ('DefaultProject', 'BoxState')]
    return {f: open(f, 'rb').read() for f in files if os.path.exists(f)}

def engine(line):
    f = DRIVE + '/places.json'
    if os.path.exists(f): os.remove(f)
    run('do engine ' + line, 'do engine places ' + f); return json.load(open(f))['lastMove']
def page(i): return lr.get('/values?id=%d' % i).get('page')
def gone_for(times_before, seconds=4.0):
    """whether the plugin's own view left its place and came back since `times_before` (the place's count of times it
    went into the window), and for how long it was seen away (0: not seen away, or under the driver's 0.2 s)"""
    t0 = time.time(); left = None
    while time.time() - t0 < seconds:
        p = plug()
        if not p.get('live') and left is None: left = time.time()
        if p.get('live') and p.get('timesLive', 0) > times_before: return True, (time.time() - left if left is not None else 0.0), p
        if p.get('live') and left is None and time.time() - t0 > 1.5: return False, 0.0, p
        time.sleep(0.03)
    return False, seconds, plug()

# ---- the sound, measured: a made-up tone in place of an instrument's input, the Main mix kept in memory (the copy is muted)
import math
def audio(): return lr.get('/state')['studio']
def db(x): return 20 * math.log10(max(x, 1e-9))
def only(i):
    for r in rigs().values(): lr.cmd(a='mute', id=r['id'], on=r['id'] != i)
def tone(i, f, level=0.1): lr.studio('signal', member=i, mode='sine', level=level, frequency=f, period=1, delay=0, wait=0.3)
def quiet(i): lr.studio('signal', member=i, mode='off', period=1, delay=0, wait=0.2)
def kept_while(seconds, work):
    f = lr.WORK + '/page-sound.wav'
    if os.path.exists(f): os.remove(f)
    lr.studio('capture', always=True, seconds=seconds + 3.0, wait=0.3); t0 = time.time(); work()
    time.sleep(max(0.0, seconds - (time.time() - t0))); lr.studio('capture', file=f, wait=0.8)
    try: return list(lr.readwav(f)[0])
    except Exception: return []
def account(x, period, ref=None):
    """the level in windows of one period, and each sample against the one a period before"""
    x = x[period * 20:len(x) - period * 4]   # (the first and last moments of the keeping are not the plugin's)
    if len(x) < period * 100: return None
    env = [math.sqrt(sum(v * v for v in x[i:i + period]) / period) for i in range(0, len(x) - period, period)]
    mid = sorted(env)[len(env) // 2]; peak = max(abs(v) for v in x)
    jump = [abs(x[i] - x[i - period]) for i in range(period, len(x))]
    out = dict(level=db(mid), peak=db(peak), low=db(min(env) / max(mid, 1e-9)), high=db(max(env) / max(mid, 1e-9)), jump=db(max(jump) / max(peak, 1e-9)), seconds=len(x) / RATE)
    base = ref or out
    floor = 10 ** ((base['jump'] + 6) / 20) * peak           # twice the largest jump of the quiet stretch
    events = []
    for i, j in enumerate(jump):
        if j > floor and (not events or i - events[-1][1] > RATE // 20): events.append([i, i, j])
        elif j > floor: events[-1][1] = i; events[-1][2] = max(events[-1][2], j)
    out['events'] = [(round((a + period) / RATE, 2), round(1000.0 * (b - a) / RATE, 1), round(db(j / max(peak, 1e-9)), 1)) for a, b, j in events]
    dips = []; run_ = 0
    for e in env + [mid]:
        if e < mid * 0.708: run_ += 1
        else:
            if run_: dips.append(round(1000.0 * run_ * period / RATE, 1))
            run_ = 0
    out['dips'] = dips
    return out
def told(name, a):
    if a is None: say('      %-30s nothing kept' % name); return
    say('      %-30s %4.1f s at %6.1f dB (peak %5.1f): level from %+5.2f to %+5.2f dB of its middle; stretches 3 dB or more down: %s; largest jump against a period before %6.1f dB of the peak; jumps over twice the quiet stretch\'s: %d%s'
        % (name, a['seconds'], a['level'], a['peak'], a['low'], a['high'], a['dips'] or 'none', a['jump'], len(a['events']), (' at ' + ', '.join('%.2f s (%.1f ms, %.1f dB)' % e for e in a['events'][:14])) if a['events'] else ''))
def state_of(i):
    """the plugin's whole state as a saved band writes it (the band is saved now)"""
    save_now(); root = ET.parse(lr.DATA + '/session.xml').getroot()
    return {int(m.get('id')): m.get('state') for m in root.findall('Member')}[i]
RATE, PERIOD = 48000, 200   # (the tone has a whole number of samples to a period; RATE is read from the copy)
def model_of(state):
    """the plugin's own settings (<appModel>) out of a state as a saved band writes it"""
    outer = unpack(state); a = outer.find(b'<IComponent>') + 12; b = outer.find(b'</IComponent>')
    inner = unpack(outer[a:b].decode().strip()); n = struct.unpack('<I', inner[4:8])[0]
    return ET.fromstring(inner[8:8 + n].decode('utf-8', 'replace').rstrip('\x00'))
def star(i):
    """the plugin's own mark that its preset was changed (the star before the name in its preset box), as its state says it: 'true', 'false' or None"""
    e = model_of(state_of(i)).find('subModels/preset'); return e.get('presetChanged') if e is not None else None
OUTPUT_GAIN = 1   # (the second parameter of all three plugins: the control "turned" below)

if not any(a in sys.argv for a in ('--observe', '--nolly', '--states', '--fresh', '--sound', '--star')):
    os.makedirs(OUT, exist_ok=True); before = shared(); pid = None
    try:
        f = lr.WORK + '/empty_session.xml'; os.makedirs(lr.WORK, exist_ok=True); open(f, 'w', encoding='utf-8').write(EMPTY)
        lr.fixture_band(f, real_plugins=True)
        pid = start_when_free(); time.sleep(2); ids = {}
        for kind, plugin in BAND:
            had = set(rigs()); lr.cmd(a='addMember', type=kind, wait=0.3)
            for _ in range(40):
                new = [i for i in rigs() if i not in had]
                if new: break
                time.sleep(0.25)
            lr.cmd(a='plugin', id=new[0], name=plugin, wait=0.5); lr.cmd(a='input', id=new[0], ch=-1, wait=0.2); ids[plugin] = new[0]
        settle(); G, N, B = ids[TK], ids[NO], ids[DG]
        run('do tab stage', 'size 1440 900', 'wait 600')
        check('the band: Tone King, Nolly and Darkglass running, each on its amp page as it arrives (2, 1, 1)', (page(G), page(N), page(B)) == (2, 1, 1), (page(G), page(N), page(B)))
        say('        the Mac is at its lock screen: %s (a picture taken while locked shows nothing)' % locked())

        say('\n== 1. asked for before the window is made')
        got = [engine('page %d pedals' % i) for i in (G, N, B)]
        check('the pedals page asked of all three, no window yet: shown, and their states say 1, 0, 0', got == ['shown'] * 3 and (page(G), page(N), page(B)) == (1, 0, 0), (got, page(G), page(N), page(B)))
        marks = [star(i) for i in (G, N, B)]
        check('none of the three, newly chosen, marks its preset as changed for that (no star before the name in its preset box)', marks == ['false'] * 3, marks)
        for name, i in (('toneking', G), ('nolly', N), ('darkglass', B)):
            do('activate %d' % i, 200); p = live(); time.sleep(1.0)
            check('%s opened: its own view is in the window (made in %.0f ms)' % (name, p.get('makeMs', -1)), p.get('live'), p.get('state'))
            say('        picture, to be looked at (the pedals, the mark under the pedals\' picture): %s bytes  1-%s-pedals.png' % (picture('1-%s-pedals' % name), name))

        say('\n== 2. asked for with the window in view')
        do('activate %d' % G, 200); live(); time.sleep(0.5)
        t = plug().get('timesLive', 0); move = engine('page %d amp' % G); again, away, p = gone_for(t)
        check('Tone King to its amp: shown, the state says 2, and its view never left the window', move == 'shown' and page(G) == 2 and not again and away == 0.0 and p.get('live'), (move, page(G), again, away))
        time.sleep(0.8); say('        picture (the amp, the mark under the amp): %s bytes  2-toneking-amp.png' % picture('2-toneking-amp'))
        do('activate %d' % B, 200); live(); time.sleep(0.5)
        t = plug().get('timesLive', 0); move = engine('page %d amp' % B); again, away, p = gone_for(t)
        check('Darkglass to its amp page: shown, the state says 1, and its view never left the window', move == 'shown' and page(B) == 1 and not again and away == 0.0 and p.get('live'), (move, page(B), again, away))
        time.sleep(0.8); say('        picture (the preamp pedal, the mark under the second picture): %s bytes  2-darkglass-amp.png' % picture('2-darkglass-amp'))
        do('activate %d' % N, 200); live(); time.sleep(0.5)
        t = plug().get('timesLive', 0); t0 = time.time(); run('do engine page %d amp' % N); again, away, p = gone_for(t); whole = time.time() - t0
        check('Nolly to its amp: the state says 1; its editor was let go and made again (made in %.0f ms, shown %.0f ms after being asked); seen away for %.2f s, back in view %.2f s after the call at the latest' % (p.get('makeMs', -1), p.get('showMs', -1), away, whole),
              page(N) == 1 and p.get('live') and again and away < 1.0, (page(N), p.get('live'), again, away, whole))
        time.sleep(0.8); say('        picture (the amp, the mark under the amp): %s bytes  2-nolly-amp.png' % picture('2-nolly-amp'))
        t = plug().get('timesLive', 0); move = engine('page %d amp' % N); again, away, p = gone_for(t, 2.5)
        check('asked for the page it is on: shown, and nothing is let go', move == 'shown' and not again and away == 0.0 and p.get('live'), (move, again, away))

        say('\n== 3. asked for with the editor kept but not in view')
        do('activate %d' % G, 200); live(); time.sleep(0.5)
        move = engine('page %d pedals' % N); do('activate %d' % N, 200); p = live(); time.sleep(1.0)
        check('Nolly to its pedals while Tone King is in view, then opened: shown, the state says 0, made anew (%.0f ms)' % p.get('makeMs', -1), move == 'shown' and page(N) == 0 and p.get('live'), (move, page(N)))
        say('        picture (the pedals, the mark under the pedals\' picture): %s bytes  3-nolly-pedals.png' % picture('3-nolly-pedals'))

        say('\n== 4. during a take (pretended) the state is not touched')
        lr.cmd(a='pretendTake', on=True, wait=0.3)
        try:
            a = engine('page %d amp' % N); b = engine('page %d pedals' % N); c = engine('page %d pedals' % G)
            check('Nolly asked for its amp: nothing, still on 0; asked for the page it is on: shown; Tone King asked for its pedals: nothing, still on 2',
                  (a, b, c) == ('nothing', 'shown', 'nothing') and page(N) == 0 and page(G) == 2, (a, b, c, page(N), page(G)))
        finally:
            lr.cmd(a='pretendTake', on=False, wait=0.3)

        say('\n== 5. a page turned is not an edit')
        names = [x['name'] for x in lr.get('/params?id=%d' % N).get('presets', [])]; v = lr.get('/values?id=%d' % N)
        say('        Nolly, newly chosen, its page turned three times: preset %s, changed %s' % (v.get('preset'), v.get('presetEdited')))
        lr.cmd(a='preset', id=N, n=1 if v.get('preset') != 1 else 2, wait=1.5); r = rigs()[N]; v = lr.get('/values?id=%d' % N)
        check('a phone loads "%s" over it: loaded, nothing kept to put back (nobody changed a setting), and the page is still 0' % (names[v.get('preset')] if names and (v.get('preset') or -1) >= 0 else v.get('preset')),
              v.get('preset') in (1, 2) and r.get('edited') is False and v.get('page') == 0, (v.get('preset'), r.get('edited'), r.get('editedName'), v.get('page')))
        say('\n== 6. a scene recalled after a page was turned (Engine::readMember)')
        def kept(i): r = rigs()[i]; return (r.get('edited'), r.get('editedName'))
        v = lr.get('/values?id=%d' % G)['v']; to = 0.73 if abs(v[REVERB] - 0.73) > 0.1 else 0.31
        lr.cmd(a='param', id=G, i=REVERB, v=to, wait=0.5); move = engine('keepedited %d Before the page' % G)
        lr.cmd(a='scene', n=-1, wait=0.8)   # (the band kept as scene 1: Tone King with Reverb turned, on the page it shows now)
        was = page(G); turned = engine('page %d %s' % (G, 'pedals' if was != 1 else 'amp')); now = page(G)
        lr.cmd(a='scene', n=0, wait=1.0); v = lr.get('/values?id=%d' % G)
        check('Tone King: Reverb turned, a set kept, the scene saved on page %d, the page turned to %d, the scene recalled: the set is still offered, the page stays where it was turned and Reverb is as it was' % (was, now),
              move == 'kept' and turned == 'shown' and now != was and kept(G) == (True, 'Before the page') and v.get('page') == now and abs(v['v'][REVERB] - to) < 0.01, (move, turned, was, now, kept(G), v.get('page'), v['v'][REVERB]))
        to2 = 0.22 if abs(to - 0.22) > 0.1 else 0.55
        lr.cmd(a='param', id=G, i=REVERB, v=to2, wait=0.5); lr.cmd(a='scene', n=0, wait=1.0); v = lr.get('/values?id=%d' % G)
        check('Reverb turned again and the scene recalled: the scene\'s settings are handed over (Reverb back, the page the scene was saved on) and the set is gone',
              abs(v['v'][REVERB] - to) < 0.01 and v.get('page') == was and kept(G) == (False, ''), (v['v'][REVERB], v.get('page'), kept(G)))
        say('\n== 7. what is heard while a page is asked for: a tone through each, the Main mix kept (nothing is heard: the copy is muted)')
        st = audio(); RATE = int(st.get('deviceRate') or 48000); F = RATE / PERIOD
        lr.cmd(a='preset', id=N, n=0, wait=1.5)   # (Nolly's Default again: the preset part 5 loaded moves the level by itself, a decibel either way, which would hide a small dip)
        def asks(i): return lambda: run('wait 500', *(['do engine page %d pedals' % i, 'wait 500', 'do engine page %d amp' % i, 'wait 500'] * 2 + ['do engine page %d pedals' % i, 'wait 500']))   # (five, so that a page that turns ends on the other one)
        def whole(a, still): return a is not None and not a['dips'] and not a['events'] and a['low'] > still['low'] - 0.5 and a['high'] < still['high'] + 0.5
        for plugin, i in ((DG, B), (TK, G), (NO, N)):
            lr.cmd(a='volume', id=i, db=-24, wait=0.2)   # (far below the Main mix's limiter, which would level a dip out)
            only(i); tone(i, F); time.sleep(2.0); say('   %s (the instrument at %s dB)' % (plugin, rigs()[i].get('db')))
            still = account(kept_while(4.0, lambda: None), PERIOD); told('nothing done', still)
            ok = still is not None and still['level'] > -80 and still['low'] > -1 and still['high'] < 1 and still['jump'] < -20
            # (state_of saves the band by moving the first instrument's level and putting it at 0 dB: Tone King, the first, is
            # measured 24 dB louder from here on, still 14 dB under full scale; its level within each stretch is what counts)
            engine('page %d amp' % i); before_, p0 = state_of(i), page(i); a = account(kept_while(4.5, asks(i)), PERIOD, still); told('a page asked for five times', a); after_ = state_of(i)
            turned = page(i) != p0 and after_ != before_
            if plugin == DG:
                # Darkglass goes silent for a moment whenever it is handed settings, a page among them. The owner accepted that
                # on 2026-12-11 (to revisit if it bothers the band): measured and printed here, not held against it.
                check('Darkglass: a tone comes out steady and its page is turned five times (from %s it ends on %s). Each turn silences it: %s ms 3 dB or more down (accepted by the owner, 2026-12-11; printed, not checked)' % (p0, page(i), a and a['dips']),
                      ok and a is not None and turned, (ok, p0, page(i)))
            else:
                check('%s: a tone comes out steady, its page is turned five times (from %s it ends on %s) and the tone stays whole (no gap, no dip, no jump)' % (plugin, p0, page(i)),
                      ok and whole(a, still) and turned, (ok, a and (a['low'], a['high'], a['dips'], a['events'][:3]), p0, page(i)))
            quiet(i)
        for r in rigs().values(): lr.cmd(a='mute', id=r['id'], on=False)
        say('\n== 8. the plugin\'s own star (its mark that the preset was changed) after presets and page turns')
        def reads(i): v = lr.get('/values?id=%d' % i); return (star(i), v.get('preset'), v.get('presetEdited'))
        def other(i, *not_): return next(n for n in (1, 2, 3) if n != lr.get('/values?id=%d' % i).get('preset') and n not in not_)
        for plugin, i in ((TK, G), (NO, N), (DG, B)):
            short = plugin.split()[0].lower(); say('   %s' % plugin)
            a = other(i); lr.cmd(a='preset', id=i, n=a, wait=1.5); r1 = reads(i); time.sleep(2.0); r1b = reads(i)
            check('a preset loaded by a phone: Live Room says it is not edited, and so does the plugin (no star), then and two seconds later', r1 == ('false', a, False) and r1b == r1, (r1, r1b))
            turned = [engine('page %d %s' % (i, w)) for w in ('pedals', 'amp', 'pedals')]; r2 = reads(i)
            check('its page turned three times: still not edited, no star', turned == ['shown'] * 3 and r2 == ('false', a, False), (turned, r2))
            v = lr.get('/values?id=%d' % i)['v'][OUTPUT_GAIN]; lr.cmd(a='param', id=i, i=OUTPUT_GAIN, v=0.31 if abs(v - 0.31) > 0.1 else 0.62, wait=0.8); r3 = reads(i)
            check('a control turned (Output Gain): edited, and the plugin puts its star there by itself', r3 == ('true', a, True), r3)
            turned = [engine('page %d %s' % (i, w)) for w in ('amp', 'pedals')]; r4 = reads(i)
            check('its page turned twice: the star of a real edit stays, as does Live Room\'s "edited"', turned == ['shown'] * 2 and r4 == ('true', a, True), (turned, r4))
            b = other(i, a); lr.cmd(a='preset', id=i, n=b, wait=1.5); r5 = reads(i); kept5 = rigs()[i].get('edited')
            check('another preset loaded over the edited one (what the designer did): not edited, no star, and the edited set is kept to put back', r5 == ('false', b, False) and kept5 is True, (r5, kept5))
            do('activate %d' % i, 200); live(); time.sleep(1.0); turned = [engine('page %d %s' % (i, w)) for w in ('amp', 'pedals', 'amp')]; time.sleep(2.0); r6 = reads(i)
            check('its page turned three times with its window in view, two seconds on: still not edited, no star', turned == ['shown'] * 3 and r6 == ('false', b, False), (turned, r6))
            time.sleep(0.5); say('        picture, to be looked at (the preset box: the name with no star before it): %s bytes  8-%s-no-star.png' % (picture('8-%s-no-star' % short), short))
        say('   settings handed whole (Engine, presets::handState): an edited set put back, a scene recalled, the band opened again')
        three = (G, N, B); back = {}
        for i in three:
            a = lr.get('/values?id=%d' % i).get('preset'); v = lr.get('/values?id=%d' % i)['v'][OUTPUT_GAIN]
            lr.cmd(a='param', id=i, i=OUTPUT_GAIN, v=0.31 if abs(v - 0.31) > 0.1 else 0.62, wait=0.8); lr.cmd(a='preset', id=i, n=other(i, a), wait=1.5); r1 = reads(i)
            move = engine('editedback %d' % i); time.sleep(1.0); back[i] = (r1[0], r1[2], move, reads(i) == ('true', a, True))
        check('a control turned, another preset loaded (no star), "Put my edited ... back": the edited set is back with the star of its real edit, on all three',
              all(b == ('false', False, 'back', True) for b in back.values()), back)
        for i in three: lr.cmd(a='preset', id=i, n=other(i), wait=1.5)
        save_now(); made = len(ET.parse(lr.DATA + '/session.xml').getroot().findall('Scene')); lr.cmd(a='scene', n=-1, wait=1.0); was = {i: reads(i) for i in three}
        for i in three: lr.cmd(a='preset', id=i, n=other(i), wait=1.5)
        between = {i: reads(i) for i in three}; lr.cmd(a='scene', n=made, wait=2.0); now = {i: reads(i) for i in three}
        check('the band kept as a scene with each on a preset not edited, another preset loaded on each, the scene recalled: each is on the scene\'s preset, not edited, no star',
              all(was[i][0] == 'false' and was[i][2] is False and between[i][1] != was[i][1] and now[i] == was[i] for i in three), (was, between, now))
        save_now(); lr.stop(); time.sleep(1.0); pid = start_when_free(); time.sleep(2); settle(); time.sleep(3.0); again = {i: reads(i) for i in three}
        check('the copy stopped and started, the band opened again: each is on its preset, not edited, no star', all(again[i] == was[i] for i in three), (was, again))
        check('the copy is alive at the end', subprocess.run(['ps', '-o', 'stat=', '-p', str(pid)], capture_output=True, text=True).stdout.strip()[:1] not in ('', 'Z'))
    finally:
        lr.stop()
    time.sleep(0.5); after = shared()
    changed = [f for f in before if after.get(f) != before[f] and not f.endswith('/BoxState')]
    check('the plugins\' own files are as they were (%d files; BoxState is only reported)' % (len(before) - 1), changed == [], changed)

if '--observe' in sys.argv:
    os.makedirs(OUT, exist_ok=True); before = shared(); pid = None
    try:
        f = lr.WORK + '/empty_session.xml'; os.makedirs(lr.WORK, exist_ok=True); open(f, 'w', encoding='utf-8').write(EMPTY)
        lr.fixture_band(f, real_plugins=True)
        pid = start_when_free(); time.sleep(2); ids = {}
        for kind, plugin in BAND:
            had = set(rigs()); lr.cmd(a='addMember', type=kind, wait=0.3)
            for _ in range(40):
                new = [i for i in rigs() if i not in had]
                if new: break
                time.sleep(0.25)
            lr.cmd(a='plugin', id=new[0], name=plugin, wait=0.5); lr.cmd(a='input', id=new[0], ch=-1, wait=0.2); ids[plugin] = new[0]
        settle(); lr.cmd(a='scene', n=-1, wait=0.8); save_now()
        check('a band with Tone King, Nolly and Darkglass, saved with one scene', all(r.get('plugin') and not r.get('error') for r in rigs().values()) and len(rigs()) == 3, {i: r.get('plugin') for i, r in rigs().items()})
    finally:
        lr.stop()
    time.sleep(1.0)

    # the band's file, with other pages: the band itself on Tone King 1, Nolly 0, Darkglass 1; scenes 1 to 6 with page 0 to 5
    # for everyone (a plugin with five pages gets 0 in the last)
    tree = ET.parse(lr.DATA + '/session.xml'); root = tree.getroot()
    def name_of(m): p = m.find('PLUGIN'); return p.get('name') if p is not None else None
    def members(e): return [m for m in e.iter('Member') if name_of(m) in PAGES and m.get('state')]
    was = {name_of(m): page_in(m.get('state')) for m in members(root) if m in list(root)}
    say('        as the plugins arrive, their states say page: %s' % was)
    first = {TK: 1, NO: 0, DG: 1}
    for m in root.findall('Member'):
        if name_of(m) in first and m.get('state'): m.set('state', with_page(m.get('state'), first[name_of(m)]))
    scene = root.findall('Scene')[0]; at = list(root).index(scene)
    for k in range(6):
        s = copy.deepcopy(scene); s.set('name', 'Page %d' % k)
        for m in members(s): m.set('state', with_page(m.get('state'), k if k < PAGES[name_of(m)] else 0))
        root.insert(at + 1 + k, s)
    tree.write(lr.DATA + '/session.xml', encoding='UTF-8', xml_declaration=True)
    again = ET.parse(lr.DATA + '/session.xml').getroot()
    check('the file written again: the band on pages %s, and six more scenes each with one page for everyone' % first,
          {name_of(m): page_in(m.get('state')) for m in again.findall('Member') if name_of(m) in first} == first
          and [sorted(set(page_in(m.get('state')) for m in members(s))) for s in again.findall('Scene')[1:]] == [[0], [1], [2], [3], [4], [0, 5]],
          [sorted(set(page_in(m.get('state')) for m in members(s))) for s in again.findall('Scene')])

    try:
        pid = start_when_free(); time.sleep(2); settle()
        byname = {r.get('plugin'): i for i, r in rigs().items()}
        run('do tab stage', 'size 1440 900', 'wait 600')
        say('        the Mac is at its lock screen: %s (a picture taken while locked shows nothing)' % locked())
        G, N, B = byname[TK], byname[NO], byname[DG]
        say('\n== Tone King: its window made after its state was set to page 1, then scenes with the window open')
        do('activate %d' % G, 200); p = live(); time.sleep(1.0)
        check('Tone King\'s own view is in the window (made in %.0f ms)' % p.get('makeMs', -1), p.get('live'), p.get('state'))
        say('        picture: %s bytes  toneking-made-on-1.png' % picture('toneking-made-on-1'))
        for k in (0, 2, 5, 1):
            lr.cmd(a='scene', n=1 + k, wait=1.5); p = plug()
            say('        scene with page %d recalled, the window open (in the window: %s): %s bytes  toneking-open-to-%d.png' % (k, p.get('live'), picture('toneking-open-to-%d' % k), k))
        say('\n== Nolly: its window made now, after the last scene gave it page 1; then page 0 with the window open')
        do('activate %d' % N, 200); p = live(); time.sleep(1.0)
        check('Nolly\'s own view is in the window (made in %.0f ms)' % p.get('makeMs', -1), p.get('live'), p.get('state'))
        say('        picture: %s bytes  nolly-made-on-1.png' % picture('nolly-made-on-1'))
        lr.cmd(a='scene', n=1 + 0, wait=1.5); say('        scene with page 0 recalled, the window open: %s bytes  nolly-open-to-0.png' % picture('nolly-open-to-0'))
        say('\n== Darkglass: its window made now, after the last scene gave it page 0; then page 1 with the window open')
        do('activate %d' % B, 200); p = live(); time.sleep(1.0)
        check('Darkglass\'s own view is in the window (made in %.0f ms)' % p.get('makeMs', -1), p.get('live'), p.get('state'))
        say('        picture: %s bytes  darkglass-made-on-0.png' % picture('darkglass-made-on-0'))
        lr.cmd(a='scene', n=1 + 1, wait=1.5); say('        scene with page 1 recalled, the window open: %s bytes  darkglass-open-to-1.png' % picture('darkglass-open-to-1'))
        save_now(); now = ET.parse(lr.DATA + '/session.xml').getroot()
        say('        saved at the end, the states say page: %s' % {name_of(m): page_in(m.get('state')) for m in now.findall('Member') if name_of(m) in PAGES})
        check('the copy is alive at the end', subprocess.run(['ps', '-o', 'stat=', '-p', str(pid)], capture_output=True, text=True).stdout.strip()[:1] not in ('', 'Z'))
    finally:
        lr.stop()
    time.sleep(0.5); after = shared()
    changed = [f for f in before if after.get(f) != before[f] and not f.endswith('/BoxState')]
    check('the plugins\' own files are as they were (%d files; BoxState is only reported)' % (len(before) - 1), changed == [], changed)

if '--states' in sys.argv:
    # what else in a plugin's state changes by itself: saved as it arrives, after a page is asked for, after its window
    # is opened, after the page is turned with the window open; every attribute that differs is printed
    def model(state):
        outer = unpack(state); a = outer.find(b'<IComponent>') + 12; b = outer.find(b'</IComponent>')
        inner = unpack(outer[a:b].decode().strip()); n = struct.unpack('<I', inner[4:8])[0]
        return ET.fromstring(inner[8:8 + n].decode('utf-8', 'replace').rstrip('\x00')), outer[:a] + outer[b:]
    def flat(e, path=''):
        out = {}; here = path + '/' + e.tag
        for k, v in e.attrib.items(): out[here + '@' + k] = v
        seen = {}
        for c in e:
            seen[c.tag] = seen.get(c.tag, 0) + 1
            out.update(flat(c, here + ('[%d]' % seen[c.tag] if seen[c.tag] > 1 else '')))
        return out
    def state_of(i):
        save_now(); root = ET.parse(lr.DATA + '/session.xml').getroot()
        return {int(m.get('id')): m.get('state') for m in root.findall('Member')}[i]
    try:
        f = lr.WORK + '/empty_session.xml'; os.makedirs(lr.WORK, exist_ok=True); open(f, 'w', encoding='utf-8').write(EMPTY)
        lr.fixture_band(f, real_plugins=True)
        pid = start_when_free(); time.sleep(2); ids = {}
        for kind, plugin in BAND:
            had = set(rigs()); lr.cmd(a='addMember', type=kind, wait=0.3)
            for _ in range(40):
                new = [i for i in rigs() if i not in had]
                if new: break
                time.sleep(0.25)
            lr.cmd(a='plugin', id=new[0], name=plugin, wait=0.5); lr.cmd(a='input', id=new[0], ch=-1, wait=0.2); ids[plugin] = new[0]
        settle(); run('do tab stage', 'size 1440 900', 'wait 600')
        def reading(i):
            v = lr.get('/values?id=%d' % i); return 'preset %s, edited %s, page %s' % (v.get('preset'), v.get('presetEdited'), v.get('page'))
        for plugin, i in ids.items():
            steps = [('as it arrives', state_of(i), reading(i))]
            time.sleep(3.0); steps.append(('3 s later, nothing done', state_of(i), reading(i)))
            run('do engine page %d %d' % (i, page(i))); time.sleep(1.0); steps.append(('its own state handed back unchanged', state_of(i), reading(i)))
            run('do engine page %d pedals' % i); time.sleep(1.0); steps.append(('pedals asked for, no window', state_of(i), reading(i)))
            do('activate %d' % i, 200); live(); time.sleep(1.5); steps.append(('its window opened', state_of(i), reading(i)))
            run('do engine page %d amp' % i); time.sleep(1.5); steps.append(('amp asked for, window in view', state_of(i), reading(i)))
            say('\n== %s' % plugin)
            for (was, a, ra), (now, b, rb) in zip(steps, steps[1:]):
                (ma, wa), (mb, wb) = model(a), model(b); fa, fb = flat(ma), flat(mb)
                diff = ['%s: %s -> %s' % (k.split('/', 2)[-1], fa.get(k), fb.get(k)) for k in sorted(set(fa) | set(fb)) if fa.get(k) != fb.get(k)]
                say('   %s -> %s: %s; bytes %s, around the settings %s, %d of %d attributes differ%s' % (was, now, rb, 'same' if a == b else 'differ', 'same' if wa == wb else 'DIFFERS', len(diff), len(fb), ''.join('\n        ' + d[:200] for d in diff[:14])))
                if wa != wb:
                    n = next((k for k in range(min(len(wa), len(wb))) if wa[k] != wb[k]), min(len(wa), len(wb)))
                    say('        around: %d and %d bytes, first differ at %d: %r | %r' % (len(wa), len(wb), n, wa[max(0, n - 60):n + 90], wb[max(0, n - 60):n + 90]))
    finally:
        lr.stop()

if '--sound' in sys.argv:
    # What the player hears across a page turn, and what it costs the audio thread. Measured and printed; the only
    # things asserted are that the measurement is one (a tone comes out, steady with nothing done) and the plugins'
    # own files. The copy's output is muted as ever (LIVEROOM_STUDIO_SILENT): a made-up tone stands in for each
    # instrument's input and the Main mix is kept in memory and written to a file.
    #   a. each plugin alone: a steady tone through it, the Main mix kept for 5 s with nothing done, then across ten
    #      page turns a second apart with its window not in view, then across ten with its window in view on the Stage
    #      (Nolly's editor is let go and made again at every turn). Looked for: a gap or dip (the level in windows of
    #      one period of the tone), and a click (each sample against the one a period earlier: nothing, for a
    #      steady tone; a jump of any kind stands out).
    #      The same across its own state handed back unchanged and across its preset loaded again by a phone, to tell
    #      what is the page's doing from what any hand-over of settings does.
    #   b. six amps at once (two of each), all with a tone, Nolly in view: late blocks, underruns and the slowest
    #      block over 15 s with nothing done and over thirty page turns, three times by turns, at the copy's block
    #      size and at 64 samples.
    before = shared(); pid = None
    try:
        f = lr.WORK + '/empty_session.xml'; os.makedirs(lr.WORK, exist_ok=True); open(f, 'w', encoding='utf-8').write(EMPTY)
        lr.fixture_band(f, real_plugins=True)
        pid = start_when_free(); time.sleep(2); made = []
        for kind, plugin in BAND + BAND:
            had = set(rigs()); lr.cmd(a='addMember', type=kind, wait=0.3)
            for _ in range(40):
                new = [i for i in rigs() if i not in had]
                if new: break
                time.sleep(0.25)
            lr.cmd(a='plugin', id=new[0], name=plugin, wait=0.5); lr.cmd(a='input', id=new[0], ch=-1, wait=0.2); made.append((plugin, new[0]))
        settle(); run('do tab stage', 'size 1440 900', 'wait 600')
        for _, i in made: lr.cmd(a='volume', id=i, db=-24, wait=0.1)   # (far below the Main mix's limiter, which would level a dip out)
        st = audio(); RATE = int(st.get('deviceRate') or 48000); PERIOD = 200; F = RATE / PERIOD
        say('the copy\'s device: %s Hz, blocks of %s samples (%.1f ms); the tone is %.0f Hz, %d samples a period; the Mac is at its lock screen: %s'
            % (RATE, st.get('deviceBlock'), 1000.0 * (st.get('deviceBlock') or 0) / RATE, F, PERIOD, locked()))
        def turns(i, n=10, gap=1000):
            first = 'pedals' if page(i) != PAGES_OF[name_of[i]][0] else 'amp'; other = 'amp' if first == 'pedals' else 'pedals'; lines = ['wait 500']
            for k in range(n): lines += ['do engine page %d %s' % (i, first if k % 2 == 0 else other), 'wait %d' % gap]
            return lambda: run(*lines)
        PAGES_OF = {TK: (1, 2), NO: (0, 1), DG: (0, 1)}; name_of = {i: plugin for plugin, i in made}

        say('\n== a. each plugin alone, a steady tone through it')
        for plugin, i in made[:3]:
            only(i); tone(i, F); time.sleep(2.0); say('   %s' % plugin)
            still = account(kept_while(5.0, lambda: None), PERIOD); told('nothing done', still)
            check('%s: a tone comes out and is steady with nothing done (within 1 dB, no jump over -20 dB of the peak)' % plugin, still is not None and still['level'] > -80 and still['low'] > -1 and still['high'] < 1 and still['jump'] < -20, still and (still['level'], still['low'], still['high'], still['jump']))
            p0 = page(i)
            same = ['wait 500'] + ['do engine page %d %d' % (i, p0), 'wait 1000'] * 5   # (presets::showPage with the number it has: the whole state, nothing changed)
            told('its own state handed back x5', account(kept_while(6.5, lambda: run(*same)), PERIOD, still))
            def phone_presets():
                time.sleep(0.5)
                for k in range(4): lr.cmd(a='preset', id=i, n=0, wait=1.0)   # (the preset it is on, loaded again by a phone: the same sound before and after)
            told('its preset loaded again x4 (phone)', account(kept_while(5.5, phone_presets), PERIOD, still))
            a = account(kept_while(11.5, turns(i)), PERIOD, still); told('ten page turns, its window not made', a)
            if plugin != DG:   # (Darkglass's silences are printed above: accepted by the owner on 2026-12-11, to revisit if they bother the band)
                check('%s: its page turned ten times, the tone stays whole (no stretch 3 dB down, no jump over twice the quiet stretch\'s)' % plugin, a is not None and not a['dips'] and not a['events'], a and (a['dips'], a['events'][:3]))
            do('activate %d' % i, 200); live(); time.sleep(1.5)
            still2 = account(kept_while(4.0, lambda: None), PERIOD, still); told('its window in view, nothing done', still2)
            b = account(kept_while(11.5, turns(i)), PERIOD, still); told('ten page turns, window in view', b)
            if plugin != DG: check('%s: the same with its window in view' % plugin, b is not None and not b['dips'] and not b['events'], b and (b['dips'], b['events'][:3]))
            quiet(i)

        say('\n== b. six amps at once, all with a tone: what the audio thread does meanwhile')
        for r in rigs().values(): lr.cmd(a='mute', id=r['id'], on=False)
        for k, (_, i) in enumerate(made): tone(i, F * (1 + k % 3))
        def stretch(name, work, seconds):
            lr.studio('resetCounters', wait=0.3); x0 = audio().get('deviceXruns', 0); t0 = time.time(); work()
            time.sleep(max(0.0, seconds - (time.time() - t0))); st = audio(); blocks = max(1, st.get('blocks', 1))
            say('      %-44s %4.0f s: %s late blocks, underruns %s, device xruns %s, slowest block %s us, mean %.0f us of the %.0f us a block lasts, %d blocks'
                % (name, time.time() - t0, st.get('lateBlocks'), st.get('underruns'), st.get('deviceXruns', 0) - x0, st.get('slowestBlockMicros'), st.get('blockMicros', 0) / blocks, 1e6 * st['deviceBlock'] / st['deviceRate'], blocks))
        def all_turn():
            for _, i in made: turns(i, n=5, gap=300)()
        for block in (None, 64):
            if block:
                lr.studio('device', block=block, wait=3.0); settle()
            st = audio(); say('   blocks of %s samples at %s Hz' % (st.get('deviceBlock'), st.get('deviceRate')))
            do('activate %d' % made[1][1], 200); live(); time.sleep(1.0)   # (Nolly in view: its editor is let go and made again at each of its turns)
            for round_ in range(3):   # (by turns, because whatever else the Mac is doing makes blocks late too)
                stretch('nothing done', lambda: None, 15.0)
                stretch('thirty page turns', all_turn, 15.0)
        for _, i in made: quiet(i)
        check('the copy is alive at the end', subprocess.run(['ps', '-o', 'stat=', '-p', str(pid)], capture_output=True, text=True).stdout.strip()[:1] not in ('', 'Z'))
    finally:
        lr.stop()
    time.sleep(0.5); after = shared()
    changed = [f for f in before if after.get(f) != before[f] and not f.endswith('/BoxState')]
    check('the plugins\' own files are as they were (%d files; BoxState is only reported)' % (len(before) - 1), changed == [], changed)

if '--star' in sys.argv:
    # The finding-out for the star: when does each plugin mark its own preset as changed? Printed at every step: the
    # plugin's mark as its state says it, and Live Room's own reading (preset, edited). Pictures of the preset box go to --out.
    os.makedirs(OUT, exist_ok=True)
    try:
        f = lr.WORK + '/empty_session.xml'; os.makedirs(lr.WORK, exist_ok=True); open(f, 'w', encoding='utf-8').write(EMPTY)
        lr.fixture_band(f, real_plugins=True)
        pid = start_when_free(); time.sleep(2); ids = {}
        for kind, plugin in BAND:
            had = set(rigs()); lr.cmd(a='addMember', type=kind, wait=0.3)
            for _ in range(40):
                new = [i for i in rigs() if i not in had]
                if new: break
                time.sleep(0.25)
            lr.cmd(a='plugin', id=new[0], name=plugin, wait=0.5); lr.cmd(a='input', id=new[0], ch=-1, wait=0.2); ids[plugin] = new[0]
        settle(); run('do tab stage', 'size 1440 900', 'wait 600'); say('the Mac is at its lock screen: %s' % locked())
        def told_(what, i):
            v = lr.get('/values?id=%d' % i); say('      %-58s the plugin\'s mark %-5s | Live Room: preset %s, edited %s, page %s' % (what, star(i), v.get('preset'), v.get('presetEdited'), v.get('page')))
        if '--reopen' in sys.argv:
            # the other ways settings reach a plugin, through Engine and not through presets: a scene recalled, the band opened again
            say('\n== a scene recalled and the band opened again, each plugin on a preset that is not edited')
            for plugin, i in ids.items(): lr.cmd(a='preset', id=i, n=1, wait=1.5); told_('%s: preset 1 loaded' % plugin.split()[0], i)
            lr.cmd(a='scene', n=-1, wait=1.0); say('      (the band kept as a scene)')
            for plugin, i in ids.items(): lr.cmd(a='preset', id=i, n=2, wait=1.5); told_('%s: preset 2 loaded' % plugin.split()[0], i)
            lr.cmd(a='scene', n=0, wait=2.0)
            for plugin, i in ids.items(): told_('%s: the scene recalled' % plugin.split()[0], i)
            for plugin, i in ids.items(): lr.cmd(a='preset', id=i, n=2, wait=1.5); told_('%s: preset 2 loaded' % plugin.split()[0], i)
            save_now(); lr.stop(); time.sleep(1.0); pid = start_when_free(); time.sleep(2); settle(); time.sleep(2.0)
            for plugin, i in ids.items(): told_('%s: the band opened again' % plugin.split()[0], i)
            ids = {}   # (nothing more in this mode)
        for plugin, i in ([] if '--heard' in sys.argv else ids.items()):   # (--heard: only the sound part below)
            short = plugin.split()[0].lower(); say('\n== %s' % plugin)
            told_('as it arrives', i)
            v = lr.get('/values?id=%d' % i)['v'][OUTPUT_GAIN]
            lr.cmd(a='preset', id=i, n=0, wait=1.5); told_('preset 0 loaded by a phone', i)
            run('do engine page %d pedals' % i); time.sleep(0.8); told_('pedals page asked for', i)
            run('do engine page %d amp' % i); time.sleep(0.8); told_('amp page asked for', i)
            lr.cmd(a='param', id=i, i=OUTPUT_GAIN, v=0.31 if abs(v - 0.31) > 0.1 else 0.62, wait=0.8); told_('Output Gain turned (phone)', i)
            run('do engine page %d pedals' % i); time.sleep(0.8); told_('pedals page asked for', i)
            lr.cmd(a='preset', id=i, n=1, wait=1.5); told_('preset 1 loaded by a phone over the edited one', i)
            do('activate %d' % i, 200); live(); time.sleep(1.2); say('      picture: %s bytes  star-%s-after-load.png' % (picture('star-%s-after-load' % short), short))
            run('do engine page %d amp' % i); time.sleep(1.5); told_('amp page asked for, window in view', i)
            say('      picture: %s bytes  star-%s-after-page.png' % (picture('star-%s-after-page' % short), short))
            run('do engine page %d pedals' % i); time.sleep(0.8); told_('pedals page asked for, window in view', i)
            lr.cmd(a='preset', id=i, n=3, wait=0.2); told_('preset 3 loaded, read at once', i); time.sleep(2.0); told_('  the same, 2 s after', i)
            # what does the plugin do with the mark it is handed?
            run('do engine mark %d false' % i); time.sleep(0.3); told_('own state handed back, mark false (0.3 s after)', i); time.sleep(1.5); told_('  the same, 2 s after', i)
            lr.cmd(a='preset', id=i, n=2, wait=1.5); told_('preset 2 loaded over an unedited one', i)
            lr.cmd(a='param', id=i, i=OUTPUT_GAIN, v=0.45, wait=0.8); told_('Output Gain turned (phone)', i)
            run('do engine mark %d false' % i); time.sleep(1.5); told_('own state handed back, mark false, nothing else', i)
            run('do engine page %d amp' % i); time.sleep(0.8); told_('amp page asked for', i)
            run('do engine mark %d true' % i); time.sleep(1.5); told_('own state handed back, mark true', i)
            run('do engine mark %d false' % i); time.sleep(1.5); told_('own state handed back, mark false', i)
            time.sleep(1.0); say('      picture: %s bytes  star-%s-handed-false.png' % (picture('star-%s-handed-false' % short), short))
        # What a preset load costs in sound now that it may hand the settings over twice (the second time to put the mark right):
        # a steady tone through each on its Default, and four times each: the preset it is on loaded again with nothing changed
        # (no value changes, the plugin leaves its mark alone: one hand-over), and a control turned a little and then the
        # preset loaded (the plugin sets its mark: two hand-overs). The control is Output Gain, so the turn itself is a small step in level.
        st = audio(); RATE = int(st.get('deviceRate') or 48000); F = RATE / PERIOD
        say('\n== a preset load, heard (a tone through each; nothing is heard: the copy is muted)')
        for plugin, i in ids.items():
            lr.cmd(a='volume', id=i, db=-24, wait=0.2); only(i); tone(i, F); lr.cmd(a='preset', id=i, n=0, wait=2.0)
            v = lr.get('/values?id=%d' % i)['v'][OUTPUT_GAIN]; still = account(kept_while(4.0, lambda: None), PERIOD); say('   %s' % plugin); told('nothing done', still)
            def same():
                time.sleep(0.5)
                for k in range(4): lr.cmd(a='preset', id=i, n=0, wait=1.2)
            def edited():
                time.sleep(0.5)
                for k in range(4): lr.cmd(a='param', id=i, i=OUTPUT_GAIN, v=v + 0.01, wait=0.6); lr.cmd(a='preset', id=i, n=0, wait=0.9)
            told('the preset it is on loaded x4', account(kept_while(6.5, same), PERIOD, still)); told_('after it', i)
            told('a control turned, the preset loaded x4', account(kept_while(8.0, edited), PERIOD, still)); told_('after it', i); quiet(i)
    finally:
        lr.stop()

if '--fresh' in sys.argv:
    # with no page turned at all: does the first preset a phone loads over a newly chosen plugin keep "edited settings"?
    try:
        f = lr.WORK + '/empty_session.xml'; os.makedirs(lr.WORK, exist_ok=True); open(f, 'w', encoding='utf-8').write(EMPTY)
        lr.fixture_band(f, real_plugins=True)
        pid = start_when_free(); time.sleep(2); ids = {}
        for kind, plugin in BAND:
            had = set(rigs()); lr.cmd(a='addMember', type=kind, wait=0.3)
            for _ in range(40):
                new = [i for i in rigs() if i not in had]
                if new: break
                time.sleep(0.25)
            lr.cmd(a='plugin', id=new[0], name=plugin, wait=0.5); lr.cmd(a='input', id=new[0], ch=-1, wait=0.2); ids[plugin] = new[0]
        settle()
        def model(state):
            outer = unpack(state); a = outer.find(b'<IComponent>') + 12; b = outer.find(b'</IComponent>')
            inner = unpack(outer[a:b].decode().strip()); n = struct.unpack('<I', inner[4:8])[0]
            return ET.fromstring(inner[8:8 + n].decode('utf-8', 'replace').rstrip('\x00'))
        def flat(e, path=''):
            out = {}; here = path + '/' + e.tag
            for k, v in e.attrib.items(): out[here + '@' + k] = v
            seen = {}
            for c in e:
                seen[c.tag] = seen.get(c.tag, 0) + 1
                out.update(flat(c, here + ('[%d]' % seen[c.tag] if seen[c.tag] > 1 else '')))
            return out
        for plugin, i in ids.items():
            f = DRIVE + '/arrived.txt'
            if os.path.exists(f): os.remove(f)
            if not run('do engine arrived %d %s' % (i, f)) or not os.path.exists(f): say('   %s: this build has no `arrived` verb' % plugin); continue
            arrived, now = (open(f).read().split('\n') + ['', ''])[:2]
            if not arrived: say('   %s: no state held from its arrival' % plugin); continue
            fa, fb = flat(model(arrived)), flat(model(now))
            diff = ['%s: %s -> %s' % (k.split('/', 2)[-1], fa.get(k), fb.get(k)) for k in sorted(set(fa) | set(fb)) if fa.get(k) != fb.get(k)]
            say('   %s: the state held from its arrival against its state now, untouched: bytes %s, %d of %d attributes differ%s' % (plugin, 'same' if arrived == now else 'differ', len(diff), len(fb), ''.join('\n        ' + d[:220] for d in diff[:20])))
        for plugin, i in ids.items():
            v = lr.get('/values?id=%d' % i); was = (v.get('preset'), v.get('presetEdited'))
            lr.cmd(a='preset', id=i, n=1 if v.get('preset') != 1 else 2, wait=1.5); r = rigs()[i]; v = lr.get('/values?id=%d' % i)
            say('   %s, untouched (preset %s, edited %s): a phone loads preset %s: kept as edited %s (%s)' % (plugin, was[0], was[1], v.get('preset'), r.get('edited'), r.get('editedName')))
    finally:
        lr.stop()

if '--nolly' in sys.argv:
    # (after --observe, on the band it left: Nolly's marker under the row of page pictures, with the window open and made anew)
    os.makedirs(OUT, exist_ok=True); before = shared()
    try:
        pid = start_when_free(); time.sleep(2); settle()
        byname = {r.get('plugin'): i for i, r in rigs().items()}; G, N, B = byname[TK], byname[NO], byname[DG]
        run('do tab stage', 'size 1440 900', 'wait 600')
        do('activate %d' % N, 200); p = live(); time.sleep(1.0)
        say('        Nolly made (%.0f ms, shown %.0f ms after being asked): %s bytes  nolly2-made.png' % (p.get('makeMs', -1), p.get('showMs', -1), picture('nolly2-made')))
        for k in (0, 2, 4):
            lr.cmd(a='scene', n=1 + k, wait=4.0); say('        page %d with the window open, 4 s later: %s bytes  nolly2-open-to-%d.png' % (k, picture('nolly2-open-to-%d' % k), k))
        do('activate %d' % G, 200); live(); do('activate %d' % B, 200); p = live()
        say('        the other two opened; editors kept now: %s' % p.get('kept'))
        lr.cmd(a='scene', n=1 + 0, wait=2.0)
        do('activate %d' % N, 200); p = live(); time.sleep(1.0)
        say('        Nolly opened again after page 0 was set (made in %.0f ms, shown %.0f ms after being asked; kept %s): %s bytes  nolly2-again-on-0.png' % (p.get('makeMs', -1), p.get('showMs', -1), p.get('kept'), picture('nolly2-again-on-0')))
    finally:
        lr.stop()
    time.sleep(0.5); after = shared()
    changed = [f for f in before if after.get(f) != before[f] and not f.endswith('/BoxState')]
    check('the plugins\' own files are as they were', changed == [], changed)

say('\n%s' % ('all passed' if not fails else '%d FAILED:\n  ' % len(fails) + '\n  '.join(fails)))
sys.exit(1 if fails else 0)

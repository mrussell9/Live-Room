# Neural Amp Modeler, built in (Source/Amp.cpp, docs/nam-plan.md phase 1), in a band: one silent test copy with its own
# data folder and an empty band. The amp sounds and cabs are made by Tests/amp_models.py (random numbers; nothing
# downloaded). Sound is a made-up tone in place of the guitar's input and the Main mix kept in memory: nothing is heard.
#
#   1. the plugin list: first for guitars and basses, not offered to voices, keys or drums; chosen like any plugin
#   2. the phones' /params: its knobs and switches in their groups, and one of them set with `param`; Transpose, a
#      choice of 25 (docs/nam-plan.md 5c), picked as a phone picks it; the Doubler's switch and its Spread in ms
#      (docs/nam-plan.md 5e, step D3), set as a phone sets them
#   3. files added (the test copy's own commands, Amp.h), a file refused
#   4. with no amp sound the guitar is heard; with one it is heard through it; every block a number; Transpose is
#      heard (the tone an octave down) and switched while it plays with no click; the Doubler on, turned and off:
#      how far behind its second take stands, as the amp says it, and no delay reported
#   5. another amp sound while it plays: a short dip, no click
#   6. saved with the band, quit, launched: the same settings byte for byte, the same sound; the band's file names the
#      sounds and holds none; the amp is not in the list of scanned plugins
#   7. scenes: two kept, recalled each way; recalled again, nothing is loaded; recalled during a (pretended) take;
#      each puts its own Transpose back (0 and -2) and its own Doubler (off; on at 12 ms)
#   8. another plugin and back (No plugin; Tone King if it is installed): the amp's settings kept and put back
#   9. presets (the band's own files), "edited", and Put my edited settings back; a preset neither holds nor moves
#      Transpose or the Doubler, and setting one never marks it edited
#  10. a sound that is not on this Mac: silent, said by name, still named in the band's file; found again, it plays
#  11. a band take: the wet track is the amp's sound, the dry track the guitar's own; with the Doubler off the wet
#      file's two sides are the same
#  11b. pedals of the band's own (docs/nam-plan.md 5d), made and put on the board by the test copy's commands: the
#      phones' cards, `param` and hidden parameters, `shape`; heard on and off; quit and launched; scenes; a take
#      pretended; No plugin and back, a saved player; a preset and Put my edited settings back; a pedal's file taken
#      away and found again; a saved pedal deleted (who holds it, the board, the scene and the preset after, mended by
#      the file); a second take, wet with the pedal and dry without; a third with the Doubler on: the wet file's
#      right side is its left 5 to 30 ms later; no file is added during a (pretended) take
#  11c. a take remembers that it was doubled (docs/stage4-plan.md 1.4, step M3), by the amp's own switch: the
#      takes with the Doubler off are not marked; the take with it on is, on its wet clip alone; a take in which
#      it is switched on half way through is; the take after it, switched off again, is not. And a drum plugin
#      with an output for each drum (Superior Drummer 3, if it is installed, for a made-up drummer played by
#      nothing): the tracks of its output pairs are never marked, in a take in which the drummer's whole sound is
#      (the test copy's own switch stands in there: a drum plugin has no Doubler)
#  12. six amps in the engine: what a block takes and how many came late, Full and Lite (printed; the Mac is shared);
#      all six with Transpose on, and switched all the while: the graph's latency as it was, no more late blocks;
#      the same with the Doubler on all six, switched and turned all the while
#      and each with three pedals on its board, the band's room at its limit
#  13. pictures of the guitarist's gear and of the plugin list with the amp chosen (looked at by hand: their paths are printed)
#  14. the Credits window's text: the notices of NeuralAmpModelerCore, nlohmann/json and Eigen
#
#   python3 Tests/amp_band.py
import glob, json, math, os, shutil, subprocess, sys, time, wave
import xml.etree.ElementTree as ET
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import lr, amp_models
HERE = 'this computer' if lr.WIN else 'this Mac'   # (the app's word for the computer it runs on: step W7)

NAME, TK = 'Neural Amp Modeler', 'Tone King Imperial MKII X'
EMPTY = '''<?xml version="1.0" encoding="UTF-8"?>

<LiveRoom masterDb="0.0" directInputs="1" mainOutput="1000" outputCodes="1" bpm="120.0" beatsPerBar="4"
          click="0" velocityForm="3" currentScene="-1" recordStems="1" studioColourBy="0" studioColourScheme="0" anyPlugin="0"/>
'''
DRIVE = lr.WORK + '/drive-ampband'
MADE = lr.WORK + '/amp-band-made'
SHOT = lr.WORK + '/amp-band-window.png'
PERIOD = 200   # a 240 Hz tone at 48 kHz

fails = []
def check(what, ok, detail=''):
    print(('  ok    ' if ok else '  FAIL  ') + what + ((' | ' + str(detail)) if detail != '' else '')); sys.stdout.flush()
    if not ok: fails.append(what)
def say(text=''): print(text); sys.stdout.flush()

def start_when_free():
    for _ in range(900):
        if lr.WIN:   # (Windows: its own list of test copies, never the installed app; docs/windows-port-plan.md 6.1)
            if not lr.running_test_copies(): break
        elif not subprocess.run('ps -axo command | grep "MacOS/Live Room" | grep -v grep | grep build-drums', shell=True, capture_output=True, text=True).stdout.strip(): break
        time.sleep(1)
    shutil.rmtree(DRIVE, ignore_errors=True); os.makedirs(DRIVE); os.environ['LIVEROOM_STUDIO_TEST'] = DRIVE
    return lr.start(wait_for_kit=False)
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
def places(*before):
    f = DRIVE + '/places.json'
    if os.path.exists(f): os.remove(f)
    run(*['do engine ' + l for l in list(before) + ['places ' + f]]); return json.load(open(f))
def rigs(): return {r['id']: r for m in lr.get('/state')['members'] for r in m['rig']}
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
    for _ in range(240):
        r = rigs()[i]
        if (r.get('plugin') or '') == name and not r.get('loading'): break
        time.sleep(0.25)
    return rigs()[i]
def amps(i=0): return lr.get('/amps?id=%d' % i)
def ready(i, n=200):
    """until the amp's sounds have reached the audio thread"""
    for _ in range(n):
        a = amps(i)
        if a.get('isAmp') and not a['loading']: return a
        time.sleep(0.05)
    return amps(i)
def add_file(path, name=''):
    before = amps()['adds']; lr.cmd(a='ampAdd', file=path, name=name, wait=0.1)
    for _ in range(200):
        a = amps()
        if a['adds'] > before: return a['lastAdd']
        time.sleep(0.05)
    raise Exception('nothing was said about ' + path)
def amp_sound(i, sound): lr.cmd(a='ampSound', id=i, sound=sound, wait=0.1); return ready(i)
def cab_sound(i, sound): lr.cmd(a='cabSound', id=i, sound=sound, wait=0.1); return ready(i)
def params(i): return lr.get('/params?id=%d' % i)
def index_of(i, name): return next(p['i'] for p in params(i)['params'] if p['name'] == name)
def value_of(i, name):
    p = params(i); at = [q['name'] for q in p['params']].index(name); return p['v'][at], p['t'][at]
def set_param(i, name, v): lr.cmd(a='param', id=i, i=index_of(i, name), v=v, wait=0.3)
def levels(i): return value_of(i, 'Input level')[1], value_of(i, 'Output level')[1]   # (as the phones read them)
def transpose(i, st): set_param(i, 'Transpose', (st + 12) / 24.0)   # (as a phone picks it: one of 25, n / 24)
def transposed(i):
    """Transpose as the phones read it (/params and /values, which must agree), and as the amp has it, in semitones"""
    p = params(i); at = [q['name'] for q in p['params']].index('Transpose'); v = lr.get('/values?id=%d' % i)
    return (p['t'][at] if v['t'][at] == p['t'][at] and abs(v['v'][at] - p['v'][at]) < 1e-6 else 'not the same'), ready(i)['transpose']
def doubler(i, on, spread=None):
    """the Doubler as a phone sets it: its switch, and Spread in ms (5 to 20: a knob from 0 to 1)"""
    if spread is not None: set_param(i, 'Doubler spread', (spread - 5.0) / 15.0)
    set_param(i, 'Doubler', 1.0 if on else 0.0)
def doubled(i):
    """the Doubler as the phones read it (/params and /values, which must agree) and as the amp has it: (switch, Spread's words, the amp's switch)"""
    p = params(i); names = [q['name'] for q in p['params']]; v = lr.get('/values?id=%d' % i); sw, kn = names.index('Doubler'), names.index('Doubler spread')
    same = all(v['t'][at] == p['t'][at] and abs(v['v'][at] - p['v'][at]) < 1e-6 for at in (sw, kn))
    return (p['v'][sw] >= 0.5, p['t'][kn], ready(i)['doubler']) if same else 'not the same'
def sound_of(settings):
    """the amp's settings without the five that are the player's and not a preset's: Input level, Output level, Transpose, the Doubler and its Spread"""
    import re; return re.sub(r' (input|output|transpose|doubler|doublerSpread)="[^"]*"', '', settings)
def sides_of(path):
    """a recorded file's sides: (channels, left, right, the size of one step of its samples)"""
    w = wave.open(path); data = w.readframes(w.getnframes()); width = w.getsampwidth(); n = w.getnchannels(); full = float(1 << (8 * width - 1))
    side = lambda c: [int.from_bytes(data[i + c * width:i + (c + 1) * width], 'little', signed=True) / full for i in range(0, len(data) - width * n + 1, width * n)]
    return n, side(0), side(n - 1), 1.0 / full
def session(): return ET.fromstring(open(lr.DATA + '/session.xml', encoding='utf-8').read())
def saved():
    t0 = time.time(); i = next(iter(rigs())); lr.cmd(a='volume', id=i, db=-3.0); lr.cmd(a='volume', id=i, db=0.0)
    for _ in range(80):
        time.sleep(0.5)
        if os.path.getmtime(lr.DATA + '/session.xml') > t0: break
    time.sleep(0.3); return session()
def audio(): return lr.get('/state')['studio']

# ---- the sound: a made-up tone in place of the guitar's input, the Main mix kept in memory (the copy is muted)
def tone(i, level=0.1): lr.studio('signal', member=i, mode='sine', level=level, frequency=240.0, period=1, delay=0, wait=0.3)
def quiet(i): lr.studio('signal', member=i, mode='off', period=1, delay=0, wait=0.2)
def kept_while(seconds, work=lambda: None):
    f = lr.WORK + '/amp-band-sound.wav'
    if os.path.exists(f): os.remove(f)
    lr.studio('capture', always=True, seconds=seconds + 3.0, wait=0.3); t0 = time.time(); work()
    time.sleep(max(0.0, seconds - (time.time() - t0))); lr.studio('capture', file=f, wait=0.8)
    try: return list(lr.readwav(f)[0])
    except Exception: return []
def rms(x): return math.sqrt(sum(v * v for v in x) / max(1, len(x)))
def steady(x): return x[PERIOD * 40:len(x) - PERIOD * 8]   # (the first and last moments of the keeping are not the amp's)
def level_now(seconds=1.0):
    x = steady(kept_while(seconds)); return rms(x), all(math.isfinite(v) for v in x), max((abs(v) for v in x), default=0.0)
def step(x): return max((abs(b - a) for a, b in zip(x, x[1:])), default=0.0)
def alive_soon(wanted, n=100):
    """how many models (amp sounds and pedals) are alive in the copy, once the loader has freed what was handed back"""
    for _ in range(n):
        if amps()['modelsAlive'] == wanted: break
        time.sleep(0.05)
    return amps()['modelsAlive']
def hertz(x): return sum(1 for a, b in zip(x, x[1:]) if a < 0 <= b) * 48000.0 / max(1, len(x))   # (a tone's upward crossings of zero)

def main():
    shutil.rmtree(MADE, ignore_errors=True); made = amp_models.write_all(MADE)
    f = lr.WORK + '/empty_session.xml'; open(f, 'w', encoding='utf-8').write(EMPTY)
    lr.fixture_band(f)
    start_when_free(); time.sleep(2)
    # The band's limit as this copy was built (amp::Library::bandRoom), read here and put back wherever the check has
    # moved it. No number is written: docs/nam-plan.md 5e section 18 (22 until P7, which may raise it).
    LIMIT = amps()['room']['limit']

    say('== 1. The plugin list')
    st = lr.get('/state'); offered = st['plugins']
    say('        offered: %s' % {k: v[:3] for k, v in offered.items()})
    check('first in the list for guitars and for basses', offered['Guitar'][:1] == [NAME] and offered['Bass'][:1] == [NAME], (offered['Guitar'][:2], offered['Bass'][:2]))
    check('not offered to voices, keys or drums', all(NAME not in [n.strip() for n in offered[k]] for k in offered if k not in ('Guitar', 'Bass')), list(offered))
    G = add('Guitar'); r = choose(G, NAME)
    check('chosen like any plugin: it is the guitar\'s plugin, running, with no fault', r.get('plugin') == NAME and not r.get('loading') and not r.get('error'), (r.get('plugin'), r.get('error')))
    a = ready(G)
    check('it is the built-in amp, with no amp sound and no cab yet, and nothing to say', a['isAmp'] and a['amp']['id'] == '' and a['cab']['id'] == '' and a['status'] == '', a.get('status'))
    check('no added delay', a['latency'] == 0, a['latency'])
    raw = lr.get('/state', raw=True) + lr.get('/params?id=%d' % G, raw=True)
    check('nothing the phones are sent calls it anything but %s' % NAME, 'Live Room Amp' not in raw and "Live Room's amp" not in raw)

    say('\n== 2. The phones\' /params')
    p = params(G); groups = {}
    for q in p['params']: groups.setdefault(q['group'], []).append((q['name'], q['kind']))
    say('        %s' % groups)
    check('the page is named %s' % NAME, p['plugin'] == NAME, p['plugin'])
    check('Levels: Input level, Gate, Gate on, Output level, Transpose, Doubler, Doubler spread', [n for n, _ in groups.get('Levels', [])] == ['Input level', 'Gate', 'Gate on', 'Output level', 'Transpose', 'Doubler', 'Doubler spread'], groups.get('Levels'))
    check('Pedals / Boost: Boost, Drive, Tight (the Boost\'s own group, now that a board holds more pedals; the pool of their parameters is hidden: nothing else under Pedals)',
          [n for n, _ in groups.get('Pedals / Boost', [])] == ['Boost', 'Drive', 'Tight'] and [g for g in groups if g.startswith('Pedals')] == ['Pedals / Boost'] and len(p['params']) == 17, [g for g in groups if g.startswith('Pedals')])
    check('Amp: Gain, Bass, Middle, Treble, Presence, Volume', [n for n, _ in groups.get('Amp', [])] == ['Gain', 'Bass', 'Middle', 'Treble', 'Presence', 'Volume'], groups.get('Amp'))
    check('Cab: Cab', [n for n, _ in groups.get('Cab', [])] == ['Cab'], groups.get('Cab'))
    check('knobs are knobs, switches are switches, and Transpose is a choice', all(k == ('switch' if n in ('Gate on', 'Boost', 'Cab', 'Doubler') else 'choice' if n == 'Transpose' else 'knob') for g in groups.values() for n, k in g), groups)
    set_param(G, 'Bass', 0.8); v, t = value_of(G, 'Bass')
    check('`param` sets a knob, and it reads as the knob\'s own number', abs(v - 0.8) < 0.001 and t == '8.0', (v, t))
    set_param(G, 'Bass', 0.5)
    (v, t), a = value_of(G, 'Input level'), ready(G)
    check('Input starts at 0 dB, and at 0 dB the settings do not hold it (they are what they were before the knob)', abs(v - 0.5) < 0.001 and t == '0.0 dB' and abs(a['input']) < 1e-6 and 'input=' not in a['settings'], (v, t, a['settings']))
    set_param(G, 'Input level', 0.75); (v, t), a = value_of(G, 'Input level'), ready(G)
    check('`param` sets Input from a phone: +6 dB, and the settings hold it', t == '6.0 dB' and abs(a['input'] - 6.0) < 1e-5 and ' input="6.00"' in a['settings'], (t, a['input'], a['settings']))
    lr.cmd(a='ampInput', id=G, db=-4.5, wait=0.3); (v, t), a = value_of(G, 'Input level'), ready(G)
    check('the test command sets it in dB, and the phones see it', t == '-4.5 dB' and abs(a['input'] + 4.5) < 1e-5 and ' input="-4.50"' in a['settings'], (t, a['input']))
    lr.cmd(a='ampInput', id=G, db=0, wait=0.3)
    q = next(x for x in params(G)['params'] if x['name'] == 'Transpose'); o = q.get('options', [])
    check('Transpose is a choice of 25, "-12" to "+12" with "0" in the middle, in semitones, straight after Output level',
          q['kind'] == 'choice' and len(o) == 25 and (o[0], o[10], o[12], o[14], o[24]) == ('-12', '-2', '0', '+2', '+12') and q['unit'] == 'semitones' and q['i'] == index_of(G, 'Output level') + 1 and abs(q['default'] - 0.5) < 1e-6, (q['i'], q['unit'], o))
    (v, t), a = value_of(G, 'Transpose'), ready(G)
    check('it starts at 0, and at 0 the settings do not hold it (they are what they were before it)', abs(v - 0.5) < 0.001 and t == '0' and a['transpose'] == 0 and a['transposeDelay'] == 0 and 'transpose=' not in a['settings'], (v, t, a['settings']))
    transpose(G, -2); a = ready(G)
    check('`param` sets it as a phone picks it (the eleventh of 25): -2, /params and /values say so, and the settings hold it after output',
          transposed(G) == ('-2', -2) and ' transpose="-2.00" boostOn=' in a['settings'] and ' output="0.00" transpose=' in a['settings'], (transposed(G), a['settings']))
    check('no delay is reported with it on (docs/nam-plan.md 5c.6)', a['latency'] == 0, a['latency'])
    lr.cmd(a='param', id=G, i=q['i'], v=0.43, wait=0.3)
    check('a value between two semitones is the nearer whole one', transposed(G) == ('-2', -2), transposed(G))
    transpose(G, 0); a = ready(G)
    check('back at 0 the settings do not hold it again', transposed(G) == ('0', 0) and 'transpose=' not in a['settings'], (transposed(G), a['settings']))
    # The Doubler (docs/nam-plan.md 5e 9.3): a switch and a knob that reads as a time, after Transpose
    sw = next(x for x in params(G)['params'] if x['name'] == 'Doubler'); kn = next(x for x in params(G)['params'] if x['name'] == 'Doubler spread'); a = ready(G)
    check('the Doubler is a switch, off at the start, and Doubler spread a knob in ms that starts at "6 ms"; they stand after Transpose',
          sw['kind'] == 'switch' and sw['default'] == 0 and kn['kind'] == 'knob' and kn['unit'] == 'ms' and abs(kn['default'] - 1 / 15.0) < 1e-5 and (sw['i'], kn['i']) == (q['i'] + 1, q['i'] + 2) and doubled(G) == (False, '6 ms', False),
          (sw, kn, doubled(G)))
    check('at the start the settings hold neither (they are what they were before it), and the amp says it is off, with no second take behind',
          'doubler' not in a['settings'] and a['doubler'] is False and a['doublerDistanceMs'] == 0 and a['doublerAttacks'] == 0 and a['doublerTurns'] == 0, (a['settings'], a['doublerDistanceMs']))
    doubler(G, True, 12); a = ready(G)
    check('`param` sets both from a phone: on, at "12 ms"; /params and /values say so, and the settings hold them after output and before boostOn',
          doubled(G) == (True, '12 ms', True) and ' output="0.00" doubler="1" doublerSpread="12.00" boostOn=' in a['settings'], (doubled(G), a['settings']))
    check('no delay is reported with it on (it adds none to the played take)', a['latency'] == 0, a['latency'])
    doubler(G, True, 6); a = ready(G)
    check('on at 6 ms the settings hold the switch alone', doubled(G) == (True, '6 ms', True) and ' doubler="1" boostOn=' in a['settings'] and 'doublerSpread' not in a['settings'], a['settings'])
    doubler(G, False); a = ready(G)
    check('off again the settings hold neither', doubled(G) == (False, '6 ms', False) and 'doubler' not in a['settings'], a['settings'])

    say('\n== 3. Files added')
    got = {k: add_file(made[k]) for k in ('a2', 'a2b', 'cab', 'cab2')}
    check('two amp sounds and two cabs are accepted', all(g['ok'] for g in got.values()), {k: (g['ok'], g['error'], g.get('detail')) for k, g in got.items()})
    bad = add_file(made['junk_nam']); heavy = add_file(made['heavy']); other = add_file(made['a1_44k'])
    check('a file that is not an amp sound is refused in a sentence', not bad['ok'] and 'can read' in bad['error'], bad['error'])
    check('one too heavy to play live is refused in a sentence', not heavy['ok'] and 'more computer power' in heavy['error'], (heavy['error'], heavy['costPercent']))
    check('one made for another rate is refused in a sentence', not other['ok'] and '44.1\u00a0kHz' in other['error'], other['error'])
    a = amps(G); A2, A2B, CAB, CAB2 = (got[k]['id'] for k in ('a2', 'a2b', 'cab', 'cab2'))
    check('the list holds them, by name', [s['name'] for s in a['amps']] == ['Script A2 one', 'Script A2 two'] and [s['name'] for s in a['cabs']] == ['cab', 'cab2'], ([s['name'] for s in a['amps']], [s['name'] for s in a['cabs']]))
    check('they are in the band\'s folder under their fingerprints', all(os.path.exists(lr.DATA + '/Amps/' + i + e) for i, e in ((A2, '.nam'), (A2B, '.nam'), (CAB, '.wav'), (CAB2, '.wav'))))
    say('        what each costs alone, measured as it arrived: %s' % {k: round(g['costPercent'], 1) for k, g in got.items() if not g['cab']})

    say('\n== 4. Heard')
    tone(G)
    clean, finite, _ = level_now()
    check('with no amp sound the guitar is heard (never silent)', clean > 0.01 and finite, 'rms %.4f' % clean)
    x = steady(kept_while(1.5)); was_hz = hertz(x); graph_was = audio()['graphLatency']
    transpose(G, -12); x = steady(kept_while(1.5)); down_hz = hertz(x); a = ready(G); down = rms(x)
    check('Transpose at -12, set from a phone, is heard: the 240 Hz tone comes out at 120 Hz, as loud',
          abs(was_hz - 240) < 1.5 and abs(down_hz - 120) < 1.5 and abs(down - clean) < 0.02 * clean and all(math.isfinite(v) for v in x), '%.1f Hz -> %.1f Hz, rms %.4f -> %.4f' % (was_hz, down_hz, clean, down))
    check('its tap stands behind the newest sample (not reported: the amp says 0, and the graph\'s latency is what it was)',
          a['transposeDelay'] > 16 and a['latency'] == 0 and audio()['graphLatency'] == graph_was and a['badBlocks'] == 0, (a['transposeDelay'], a['latency'], graph_was, audio()['graphLatency']))
    def switching():
        time.sleep(0.8)
        for st in (-2, 0, 7, 0, 12, -12, 1, 0, -5):
            lr.cmd(a='param', id=G, i=index_of(G, 'Transpose'), v=(st + 12) / 24.0, wait=0.25)
    x = kept_while(5.5, switching); body = x[PERIOD * 40:len(x) - PERIOD * 8]
    # (the steepest a tone of this level can be at the highest of these shifts, +12: 480 Hz. Anything steeper is a click)
    peak = max((abs(v) for v in body), default=0.0); steepest = peak * 2 * math.pi * 480 / 48000.0
    check('switched nine times while the tone plays (to and from 0, between shifts, +12 to -12 at once): every sample a number, no click (no step larger than 1.2 times a 480 Hz tone\'s)',
          len(body) > 48000 * 3 and all(math.isfinite(v) for v in body) and step(body) <= 1.2 * steepest, 'largest step %.5f against %.5f; loudest %.4f' % (step(body), steepest, peak))
    check('and it is at -5 at the end, with no bad block', transposed(G) == ('-5', -5) and amps(G)['badBlocks'] == 0, transposed(G))
    transpose(G, 0); again, finite, _ = level_now()
    check('back at 0 the guitar is heard as before', finite and abs(again - clean) < 0.005 * clean and ready(G)['transposeDelay'] == 0, 'rms %.5f, was %.5f' % (again, clean))
    doubler(G, True, 8); time.sleep(0.5); a = ready(G); doubled_level, finite, _ = level_now()
    check('the Doubler on at 8 ms while the tone plays: the second take stands 8 to 18 ms behind, the amp reports no delay, the graph\'s latency is what it was, no bad block',
          8 - 0.011 <= a['doublerDistanceMs'] <= 18.011 and a['latency'] == 0 and audio()['graphLatency'] == graph_was and a['badBlocks'] == 0 and finite, (a['doublerDistanceMs'], a['latency'], audio()['graphLatency'], 'rms %.5f, off %.5f' % (doubled_level, clean)))
    turns = a['doublerTurns']; doubler(G, True, 15); time.sleep(0.5); a = ready(G)
    check('Spread turned to 15 ms with nothing struck: one turn counted, and it stands 15 to 25 ms behind', a['doublerTurns'] == turns + 1 and 15 - 0.011 <= a['doublerDistanceMs'] <= 25.011, (a['doublerTurns'] - turns, a['doublerDistanceMs']))
    doubler(G, False, 6); time.sleep(0.3); again, finite, _ = level_now(); a = ready(G)
    check('off again: no second take behind, and the guitar is heard as before', a['doublerDistanceMs'] == 0 and finite and abs(again - clean) < 0.005 * clean, (a['doublerDistanceMs'], 'rms %.5f, was %.5f' % (again, clean)))
    a = amp_sound(G, A2); with_amp, finite, peak = level_now()
    check('an amp sound made by the script is chosen and loaded', a['amp']['id'] == A2 and a['amp']['name'] == 'Script A2 one' and not a['amp']['missing'] and a['status'] == '', a['amp'])
    check('the guitar is heard through it: not silent, every sample a number', with_amp > 0.0005 and finite and abs(with_amp - clean) > 1e-4, 'rms %.4f (clean %.4f), peak %.4f' % (with_amp, clean, peak))
    check('no block was replaced by silence', amps(G)['badBlocks'] == 0, amps(G)['badBlocks'])
    a = cab_sound(G, CAB); with_cab, finite, _ = level_now()
    check('a cab is chosen and changes the sound', a['cab']['id'] == CAB and finite and abs(with_cab - with_amp) > 1e-5, 'rms %.5f -> %.5f' % (with_amp, with_cab))
    set_param(G, 'Gain', 0.9); louder, _, _ = level_now(); set_param(G, 'Gain', 0.5)
    check('Gain, set from a phone, changes what is heard', abs(louder - with_cab) > 0.02 * with_cab, 'rms %.5f -> %.5f' % (with_cab, louder))
    amps(G); time.sleep(0.4); meter_zero = amps(G)['inputPeak']
    set_param(G, 'Input level', 1.0); hotter, finite, _ = level_now(); amps(G); time.sleep(0.4); meter_hot = amps(G)['inputPeak']; set_param(G, 'Input level', 0.5)
    check('Input, set from a phone, changes what is heard (+12 dB into the amp sound)', finite and abs(hotter - with_cab) > 0.02 * with_cab, 'rms %.5f -> %.5f' % (with_cab, hotter))
    check('the amp\'s input meter reads the guitar before Input: the same at 0 dB and at +12 dB', meter_zero > 0.01 and abs(meter_hot - meter_zero) < 0.02 * meter_zero, (meter_zero, meter_hot))

    say('\n== 5. Another amp sound while it plays')
    cab_sound(G, '')   # (a cab rings on through the dip, as a real one does: the dip itself is looked at without one)
    before = amps(G)['swaps']
    x = kept_while(3.0, lambda: (time.sleep(1.2), lr.cmd(a='ampSound', id=G, sound=A2B, wait=0.0)))
    head, tail = x[PERIOD * 40:PERIOD * 200], x[len(x) - PERIOD * 200:len(x) - PERIOD * 8]
    usual = max(step(head), step(tail)); during = step(x[PERIOD * 40:len(x) - PERIOD * 8])
    windows = [max(abs(v) for v in x[i:i + PERIOD // 2]) for i in range(PERIOD * 40, len(x) - PERIOD * 8, 10)]   # (half a period always holds a peak)
    low = min(windows); loud = min(max(abs(v) for v in head), max(abs(v) for v in tail))
    dipped = sum(1 for w in windows if w < 0.5 * loud) * 10 / 48.0
    a = ready(G)
    check('the other sound is playing', a['amp']['id'] == A2B and a['swaps'] > before and abs(rms(tail) - rms(head)) > 1e-5, 'rms %.5f -> %.5f' % (rms(head), rms(tail)))
    check('every sample a number', all(math.isfinite(v) for v in x))
    check('no click: no step from one sample to the next larger than 1.6 times the steady sound\'s', during <= 1.6 * usual + 1e-7, 'largest %.5f against %.5f' % (during, usual))
    check('the old sound is faded right out before the new one comes in (the quietest 2 ms is under a third of the quieter sound)', low < 0.3 * loud, 'quietest %.6f of %.5f' % (low, loud))
    check('the dip is short (under 40 ms below half level)', 0 < dipped < 40, '%.1f ms' % dipped)
    cab_sound(G, CAB)

    say('\n== 6. Saved, quit, launched')
    set_param(G, 'Treble', 0.63); set_param(G, 'Boost', 1.0); set_param(G, 'Input level', 0.75); set_param(G, 'Output level', 0.5)   # (+6 dB in, -6 dB out)
    was = ready(G); level_was, _, _ = level_now()
    root = saved(); m = root.find('Member'); plugin = m.find('PLUGIN')
    check('the band\'s file names the plugin by our own format', plugin is not None and plugin.get('name') == NAME and plugin.get('format') == 'Live Room', plugin.attrib if plugin is not None else None)
    check('its settings in the band\'s file are small', 0 < len(m.get('state') or '') < 2000, len(m.get('state') or ''))
    lr.stop(); time.sleep(1)
    listed = open(lr.DATA + '/plugins.xml', encoding='utf-8').read() if os.path.exists(lr.DATA + '/plugins.xml') else ''
    check('it is not in the list of scanned plugins (so not offered to the Studio\'s tracks)', NAME not in listed)
    start_when_free(); settle(); now = ready(G, 400); tone(G); level_is, finite, _ = level_now()
    check('after a launch the guitar has %s, running' % NAME, rigs()[G].get('plugin') == NAME and not rigs()[G].get('error'), rigs()[G].get('plugin'))
    check('the settings are the same, byte for byte, Input at +6 dB and Output at -6 dB among them', now['settings'] == was['settings'] and ' input="6.00"' in now['settings'] and ' output="-6.00"' in now['settings'] and abs(now['input'] - 6.0) < 1e-5, (was['settings'], now['settings']))
    check('the amp sound and the cab are loaded again', now['amp']['id'] == A2B and now['cab']['id'] == CAB and not now['amp']['missing'] and now['status'] == '', (now['amp'], now['cab'], now['status']))
    check('it sounds as it did', finite and abs(level_is - level_was) < 0.02 * level_was, 'rms %.5f, was %.5f' % (level_is, level_was))

    say('\n== 7. Scenes')
    lr.cmd(a='scene', n=-1, wait=1.0); first = ready(G)['settings']
    amp_sound(G, A2); cab_sound(G, CAB2); set_param(G, 'Gain', 0.3); set_param(G, 'Boost', 0.0); set_param(G, 'Input level', 0.5); set_param(G, 'Output level', 0.75)   # (0 dB in, +3 dB out)
    transpose(G, -2)   # (the second scene is the song played a whole step down)
    doubler(G, True, 12)   # (and doubled)
    lr.cmd(a='scene', n=-1, wait=1.0); second = ready(G)['settings']
    check('the first scene, kept with the Doubler off, does not hold it; the second holds it on at 12 ms, after transpose', 'doubler' not in first and ' transpose="-2.00" doubler="1" doublerSpread="12.00" boostOn=' in second, (first, second))
    check('the first scene, kept at Transpose 0, does not hold it; the second holds -2', 'transpose=' not in first and ' transpose="-2.00"' in second, (first, second))
    check('two scenes kept, with different amp sounds, cabs and knobs', first != second and A2B in first and A2 in second and CAB2 in second)
    check('the first holds Input at +6 dB; the second, at 0 dB, does not hold it', ' input="6.00"' in first and 'input=' not in second, (first, second))
    lr.cmd(a='scene', n=0, wait=1.0); a = ready(G); swaps = a['swaps']; level_first, finite, _ = level_now()
    check('the first scene recalled: its settings byte for byte, its sounds loaded', a['settings'] == first and a['amp']['id'] == A2B and a['cab']['id'] == CAB, a['settings'])
    check('and Input is back at +6 dB, Output at -6 dB (a scene holds the player\'s levels)', abs(a['input'] - 6.0) < 1e-5 and levels(G) == ('6.0 dB', '-6.0 dB'), (a['input'], levels(G)))
    check('and it sounds as it did when kept', finite and abs(level_first - level_is) < 0.02 * level_is, 'rms %.5f, was %.5f' % (level_first, level_is))
    check('and Transpose is back at 0 (settings that do not hold it mean 0)', transposed(G) == ('0', 0), transposed(G))
    check('and the Doubler is off, Spread at 6 ms (settings that do not hold them mean that)', doubled(G) == (False, '6 ms', False), doubled(G))
    lr.cmd(a='scene', n=0, wait=1.0); a = ready(G)
    check('recalled again: nothing is loaded again', a['swaps'] == swaps and a['settings'] == first, (swaps, a['swaps']))
    lr.cmd(a='scene', n=1, wait=1.0); a = ready(G)
    check('the second scene recalled', a['settings'] == second and a['amp']['id'] == A2, a['settings'])
    check('and Input is back at 0 dB (settings that do not hold it mean 0 dB), Output at +3 dB', abs(a['input']) < 1e-6 and levels(G) == ('0.0 dB', '3.0 dB'), (a['input'], levels(G)))
    check('and Transpose is back at -2', transposed(G) == ('-2', -2), transposed(G))
    check('and the Doubler is on at 12 ms', doubled(G) == (True, '12 ms', True), doubled(G))
    lr.cmd(a='pretendTake', on=True, wait=0.3); lr.cmd(a='scene', n=0, wait=1.0); a = ready(G)
    check('during a take a scene that changes only the amp\'s settings, amp sound included, is recalled', a['settings'] == first, a['settings'])
    check('Transpose with it: 0 again', transposed(G) == ('0', 0), transposed(G))
    check('and the Doubler: off again', doubled(G) == (False, '6 ms', False), doubled(G))
    lr.cmd(a='plugin', id=G, name='', wait=0.6)
    check('during a take the amp cannot be taken away (as any plugin)', rigs()[G].get('plugin') == NAME, rigs()[G].get('plugin'))
    lr.cmd(a='pretendTake', on=False, wait=0.3)

    say('\n== 8. Another plugin and back')
    r = choose(G, '')
    check('No plugin: the amp\'s settings are kept with the guitar', r.get('plugin') == '' and r.get('kept') == [NAME], (r.get('plugin'), r.get('kept')))
    r = choose(G, NAME); a = ready(G)
    check('chosen again: the same settings, the sounds loaded', a['settings'] == first and a['amp']['id'] == A2B and r.get('kept') == [], (a['settings'], r.get('kept')))
    choose(G, ''); p = places('putback %d' % G); settle(); a = ready(G)
    check('Put it back (%s): the same' % p['lastMove'], p['lastMove'] == 'chosen' and a.get('settings') == first, a.get('settings'))
    if any(n.strip() == TK for n in offered['Guitar']):
        r = choose(G, TK)
        check('Tone King chosen: the amp\'s settings are the ones kept', r.get('plugin') == TK and not r.get('error') and r.get('kept') == [NAME], (r.get('plugin'), r.get('error'), r.get('kept')))
        p = places('putback %d' % G); settle(); r = rigs()[G]; a = ready(G)
        check('Put %s back: its settings and sounds, and Tone King\'s set is the one kept now' % NAME,
              p['lastMove'] == 'chosen' and r.get('plugin') == NAME and r.get('kept') == [TK] and a.get('settings') == first, (r.get('plugin'), r.get('kept'), a.get('settings')))
    else:
        say('        (Tone King is not installed: the amp against a real plugin was not tried)')
    tone(G); back, finite, _ = level_now()
    check('and it sounds as it did', finite and abs(back - level_first) < 0.02 * level_first, 'rms %.5f, was %.5f' % (back, level_first))

    say('\n== 9. Presets, edited, Put my edited settings back')
    transpose(G, -2)   # (the player is a whole step down when the preset is saved)
    doubler(G, True, 9)   # (and doubled, at 9 ms)
    lr.cmd(a='ampPreset', id=G, name='Test crunch', wait=0.5); p = params(G)
    check('a preset saved is the band\'s own file', os.path.exists(lr.DATA + '/Amp presets/Test crunch.xml'))
    check('the phones are told of it, and that the amp is on it, unedited', [q['name'] for q in p.get('presets', [])] == ['Test crunch'] and p.get('preset') == 0 and p.get('presetEdited') is False, (p.get('presets'), p.get('preset'), p.get('presetEdited')))
    text = open(lr.DATA + '/Amp presets/Test crunch.xml', encoding='utf-8').read(); was = levels(G)
    check('saved at %s in and %s out, the preset\'s file holds neither level (they are the player\'s), and holds the knobs' % was, was == ('6.0 dB', '-6.0 dB') and 'input=' not in text and 'output=' not in text and ' treble="6.30"' in text, text[-300:])
    check('saved at Transpose -2, the preset\'s file holds no transpose (it is the player\'s too); the player\'s settings hold it', 'transpose' not in text and ' transpose="-2.00"' in ready(G)['settings'] and transposed(G) == ('-2', -2), transposed(G))
    check('saved with the Doubler on at 9 ms, the preset\'s file holds neither (they are the player\'s too); the player\'s settings hold both',
          'doubler' not in text and ' doubler="1" doublerSpread="9.00"' in ready(G)['settings'] and doubled(G) == (True, '9 ms', True), doubled(G))
    doubler(G, True, 17); p = params(G)
    check('Spread turned from a phone (17 ms): the preset is not edited, and the player\'s settings hold it', p.get('preset') == 0 and p.get('presetEdited') is False and ' doublerSpread="17.00"' in ready(G)['settings'], (p.get('presetEdited'), doubled(G)))
    transpose(G, -5); p = params(G)
    check('another Transpose picked from a phone (-5): the preset is not edited, and the player\'s settings hold it', p.get('preset') == 0 and p.get('presetEdited') is False and transposed(G) == ('-5', -5) and ' transpose="-5.00"' in ready(G)['settings'], (p.get('presetEdited'), transposed(G)))
    set_param(G, 'Input level', 0.25); set_param(G, 'Output level', 0.75); p = params(G); a = ready(G)
    check('Input and Output turned from a phone (-6 dB, +3 dB): the preset is not edited, and the player\'s settings hold them', p.get('presetEdited') is False and levels(G) == ('-6.0 dB', '3.0 dB') and ' input="-6.00"' in a['settings'] and ' output="3.00"' in a['settings'], (p.get('presetEdited'), levels(G)))
    set_param(G, 'Middle', 0.9); amp_sound(G, A2); p = params(G); edited = ready(G)['settings']
    check('a knob turned and another amp sound: edited', p.get('preset') == 0 and p.get('presetEdited') is True, (p.get('preset'), p.get('presetEdited')))
    lr.cmd(a='preset', id=G, n=0, wait=1.0); a = ready(G); p = params(G)
    check('the preset loaded from a phone: its settings and its amp sound, unedited', p.get('presetEdited') is False and a['amp']['id'] == A2B and abs(value_of(G, 'Middle')[0] - 0.5) < 0.001, (p.get('presetEdited'), a['amp']))
    check('and the preset moved neither level: still -6 dB in and +3 dB out', levels(G) == ('-6.0 dB', '3.0 dB') and params(G).get('presetEdited') is False, levels(G))
    check('nor Transpose: still -5', transposed(G) == ('-5', -5) and ' transpose="-5.00"' in a['settings'], transposed(G))
    check('nor the Doubler: still on at 17 ms, and the preset unedited', doubled(G) == (True, '17 ms', True) and params(G).get('presetEdited') is False, doubled(G))
    set_param(G, 'Input level', 0.5); set_param(G, 'Output level', 2 / 3)   # (the player turns both after the preset: 0 dB and 0 dB)
    transpose(G, 3)                                                         # (and picks another Transpose: +3)
    doubler(G, False, 7)                                                    # (and switches the Doubler off, Spread at 7 ms)
    q = places('editedback %d' % G); a = ready(G)
    check('Put my edited settings back (%s): the edited sound, every knob of it byte for byte, with its amp sound' % q['lastMove'],
          q['lastMove'] == 'back' and sound_of(a['settings']) == sound_of(edited) and abs(value_of(G, 'Middle')[0] - 0.9) < 0.001 and a['amp']['id'] == A2, a['settings'])
    check('and Input and Output stay as the player has them now (0 dB and 0 dB), not as they were kept (-6 dB and +3 dB)', levels(G) == ('0.0 dB', '0.0 dB') and 'input=' not in a['settings'] and ' output="0.00"' in a['settings'], (levels(G), a['settings']))
    check('and so does Transpose: +3 as now, not the -5 kept', transposed(G) == ('+3', 3) and ' transpose="3.00"' in a['settings'], transposed(G))
    check('and so does the Doubler: off at 7 ms as now, not on at 17 ms as it was kept', doubled(G) == (False, '7 ms', False) and ' doublerSpread="7.00"' in a['settings'] and ' doubler=' not in a['settings'], (doubled(G), a['settings']))
    transpose(G, 0); doubler(G, False, 6); p = params(G)
    check('back at 0, and Spread at 6 ms, the settings hold none of them, and the preset is as edited as it was', 'transpose=' not in ready(G)['settings'] and 'doubler' not in ready(G)['settings'] and p.get('presetEdited') is True, (ready(G)['settings'], p.get('presetEdited')))

    say('\n== 10. A sound that is not on this Mac')
    saved(); lr.stop(); time.sleep(1)
    os.replace(lr.DATA + '/Amps/' + A2 + '.nam', lr.WORK + '/amp-band-away.nam')   # (replace: Windows' rename will not overwrite the copy a run before left; the Mac's does)
    start_when_free(); settle(); a = ready(G, 400); tone(G); level, finite, peak = level_now()
    check('the plugin itself runs (nothing is "missing on this Mac")', rigs()[G].get('plugin') == NAME and not rigs()[G].get('error'), rigs()[G].get('error'))
    check('it says which sound, by its name', a['amp']['missing'] and 'Script A2 one' in a['status'] and 'not on ' + HERE in a['status'], a['status'])
    check('the guitar is silent (never another sound in its place)', peak == 0.0, peak)
    check('the settings still name it', A2 in a['settings'] and 'Script A2 one' in a['settings'], a['settings'])
    root = saved(); check('and so does the band\'s file after a save', len(root.find('Member').get('state') or '') > 0 and ready(G)['settings'] == a['settings'])
    again = add_file(lr.WORK + '/amp-band-away.nam'); a = amp_sound(G, A2); level, finite, _ = level_now()
    check('the file found again (whatever it is called): the same sound, and it plays', again['ok'] and again['id'] == A2 and not a['amp']['missing'] and a['status'] == '' and level > 0.0005 and finite, (again, a['status'], level))

    say('\n== 11. A band take: wet and dry')
    wet_plain = None
    lr.cmd(a='input', id=G, ch=0, wait=0.2); tone(G)
    lr.cmd(a='countIn', bars=0, wait=0.2); lr.cmd(a='bandRecord', tag=1, wait=1.0)
    band = lr.get('/state')['band']
    check('the take starts', band.get('recordingBand') is True, (band.get('message'), band.get('result')))
    time.sleep(2.5); lr.cmd(a='bandStop', tag=2, wait=1.5); lr.cmd(a='volume', id=G, db=-1.0, wait=1.5)
    files = glob.glob(lr.DATA + '/Projects/*/project.xml')
    check('the song is written', len(files) == 1, files)
    if len(files) == 1:
        project = ET.fromstring(open(files[0], encoding='utf-8').read()); folder = os.path.dirname(files[0])
        # (a player's tracks: since docs/stage4-plan.md step M4 every song also has a Song master, an audio track of no player with no clips)
        tracks = {t.get('source'): t for t in project.findall('TRACK') if t.get('kind') == 'audio' and t.get('member')}
        def heard(source):
            t = tracks.get(source); c = t.find('CLIP') if t is not None else None
            if c is None or not c.get('file'): return None
            w = wave.open(folder + '/media/' + c.get('file')); data = w.readframes(w.getnframes()); width = w.getsampwidth(); n = w.getnchannels()
            one = [int.from_bytes(data[i:i + width], 'little', signed=True) / float(1 << (8 * width - 1)) for i in range(0, len(data), width * n)]
            return {'channels': n, 'seconds': w.getnframes() / w.getframerate(), 'rms': rms(one[4800:-4800])}
        wet, dry = heard('wet'), heard('dry'); wet_plain = wet
        say('        wet %s, dry %s' % (wet, dry))
        check('the dry track is the guitar\'s own (the tone, as it went in)', dry is not None and dry['channels'] == 1 and abs(dry['rms'] - 0.1 / math.sqrt(2)) < 0.01, dry)
        check('the wet track is the amp\'s sound: heard, and not the dry one', wet is not None and wet['rms'] > 0.0003 and abs(wet['rms'] - dry['rms']) > 0.005, wet)
        check('both are as long as each other (the amp adds no delay to line up)', wet is not None and dry is not None and abs(wet['seconds'] - dry['seconds']) < 0.01)
        if wet is not None:
            n, left, right, _ = sides_of(folder + '/media/' + tracks['wet'].find('CLIP').get('file'))
            check('with the Doubler off the wet file\'s two sides are the same, sample for sample (%d channel%s)' % (n, '' if n == 1 else 's'), left == right and len(left) > 48000, n)
    lr.cmd(a='input', id=G, ch=-1, wait=0.2)

    say('\n== 11b. Pedals of the band\'s own (docs/nam-plan.md 5d): made and put on the board by test commands (no page yet)')
    pmade = amp_models.write_pedals(MADE + '/pedals')
    def add_pedal(path, **look):
        before = amps()['pedalAdds']; lr.cmd(a='pedalAdd', file=path, wait=0.1, **look)
        for _ in range(200):
            a = amps()
            if a['pedalAdds'] > before: return a['lastPedal']
            time.sleep(0.05)
        raise Exception('nothing was said about ' + path)
    def board(i, *ids):
        lr.cmd(a='board', id=i, ids=','.join(ids), wait=0.3); a = ready(i); return a['lastBoard'], a
    def on_board(a): return ['boost' if e['boost'] else e['id'] for e in a['board']]
    def entry(a, pid): return next((e for e in a['board'] if e['id'] == pid), {})
    def states(a): return [e['state'] for e in a['board']]
    def card(i, name): return [(q['name'], q['kind'], q['i']) for q in params(i)['params'] if q['group'] == 'Pedals / ' + name]
    def saved_pedal(pid): return next((x for x in amps()['pedals'] if x['id'] == pid), None)
    def gone(path, n=100):
        for _ in range(n):
            if not os.path.exists(path): return True
            time.sleep(0.05)
        return False
    lr.cmd(a='volume', id=G, db=0.0, wait=0.5)   # (the take above left the guitar at -1 dB to have the band's file written)
    amp_sound(G, A2); tone(G); plain, finite, _ = level_now(); graph_plain = audio()['graphLatency']
    a = ready(G); shape0 = a['shape']; count0 = len(params(G)['params']); used0 = a['room']['used']
    check('before any pedal: the board is the Boost alone, the settings hold no <Board>, the phones are shown fifteen parameters and no pedal\'s card',
          on_board(a) == ['boost'] and '<Board' not in a['settings'] and count0 == 17 and not [q for q in params(G)['params'] if q['group'].startswith('Pedals / ') and q['group'] != 'Pedals / Boost'], (on_board(a), count0))
    check('the band\'s room counts the guitar\'s amp sound (%.2f of %.0f)' % (a['room']['used'], a['room']['limit']), a['room']['limit'] == LIMIT > 0 and 0 < used0 < 12 and abs(a['roomTaken'] - used0) < 1e-9 and not a['room']['overFull'], a['room'])
    green = add_pedal(pmade['drive_a'], name='Green Drive', knobs='drive,tone', paint='racing-green', knobStyle='black', light='green')
    red = add_pedal(pmade['drive_b'], name='Red Fuzz', knobs='drive,tone', paint='signal-red', knobStyle='cream', light='red')
    two = add_pedal(pmade['two_sizes'], knobs='blend')
    check('three files are made into saved pedals', all(x['ok'] and not x['known'] for x in (green, red, two)), [(x['ok'], x['error'], x.get('detail')) for x in (green, red, two)])
    GREEN, RED, TWO = green['id'], red['id'], two['id']
    check('one with no name given takes the name its file carries', two['name'] == 'Script two sizes', two['name'])
    heavy_pedal = add_pedal(made['heavy'], name='Heavy'); twice = add_pedal(pmade['drive_a'], name='Another name')
    check('one too heavy is refused in a sentence, as an amp sound is', not heavy_pedal['ok'] and 'more computer power' in heavy_pedal['error'] and 'pedal' in heavy_pedal['error'], heavy_pedal['error'])
    check('the same file again is the pedal the band has', twice['ok'] and twice['known'] and twice['knownAs'] == 'Green Drive' and len(amps()['pedals']) == 3, (twice['known'], twice['knownAs']))
    ix = open(lr.DATA + '/Pedals/index.xml', encoding='utf-8').read(); root = ET.fromstring(ix); gx = next(e for e in root.findall('Pedal') if e.get('id') == GREEN)
    check('Pedals/index.xml as written: three pedals, each with its file; Green Drive with its name, paint, knobs, knob style, light, cost and what the file says',
          len(root.findall('Pedal')) == 3 and all(e.find('File') is not None and e.find('File').get('id') == e.get('id') for e in root.findall('Pedal'))
          and (gx.get('name'), gx.get('paint'), gx.get('knobs'), gx.get('knobStyle'), gx.get('light'), gx.get('gear')) == ('Green Drive', 'racing-green', 'drive,tone', 'black', 'green', 'pedal') and float(gx.get('cost')) > 0, gx.attrib)
    check('their files are in the band\'s folder, Pedals, under their fingerprints', all(os.path.exists(lr.DATA + '/Pedals/' + i + '.nam') for i in (GREEN, RED, TWO)))
    say('        what each costs alone, as a pedal plays it: %s' % {x['name']: round(x['costPercent'], 2) for x in (green, red, two)})
    # What a file costs is measured by the loader, a low-priority thread that has been asleep, beside this copy's own
    # engine (docs/nam-plan.md 5d 15, "The band's room"): the figure must not depend on the moment. One file made into
    # a pedal and deleted again, six times over (a deleted pedal added again is measured again).
    # (what counts, 5d 15b: the file's figure times this Mac's reference over the reference's figure beside it)
    costs, timed, beside, ref_timed = [], [], [], []
    for _ in range(6):
        x = add_pedal(pmade['measured'], name='Measured'); costs.append(x['costPercent'] if x['ok'] else -1); timed.append(x.get('timed', -1)); beside.append(x.get('beside', -1)); ref_timed.append(x.get('referenceTimed', -1))
        lr.cmd(a='pedalRemove', pedal=x['id'], wait=0.5)
    check('one file measured six times by this copy\'s loader: what counts, the highest no more than 1.15 times the lowest', min(costs) > 0 and max(costs) <= 1.15 * min(costs) and len(amps()['pedals']) == 3,
          '%s; highest over lowest %.3f' % (', '.join('%.3f' % c for c in costs), max(costs) / max(1e-9, min(costs))))
    a = amps(); mac_ref = a['reference']
    say('        as timed %s; the reference beside it %s; this Mac\'s reference %.3f (%.1f us a piece of 64) on a %s'
        % (', '.join('%.3f' % c for c in timed), ', '.join('%.3f' % c for c in beside), mac_ref, mac_ref * 13.3333, a['mac']))
    say('        the reference\'s own lowest window in each %s' % ', '.join('%.3f' % c for c in ref_timed))
    check('the reference is timed beside every file and this Mac\'s is the lowest it has given: no higher than it was timed at in any of the six, and no file counts more than it was timed',
          mac_ref > 0 and min(ref_timed) > 0 and mac_ref <= min(ref_timed) + 1e-9 and all(c <= t + 1e-9 for c, t in zip(costs, timed)), (mac_ref, min(ref_timed)))
    px = ET.fromstring(open(lr.DATA + '/Pedals/index.xml', encoding='utf-8').read()); ax = ET.fromstring(open(lr.DATA + '/Amps/index.xml', encoding='utf-8').read())
    check('both indexes say how their costs were measured (measured="3") and on which Mac; the amp sounds\' index holds this Mac\'s reference; a pedal\'s entry holds its figure and the reference\'s beside it',
          px.get('measured') == '3' and ax.get('measured') == '3' and px.get('mac') == a['mac'] == ax.get('mac') and abs(float(ax.get('reference')) - mac_ref) < 0.0006
          and all(float(e.get('cost')) > 0 and float(e.get('beside')) > 0 for e in px.findall('Pedal')), (px.attrib, ax.attrib))

    # (the room's count is taken again here, and the pedal's as the library lists it now: every file measured since
    #  `used0` may have lowered this Mac's reference, and with it what everything counts, 5d 15b)
    used_before = ready(G)['room']['used']
    said, a = board(G, 'boost', GREEN); shape1 = a['shape']
    check('put on the board: after the Boost, playing, switched on, its knobs at rest', said['ok'] and on_board(a) == ['boost', GREEN] and states(a) == ['playing', 'playing'] and (entry(a, GREEN)['on'], entry(a, GREEN)['drive'], entry(a, GREEN)['level']) == (1, 5, 5), (said, a['board']))
    c = card(G, 'Green Drive')
    check('/params shows its card under its name with its knobs: On, Drive, Tone, Level (the first place of the pool: 10, 11, 12 and 14)', [(n, k) for n, k, _ in c] == [('On', 'switch'), ('Drive', 'knob'), ('Tone', 'knob'), ('Level', 'knob')] and [i for _, _, i in c] == [10, 11, 12, 14], c)
    groups = sorted(set(q['group'] for q in params(G)['params']))
    check('an empty place shows nothing: four parameters more than before, and no other pedal\'s group', len(params(G)['params']) == count0 + 4 and groups == ['Amp', 'Cab', 'Levels', 'Pedals / Boost', 'Pedals / Green Drive'], groups)
    check('`shape` has gone up, and the room counts the pedal', shape1 > shape0 and abs(a['room']['used'] - used_before - saved_pedal(GREEN)['cost']) < 0.011, (shape0, shape1, a['room']['used'] - used_before, saved_pedal(GREEN)['cost'], used0))
    with_pedal, finite, _ = level_now()
    check('it is heard: another sound than without it', finite and abs(with_pedal - plain) > 0.05 * plain, 'rms %.5f with, %.5f without' % (with_pedal, plain))
    lr.cmd(a='param', id=G, i=10, v=0.0, wait=0.6); a = ready(G); off, finite, _ = level_now(); pieces = amps(G)['pedalPieces']; time.sleep(0.5)
    check('`param` presses its footswitch: off, heard as without it, and its file stops being played', entry(a, GREEN)['on'] == 0 and ' on="0"' in a['settings'] and finite and abs(off - plain) < 0.005 * plain and amps(G)['pedalPieces'] == pieces,
          'rms %.5f, without %.5f' % (off, plain))
    lr.cmd(a='param', id=G, i=10, v=1.0, wait=0.3); lr.cmd(a='param', id=G, i=11, v=0.8, wait=0.3); a = ready(G); e = entry(a, GREEN)
    check('and turns its Drive: on again, Drive 8, the settings hold both under the pedal', e['on'] == 1 and abs(e['drive'] - 8.0) < 1e-4 and ' name="Green Drive" on="1" drive="8.00" tone="5.00" level="5.00"/>' in a['settings'], a['settings'][-260:])
    lr.cmd(a='param', id=G, i=13, v=0.3, wait=0.3); lr.cmd(a='param', id=G, i=15, v=1.0, wait=0.3); a = ready(G)
    check('`param` on a hidden parameter (its Blend, which it has not; the switch of an empty place) does nothing: the settings are what they were', a['settings'].endswith(' name="Green Drive" on="1" drive="8.00" tone="5.00" level="5.00"/></Board></LiveRoomAmp>'), a['settings'][-200:])
    lr.cmd(a='pedalLook', pedal=GREEN, knobs='drive,tone,blend', wait=0.4); a = ready(G); c = card(G, 'Green Drive')
    check('its maker gives it a Blend knob: the card has it, at rest (10: the hidden parameter was never moved), and `shape` has gone up', [n for n, _, _ in c] == ['On', 'Drive', 'Tone', 'Blend', 'Level'] and entry(a, GREEN)['blend'] == 10 and a['shape'] > shape1, (c, entry(a, GREEN)))
    lr.cmd(a='pedalLook', pedal=GREEN, knobs='drive,tone', wait=0.4); a = ready(G); shape2 = a['shape']; count1 = len(params(G)['params'])
    said, a = board(G, 'boost', RED)
    check('swapped for one with as many knobs: as many parameters, `shape` another (so a phone asks again), the card under the new name (the second place of the pool: 15, 16, 17 and 19), the new pedal on and at rest',
          said['ok'] and len(params(G)['params']) == count1 and a['shape'] > shape2 and [i for _, _, i in card(G, 'Red Fuzz')] == [15, 16, 17, 19] and not card(G, 'Green Drive') and (entry(a, RED)['on'], entry(a, RED)['drive']) == (1, 5), (shape2, a['shape'], card(G, 'Red Fuzz'), a['board']))
    said, a = board(G, GREEN, 'boost', RED); lr.cmd(a='param', id=G, i=next(i for n, _, i in card(G, 'Green Drive') if n == 'Tone'), v=0.7, wait=0.3)
    lr.cmd(a='param', id=G, i=next(i for n, _, i in card(G, 'Red Fuzz') if n == 'Level'), v=0.65, wait=0.3)
    check('a second put on before the Boost: three in a row, all playing, no delay reported and the graph\'s latency what it was',
          said['ok'] and on_board(a) == [GREEN, 'boost', RED] and states(a) == ['playing'] * 3 and a['latency'] == 0 and audio()['graphLatency'] == graph_plain and a['badBlocks'] == 0, (a['board'], audio()['graphLatency']))
    said, a = board(G, GREEN, 'boost', RED, TWO, GREEN)
    check('a pedal twice is refused in a sentence, and nothing changes', not said['ok'] and 'already' in said['error'] and on_board(a) == [GREEN, 'boost', RED], said)

    say('        saved, quit, launched')
    was = ready(G); level_was, _, _ = level_now(); root = saved()
    check('the band\'s file holds the board in the guitar\'s settings, small', 0 < len(root.find('Member').get('state') or '') < 4000, len(root.find('Member').get('state') or ''))
    lr.stop(); time.sleep(1); start_when_free(); settle(); now = ready(G, 400); tone(G); level_is, finite, _ = level_now()
    check('after a launch: the same settings byte for byte, the same board, every pedal playing, nothing to say', now['settings'] == was['settings'] and on_board(now) == [GREEN, 'boost', RED] and states(now) == ['playing'] * 3 and now['status'] == '', (now['settings'][-300:], now['board'], now['status']))
    check('it sounds as it did, and the saved pedals are the band\'s still, with their looks and costs', finite and abs(level_is - level_was) < 0.02 * level_was and [(x['name'], x['paint'], x['knobs']) for x in now['pedals']] == [('Green Drive', 'racing-green', 'drive,tone'), ('Red Fuzz', 'signal-red', 'drive,tone'), ('Script two sizes', '', 'blend')]
          and all(x['cost'] > 0 and x['fileThere'] for x in now['pedals']) and abs(now['room']['used'] - was['room']['used']) < 0.011, ('rms %.5f, was %.5f' % (level_is, level_was), now['pedals'], now['room'], was['room']))

    say('        scenes')
    lr.cmd(a='scene', n=-1, wait=1.0); scene_x = ready(G)['settings']                       # (the third scene: Green Drive, the Boost, Red Fuzz)
    board(G, 'boost', TWO); lr.cmd(a='scene', n=-1, wait=1.0); scene_y = ready(G)['settings']   # (the fourth: the Boost, the pedal of two sizes)
    lr.cmd(a='scene', n=2, wait=1.0); a = ready(G)
    check('a scene brings its board: byte for byte, in its order, playing', a['settings'] == scene_x and on_board(a) == [GREEN, 'boost', RED] and states(a) == ['playing'] * 3, (a['settings'][-300:], a['board']))
    taken, swaps, dips = a['boardsTaken'], a['swaps'], a['dips']; lr.cmd(a='scene', n=2, wait=1.0); a = ready(G)
    check('the same scene again loads nothing: no board taken, no swap, no dip', (a['boardsTaken'], a['swaps'], a['dips']) == (taken, swaps, dips) and a['settings'] == scene_x, (a['boardsTaken'] - taken, a['swaps'] - swaps, a['dips'] - dips))
    lr.cmd(a='scene', n=3, wait=1.0); a = ready(G)
    check('the other scene: its board, in one dip', a['settings'] == scene_y and on_board(a) == ['boost', TWO] and a['dips'] == dips + 1 and a['boardsTaken'] == taken + 1, (on_board(a), a['dips'] - dips))
    lr.cmd(a='scene', n=0, wait=1.0); a = ready(G)
    check('a scene kept before the band had pedals takes them off, and its settings are the bytes they were', on_board(a) == ['boost'] and a['settings'] == first and '<Board' not in a['settings'], a['settings'][-200:])
    lr.cmd(a='pretendTake', on=True, wait=0.3); lr.cmd(a='scene', n=2, wait=1.0); a = ready(G)
    check('during a take a scene that changes the board is recalled, as one that changes the amp sound is', a['settings'] == scene_x and states(a) == ['playing'] * 3, (a['settings'][-200:], states(a)))
    lr.cmd(a='pedalRemove', pedal=RED, wait=0.4); a = ready(G)
    check('during a take a saved pedal cannot be deleted: refused, and nothing has changed', a['lastBoard'].get('ok') is False and saved_pedal(RED) is not None and on_board(a) == [GREEN, 'boost', RED] and os.path.exists(lr.DATA + '/Pedals/' + RED + '.nam'), a['lastBoard'])
    lr.cmd(a='pretendTake', on=False, wait=0.3)

    say('        No plugin and back, a saved player')
    used = ready(G)['room']['used']; r = choose(G, '')
    check('No plugin: the settings, board and all, are kept with the guitar, and the band\'s room no longer counts this amp', NAME in (r.get('kept') or []) and amps()['room']['used'] < used - 1.0, (r.get('kept'), used, amps()['room']['used']))
    r = choose(G, NAME); a = ready(G)
    check('chosen again: the same settings, the board playing', a['settings'] == scene_x and states(a) == ['playing'] * 3 and abs(a['room']['used'] - used) < 0.011, (a['settings'][-200:], states(a), a['room']))
    P = add('Guitar'); choose(P, NAME); ready(P); amp_sound(P, A2B); said, a = board(P, 'boost', TWO); lr.cmd(a='param', id=P, i=next(i for n, _, i in card(P, 'Script two sizes') if n == 'Blend'), v=0.4, wait=0.3)
    kept_settings = ready(P)['settings']; had = set(rigs()); known = [x['uid'] for x in lr.get('/state')['saved']]
    lr.cmd(a='removeMember', owner=P, save=True, wait=1.0); new = [x['uid'] for x in lr.get('/state')['saved'] if x['uid'] not in known]
    check('a player with a pedal on the board is saved and leaves', said['ok'] and len(new) == 1 and P not in rigs(), new)
    if len(new) == 1:
        lr.cmd(a='addSaved', uid=new[0], wait=1.0); settle(); back = [i for i in rigs() if i not in had or i == P]
        a = ready(back[0], 400) if back else {}
        check('brought back: the same settings byte for byte, the pedal on the board and playing', bool(back) and a.get('settings') == kept_settings and on_board(a) == ['boost', TWO] and states(a) == ['playing'] * 2, (a.get('settings', '')[-200:], a.get('board')))
        for i in back: lr.cmd(a='removeMember', owner=i, wait=0.5)

    say('        a preset')
    lr.cmd(a='ampPreset', id=G, name='Test board', wait=0.5); p = params(G); names = [q['name'] for q in p.get('presets', [])]; text = open(lr.DATA + '/Amp presets/Test board.xml', encoding='utf-8').read()
    check('a preset saved with pedals on the board holds the board', 'Test board' in names and p.get('presetEdited') is False and '<Board>' in text and GREEN in text and RED in text and 'transpose' not in text, text[-300:])
    said, a = board(G, 'boost', RED); lr.cmd(a='param', id=G, i=next(i for n, _, i in card(G, 'Red Fuzz') if n == 'Tone'), v=0.2, wait=0.3); edited = ready(G)['settings']
    check('a pedal taken off and a pedal\'s knob turned from a phone: edited', params(G).get('presetEdited') is True and on_board(ready(G)) == ['boost', RED])
    lr.cmd(a='preset', id=G, n=names.index('Test board'), wait=1.0); a = ready(G)
    check('the preset loaded from a phone brings its board, unedited', params(G).get('presetEdited') is False and on_board(a) == [GREEN, 'boost', RED] and states(a) == ['playing'] * 3 and sound_of(a['settings']).replace('preset="Test board"', 'preset=""') == sound_of(scene_x).replace('preset="Test board"', 'preset=""').replace('preset="Test crunch"', 'preset=""'), (on_board(a), a['settings'][-300:]))
    q = places('editedback %d' % G); a = ready(G)
    check('Put my edited settings back (%s): the edited board and its knob, byte for byte' % q['lastMove'], q['lastMove'] == 'back' and sound_of(a['settings']) == sound_of(edited) and on_board(a) == ['boost', RED] and abs(entry(a, RED)['tone'] - 2.0) < 1e-4, a['settings'][-300:])

    say('        a pedal\'s file taken away')
    said, a = board(G, GREEN, 'boost'); with_green, _, _ = level_now(); kept_board = ready(G)['settings']
    board(G, 'boost'); without_green, _, _ = level_now(); board(G, GREEN, 'boost'); lr.cmd(a='param', id=G, i=next(i for n, _, i in card(G, 'Green Drive') if n == 'Drive'), v=0.8, wait=0.3)
    kept_board = ready(G)['settings']; with_green, _, _ = level_now()
    saved(); lr.stop(); time.sleep(1)
    os.replace(lr.DATA + '/Pedals/' + GREEN + '.nam', lr.WORK + '/amp-band-pedal-away.nam')   # (as above)
    # (and Red Fuzz as an index from another Mac has it: with no cost measured here)
    import re; ix = lr.DATA + '/Pedals/index.xml'; whole = open(ix, encoding='utf-8').read()
    unmeasured = re.sub(r'(<Pedal id="%s"[^>]*?) cost="[^"]*" beside="[^"]*"' % RED, r'\1', whole); open(ix, 'w', encoding='utf-8').write(unmeasured)
    start_when_free(); settle(); a = ready(G, 400); tone(G); level, finite, _ = level_now()
    for _ in range(200):
        if (saved_pedal(RED) or {}).get('cost', 0) > 0: break
        time.sleep(0.1)
    check('a saved pedal with no cost in the index (as from another Mac) is measured by itself soon after the launch, and the index holds its cost again',
          unmeasured != whole and saved_pedal(RED)['cost'] > 0 and re.search(r'<Pedal id="%s"[^>]*? cost="[0-9.]+" beside="[0-9.]+"' % RED, open(ix, encoding='utf-8').read()) is not None, saved_pedal(RED))
    check('the amp runs and says which pedal, by its name', rigs()[G].get('plugin') == NAME and not rigs()[G].get('error') and a['status'] == 'The pedal "Green Drive" is not on %s. Playing without it until it is found.' % HERE, a['status'])
    check('it is in its place on the board, shown missing; the settings still name it, byte for byte', on_board(a) == [GREEN, 'boost'] and entry(a, GREEN)['state'] == 'missing' and a['settings'] == kept_board, (a['board'], a['settings'][-200:]))
    check('the guitar is heard without it (passed by, not silence)', finite and abs(level - without_green) < 0.02 * without_green and abs(level - with_green) > 0.05 * with_green, 'rms %.5f; without it %.5f, with it %.5f' % (level, without_green, with_green))
    again = add_pedal(lr.WORK + '/amp-band-pedal-away.nam', name='Whatever it is called'); a = ready(G); level, finite, _ = level_now()
    check('the file found again by its contents: the same pedal under the name it had, playing with its Drive of 8, nothing to say',
          again['ok'] and again['known'] and again['knownAs'] == 'Green Drive' and entry(a, GREEN)['state'] == 'playing' and abs(entry(a, GREEN)['drive'] - 8.0) < 1e-4 and a['status'] == '' and abs(level - with_green) < 0.02 * with_green, (again, a['board'], a['status'], level, with_green))

    say('        a saved pedal deleted')
    lr.cmd(a='scene', n=2, wait=1.0); a = ready(G); u = saved_pedal(GREEN)
    check('before it is deleted, pedalUsers names who holds it: one board, the preset, two scenes... as the band has them', u['boards'] == 1 and 'Test board' in u['presets'].split('|') and len([x for x in u['scenes'].split('|') if x]) >= 1, u)
    say('        Green Drive is held by %d board, presets %s, scenes %s; Script two sizes by scenes %s' % (u['boards'], u['presets'].split('|'), u['scenes'].split('|'), saved_pedal(TWO)['scenes'].split('|')))
    red_drive = entry(a, RED)['drive']; red_level = entry(a, RED)['level']; taken, dips, used = a['boardsTaken'], a['dips'], a['room']['used']
    lr.cmd(a='pedalRemove', pedal=GREEN, wait=0.6); a = ready(G)
    check('deleted: the answer names its users first (one board, the preset, the scenes)', a['lastBoard'].get('ok') is True and a['lastBoard'].get('boards') == 1 and 'Test board' in a['lastBoard'].get('presets', ''), a['lastBoard'])
    check('the board loses it in one dip and keeps its other pedal and that pedal\'s settings; its room goes back to the band',
          on_board(a) == ['boost', RED] and states(a) == ['playing'] * 2 and a['dips'] == dips + 1 and a['boardsTaken'] == taken + 1 and (entry(a, RED)['drive'], entry(a, RED)['level']) == (red_drive, red_level) and a['room']['used'] < used - 0.5, (a['board'], a['dips'] - dips, used, a['room']['used']))
    check('it is out of the band\'s saved pedals and of Pedals/index.xml, and Live Room\'s copy of its file is gone', saved_pedal(GREEN) is None and GREEN not in open(lr.DATA + '/Pedals/index.xml', encoding='utf-8').read() and gone(lr.DATA + '/Pedals/' + GREEN + '.nam'))
    check('the preset\'s file and the scene are as they were (nothing stored is rewritten)', open(lr.DATA + '/Amp presets/Test board.xml', encoding='utf-8').read() == text)
    lr.cmd(a='scene', n=2, wait=1.0); a = ready(G); level_scene, finite, _ = level_now()
    check('the scene that held it: brought back byte for byte, the pedal in its place, shown missing and passed by; the amp says so and plays',
          a['settings'] == scene_x and on_board(a) == [GREEN, 'boost', RED] and states(a) == ['missing', 'playing', 'playing'] and 'Green Drive' in a['status'] and 'not on ' + HERE in a['status'] and finite and level_scene > 0, (states(a), a['status']))
    lr.cmd(a='preset', id=G, n=names.index('Test board'), wait=1.0); a = ready(G)
    check('the preset that held it: the same', on_board(a) == [GREEN, 'boost', RED] and states(a) == ['missing', 'playing', 'playing'] and params(G).get('presetEdited') is False, (states(a), params(G).get('presetEdited')))
    was = ready(G)['settings']; saved(); lr.stop(); time.sleep(1); start_when_free(); settle(); a = ready(G, 400); tone(G)
    check('the same after quit and launch: the settings byte for byte, the pedal missing, the others playing', a['settings'] == was and states(a) == ['missing', 'playing', 'playing'] and saved_pedal(GREEN) is None, (states(a), a['status']))
    mended = add_pedal(pmade['drive_a'], name='Green again', knobs='drive,tone'); a = ready(G)
    check('the same file added again as a new pedal mends the board at once: playing, with the knobs its settings hold', mended['ok'] and not mended['known'] and mended['id'] == GREEN and states(a) == ['playing'] * 3 and a['status'] == '' and entry(a, GREEN)['name'] == 'Green again', (mended, a['board'], a['status']))
    lr.cmd(a='scene', n=2, wait=1.0); a = ready(G); lr.cmd(a='preset', id=G, n=names.index('Test board'), wait=1.0); b = ready(G)
    check('and the scene and the preset both play it again', states(a) == ['playing'] * 3 and states(b) == ['playing'] * 3 and b['status'] == '', (states(a), states(b)))

    say('        a band take with a pedal on')
    board(G, 'boost', RED); lr.cmd(a='param', id=G, i=next(i for n, _, i in card(G, 'Red Fuzz') if n == 'On'), v=1.0, wait=0.3)
    lr.cmd(a='input', id=G, ch=0, wait=0.2); tone(G)
    def clips():
        """every audio file of every song's tracks, with what its track holds (wet, dry)"""
        out = {}
        for f in glob.glob(lr.DATA + '/Projects/*/project.xml'):
            for t in ET.fromstring(open(f, encoding='utf-8').read()).findall('TRACK'):
                if t.get('kind') == 'audio':
                    for c in t.iter('CLIP'):
                        if c.get('file'): out[os.path.dirname(f) + '/media/' + c.get('file')] = t.get('source')
        return out
    def marks():
        """every audio clip of every saved song, by its file: (what its track holds, the output pair its track records or 0, whether the clip says doubled, its track's player)"""
        out = {}
        for f in glob.glob(lr.DATA + '/Projects/*/project.xml'):
            for t in ET.fromstring(open(f, encoding='utf-8').read()).findall('TRACK'):
                if t.get('kind') == 'audio':
                    for c in t.iter('CLIP'):
                        if c.get('file'): out[os.path.dirname(f) + '/media/' + c.get('file')] = (t.get('source'), int(t.get('pluginOut') or 0), c.get('doubled') == '1', t.get('member'))
        return out
    def song():
        """the song as the Studio has it now (docs/stage4-plan.md 1.4: each track and each clip says whether it is doubled)"""
        first = lr.get('/state')['studio']
        for _ in range(60):
            time.sleep(0.05); now = lr.get('/state')['studio']
            if now['tick'] >= first['tick'] + 2: return now
        return now
    def band_tracks(st, uid, source='wet'):
        """that player's tracks in the band's folder: the whole sound (`source`), then one for each output pair"""
        mine = [t for t in st['tracks'] if t['member'] == uid and t['kind'] == 'audio' and st['bandFolder'] != 0 and t['parent'] == st['bandFolder']]
        return next((t for t in mine if t['source'] == source and not t['pluginOut']), None), sorted((t for t in mine if t['pluginOut']), key=lambda t: t['pluginOut'])
    def uid_of(i):
        f = DRIVE + '/engine.json'
        if os.path.exists(f): os.remove(f)
        run('do engine dump ' + f); return next((c['uid'] for c in json.load(open(f))['channels'] if c['id'] == i), None)
    had_clips = clips()
    lr.cmd(a='countIn', bars=0, wait=0.2); lr.cmd(a='bandRecord', tag=3, wait=1.0)
    started = lr.get('/state')['band'].get('recordingBand') is True
    time.sleep(2.5); lr.cmd(a='bandStop', tag=4, wait=1.5); lr.cmd(a='volume', id=G, db=-1.0, wait=1.5)
    new_clips = {what: f for f, what in clips().items() if f not in had_clips}
    check('a second take is written (in the day\'s song, beside the first): a wet and a dry file more', started and 'wet' in new_clips and 'dry' in new_clips, (started, new_clips))
    if 'wet' in new_clips and 'dry' in new_clips:
        def heard_in(source):
            w = wave.open(new_clips[source]); data = w.readframes(w.getnframes()); width = w.getsampwidth(); n = w.getnchannels()
            one = [int.from_bytes(data[i:i + width], 'little', signed=True) / float(1 << (8 * width - 1)) for i in range(0, len(data), width * n)]
            return {'channels': n, 'seconds': w.getnframes() / w.getframerate(), 'rms': rms(one[4800:-4800])}
        wet2, dry2 = heard_in('wet'), heard_in('dry')
        say('        wet %s, dry %s (the take without a pedal: wet %s)' % (wet2, dry2, wet_plain))
        check('the dry track is the guitar\'s own, without the pedal (the tone, as it went in)', abs(dry2['rms'] - 0.1 / math.sqrt(2)) < 0.01, dry2)
        check('the wet track is the amp with the pedal: heard, and another sound than the take without it', wet2['rms'] > 1e-5 and wet_plain is not None and abs(wet2['rms'] - wet_plain['rms']) > 0.05 * wet_plain['rms'], (wet2, wet_plain))
        check('both are as long as each other (a pedal adds no delay to line up)', abs(wet2['seconds'] - dry2['seconds']) < 0.01)

    say('        a band take with the Doubler on (docs/nam-plan.md 5e 9.3)')
    uidG = uid_of(G); not_marked_yet = [m[2] for m in marks().values()]
    doubler(G, True, 6); had_clips = clips()
    lr.cmd(a='countIn', bars=0, wait=0.2); lr.cmd(a='bandRecord', tag=5, wait=1.0)
    started = lr.get('/state')['band'].get('recordingBand') is True
    time.sleep(1.5); behind = ready(G)['doublerDistanceMs']
    time.sleep(1.0); behind_at_the_end = ready(G)['doublerDistanceMs']; lr.cmd(a='bandStop', tag=6, wait=1.5); lr.cmd(a='volume', id=G, db=-1.0, wait=1.5)
    new_clips = {what: f for f, what in clips().items() if f not in had_clips}
    check('a third take is written: a wet and a dry file more', started and 'wet' in new_clips and 'dry' in new_clips, (started, new_clips))
    if 'wet' in new_clips and 'dry' in new_clips:
        n, left, right, one_step = sides_of(new_clips['wet']); dn, dry_left, _, _ = sides_of(new_clips['dry']); d = int(round(behind * 48.0))
        # (the tone is steady, so the second take stands still: the amp says how far behind, and the file is read against that)
        middle = range(len(left) - 48000 - 4800, len(left) - 4800)
        off_by = max((abs(right[i] - left[i - d]) for i in middle), default=1.0) if n == 2 and len(left) > 72000 else 1.0
        apart = max((abs(right[i] - left[i]) for i in middle), default=0.0) if n == 2 and len(left) > 72000 else 0.0
        dot = lambda lag: sum(right[i] * left[i - lag] for i in middle[::7]) if n == 2 and len(left) > 72000 else 0.0   # (every seventh sample: 7 and the tone's 200 share nothing)
        best = max(range(240, 1441), key=dot) if n == 2 and len(left) > 72000 else 0
        say('        wet: %d channels; the amp says the second take stood %.2f ms behind (%d samples); the right against the left that much earlier: off by %.2e at most (one step of the file is %.2e); the sides apart by up to %.4f'
            % (n, behind, d, off_by, one_step, apart))
        check('the second take stood still through the take (a steady tone: nothing struck), 6 to 16 ms behind', behind == behind_at_the_end and 6 - 0.011 <= behind <= 16.011, (behind, behind_at_the_end))
        check('the wet file has two sides and they differ', n == 2 and apart > 100 * one_step, (n, apart))
        check('the right side is the left 5 to 30 ms later: the left\'s own samples %.2f ms earlier, to the file\'s last step' % behind, 5 <= behind <= 30 and off_by <= 2.5 * one_step, off_by)
        check('and by their correlation: of every distance from 5 to 30 ms, the one where the two agree most is that one, or a whole number of the tone\'s periods from it', n == 2 and (best - d) % PERIOD == 0, (best, d))
        check('the dry track is the guitar\'s own as before: one channel, the tone as it went in', dn == 1 and abs(rms(dry_left[4800:-4800]) - 0.1 / math.sqrt(2)) < 0.01, (dn, rms(dry_left[4800:-4800])))

    say('\n== 11c. A take remembers that it was doubled (docs/stage4-plan.md 1.4, step M3): the amp\'s own switch')
    check('the two takes recorded with the Doubler off are not marked: no clip of the saved song says doubled', len(not_marked_yet) >= 4 and not any(not_marked_yet), not_marked_yet)
    m = marks(); st = song(); wetG, _ = band_tracks(st, uidG); dryG, _ = band_tracks(st, uidG, 'dry')
    if 'wet' in new_clips and 'dry' in new_clips:
        check('the take recorded through the amp with its Doubler on is marked: doubled="1" on its wet clip in the saved song, and on no other clip (not its dry clip)',
              m[new_clips['wet']][2] and not m[new_clips['dry']][2] and [f for f, x in m.items() if x[2]] == [new_clips['wet']], [(os.path.basename(f), x) for f, x in m.items() if x[2]])
    said = lambda t: [c['doubled'] for c in t['clips']] if t is not None else []
    check('the Studio says so: the guitarist\'s wet track in the band\'s folder is doubled; of its clips the last, this take\'s, is doubled and those before it are not; the dry track and its clips are not',
          wetG is not None and dryG is not None and wetG['doubled'] and len(said(wetG)) >= 3 and said(wetG)[-1] is True and not any(said(wetG)[:-1]) and not dryG['doubled'] and not any(said(dryG)),
          (wetG and [c['doubled'] for c in wetG['clips']], dryG and [c['doubled'] for c in dryG['clips']]))
    doubler(G, False, 6)

    say('        a take in which the Doubler is switched on half way through')
    had_clips = clips(); off_at_start = doubled(G)
    lr.cmd(a='countIn', bars=0, wait=0.2); lr.cmd(a='bandRecord', tag=7, wait=1.0)
    started = lr.get('/state')['band'].get('recordingBand') is True
    time.sleep(1.5); doubler(G, True, 6); on_in_the_take = doubled(G) if lr.get('/state')['band'].get('recordingBand') is True else 'the take had ended'
    time.sleep(1.5); lr.cmd(a='bandStop', tag=8, wait=1.5); lr.cmd(a='volume', id=G, db=-1.0, wait=1.5)
    new_clips = {what: f for f, what in clips().items() if f not in had_clips}
    check('a fourth take is written, begun with the switch off and switched on while it ran', started and 'wet' in new_clips and 'dry' in new_clips and off_at_start[0] is False and off_at_start[2] is False
          and on_in_the_take != 'the take had ended' and on_in_the_take[0] is True and on_in_the_take[2] is True, (started, off_at_start, on_in_the_take))
    if 'wet' in new_clips and 'dry' in new_clips:
        n, left, right, one_step = sides_of(new_clips['wet'])
        # (the file itself says when: its two sides are the same samples while the switch was off and differ once it was on)
        early = max((abs(right[i] - left[i]) for i in range(4800, 28800)), default=1.0) if n == 2 and len(left) > 96000 else 1.0
        late = max((abs(right[i] - left[i]) for i in range(len(left) - 28800, len(left) - 4800)), default=0.0) if n == 2 and len(left) > 96000 else 0.0
        check('its wet file begins with the two sides the same, sample for sample, and ends with them apart: the switch was thrown inside the take', early == 0.0 and late > 100 * one_step, (n, len(left), early, late))
        m = marks(); st = song(); wetG, _ = band_tracks(st, uidG); dryG, _ = band_tracks(st, uidG, 'dry')
        check('it is marked: doubled="1" on its wet clip in the saved song, not on its dry clip', m[new_clips['wet']][2] and not m[new_clips['dry']][2], (m[new_clips['wet']], m[new_clips['dry']]))
        check('and in the Studio: the wet track\'s last two clips, that take\'s and the one before, are doubled and no earlier one; no dry clip is', wetG is not None and dryG is not None and said(wetG)[-2:] == [True, True]
              and not any(said(wetG)[:-2]) and not any(said(dryG)), (wetG and [c['doubled'] for c in wetG['clips']], dryG and [c['doubled'] for c in dryG['clips']]))
    doubler(G, False, 6)

    say('        a drum plugin with an output for each drum: the tracks of its output pairs are never marked')
    SD = 'Superior Drummer 3'
    if any(n.strip() == SD for n in offered['Drums']):
        D = add('Drums'); r = choose(D, SD); settle()
        lr.cmd(a='midiInput', id=D, device='A kit that is not here (Tests/amp_band.py)', wait=0.5)   # (played by nothing: a drummer with no kit chosen is left out of a take)
        r = rigs()[D]; uidD = uid_of(D)
        check('a made-up drummer with Superior Drummer 3, played by nothing: the plugin runs and has more than one pair of outputs (%s channels)' % r.get('outs'),
              r.get('plugin') == SD and not r.get('error') and r.get('outs', 0) >= 4 and uidD not in (None, uidG), (r.get('plugin'), r.get('error'), r.get('outs')))
        had_clips = clips()
        lr.cmd(a='countIn', bars=0, wait=0.2); lr.cmd(a='bandRecord', tag=9, wait=1.0)
        started = lr.get('/state')['band'].get('recordingBand') is True
        time.sleep(2.0); lr.cmd(a='bandStop', tag=10, wait=1.5); lr.cmd(a='volume', id=G, db=-1.0, wait=1.5)
        m = marks(); new = [f for f in clips() if f not in had_clips]; st = song(); wetG, _ = band_tracks(st, uidG); wetD, outsD = band_tracks(st, uidD)
        check('a fifth take, the amp\'s Doubler off again and the drummer in it: nothing of it is marked (the amp\'s wet clip, the drummer\'s)',
              started and len(new) >= 3 and not any(m[f][2] for f in new) and said(wetG)[-3:] == [True, True, False] and not any(said(wetG)[:-3]) and not wetG['doubled']
              and wetD is not None and said(wetD) == [False] and outsD == [], ([(m[f][0], m[f][1], m[f][2]) for f in new], wetD and [c['doubled'] for c in wetD['clips']]))
        if wetD is not None:
            lr.studio('addOutputs', track=wetD['id'], pairs=[0, 1], wait=0.8)
            st = song(); _, outsD = band_tracks(st, uidD)
            check('two tracks are made for the drum plugin\'s first two output pairs, in the band\'s folder beside the drummer\'s own', [t['pluginOut'] for t in outsD] == [1, 2] and all(not t['clips'] for t in outsD),
                  [(t['name'], t['pluginOut']) for t in outsD])
            # (a drum plugin has no Doubler: the test copy's own switch says the drummer is doubled, as Tests/studio_doubled.py
            #  uses it. The amp's own switch is on as well, so the take has one clip marked by each.)
            run('do engine doubled %d on' % D); doubler(G, True, 6)
            had_clips = clips()
            lr.cmd(a='countIn', bars=0, wait=0.2); lr.cmd(a='bandRecord', tag=11, wait=1.0)
            started = lr.get('/state')['band'].get('recordingBand') is True
            time.sleep(2.0); lr.cmd(a='bandStop', tag=12, wait=1.5); lr.cmd(a='volume', id=G, db=-1.0, wait=1.5)
            m = marks(); new = [f for f in clips() if f not in had_clips]; st = song(); wetG, _ = band_tracks(st, uidG); wetD, outsD = band_tracks(st, uidD)
            check('a sixth take, the amp doubled by its own switch and the drummer taken as doubled: the amp\'s wet clip and the drummer\'s whole sound are marked',
                  started and wetG is not None and wetD is not None and said(wetG)[-1:] == [True] and wetG['doubled'] and said(wetD) == [False, True] and wetD['doubled'],
                  (wetG and [c['doubled'] for c in wetG['clips']], wetD and [c['doubled'] for c in wetD['clips']]))
            check('the tracks of the two output pairs each have their clip of that take, and neither clip is marked; neither track is doubled',
                  len(outsD) == 2 and all(len(t['clips']) == 1 and not t['clips'][0]['doubled'] and not t['doubled'] for t in outsD), [(t['name'], [c['doubled'] for c in t['clips']], t['doubled']) for t in outsD])
            pairs = [(os.path.basename(f), x) for f, x in m.items() if x[1] > 0]
            check('in the saved song: the two clips on tracks that record an output pair are there and neither says doubled, while the drummer\'s own wet clip of that take does',
                  sorted(x[1] for _, x in pairs) == [1, 2] and all(f in [os.path.basename(n) for n in new] and not x[2] and x[3] == uidD for f, x in pairs)
                  and [x[2] for f, x in m.items() if f in new and x[3] == uidD and x[0] == 'wet' and x[1] == 0] == [True], pairs)
            run('do engine doubled %d amp' % D); doubler(G, False, 6)
        lr.cmd(a='removeMember', owner=D, wait=1.0); settle()
        check('the drummer is gone again: the guitarist alone, the amp as it was', D not in rigs() and G in rigs() and ready(G)['doubler'] is False, list(rigs()))
    else:
        say('        Superior Drummer 3 is not offered on this Mac: not tried')

    say('        no file is added while the band is recorded or counted in')
    listed = (len(amps()['amps']), len(amps()['cabs']), len(amps()['pedals']))
    lr.cmd(a='pretendTake', on=True, wait=0.3)
    no_sound = add_file(made['a2'], 'Not now'); no_pedal = add_pedal(pmade['a2_1'], name='Not now')
    lr.cmd(a='pretendTake', on=False, wait=0.3)
    check('an amp sound and a pedal handed over during a take are refused in the page\'s words, and nothing is listed',
          not no_sound['ok'] and not no_pedal['ok'] and no_sound['error'] == no_pedal['error'] == 'Not while recording: press Stop first.' and (len(amps()['amps']), len(amps()['cabs']), len(amps()['pedals'])) == listed,
          (no_sound['error'], no_pedal['error']))
    lr.cmd(a='input', id=G, ch=-1, wait=0.2); lr.cmd(a='volume', id=G, db=0.0, wait=0.5)
    a = ready(G); check('after all of it: no bad block, no delay reported, the graph\'s latency what it was', a['badBlocks'] == 0 and a['latency'] == 0 and audio()['graphLatency'] == graph_plain, (a['badBlocks'], audio()['graphLatency'], graph_plain))
    board(G, 'boost')

    say('\n== 12. Six amps in the engine')
    st = audio(); block_us = 1e6 * st['deviceBlock'] / st['deviceRate'] if st.get('deviceRate') else 0
    say('        the device: %s samples at %s Hz (a block lasts %.0f us)' % (st.get('deviceBlock'), st.get('deviceRate'), block_us))
    def measure(label, seconds=10, work=None):
        lr.studio('resetCounters', wait=0.3); x0 = audio().get('deviceXruns', 0); t0 = time.time()
        while work is not None and time.time() - t0 < seconds - 0.5: work()
        time.sleep(max(0.0, seconds - (time.time() - t0))); s = audio()
        mean = s.get('blockMicros', 0) / max(1, s.get('blocks', 1))
        say('        %-44s a block takes %6.1f us on average (%4.1f %% of its time), slowest %6d us; %d late, %d device overruns in %d s'
            % (label, mean, 100 * mean / block_us if block_us else 0, s.get('slowestBlockMicros', 0), s.get('lateBlocks', 0), s.get('deviceXruns', 0) - x0, seconds))
        return mean, s.get('lateBlocks', 0)
    amp_sound(G, ''); cab_sound(G, '')
    base, _ = measure('one guitar, no amp sound, no cab')
    amp_sound(G, A2); cab_sound(G, CAB)
    one, _ = measure('one amp at Full, with a cab')
    others = []
    for n in range(5):
        i = add('Guitar'); choose(i, NAME); ready(i); amp_sound(i, A2); cab_sound(i, CAB); tone(i); others.append(i)
    six, late = measure('six amps at Full, with cabs')
    check('six amps were running at Full, each with its sound', all(ready(i)['amp']['id'] == A2 and ready(i)['badBlocks'] == 0 and not ready(i)['playsLite'] for i in [G] + others))
    # Transpose on all six (docs/nam-plan.md 5c.9.3). The graph was wired afresh for each guitar added, with the first
    # guitar's Transpose on: its latency must be what it was. Then a seventh guitar comes and goes with all six on.
    graph_before = audio()['graphLatency']
    for n, i in enumerate([G] + others): transpose(i, (-5, -2, -1, 7, -12, 12)[n])
    extra = add('Guitar'); time.sleep(0.5); graph_wired = audio()['graphLatency']; lr.cmd(a='removeMember', owner=extra, wait=0.5)
    six_down, late_down = measure('six amps at Full, with cabs, Transpose on')
    a = [ready(i) for i in [G] + others]
    check('six amps with Transpose on (-5, -2, -1, +7, -12, +12): each tap behind the newest sample, no bad block, no latency reported',
          all(x['transposeDelay'] > 16 and x['badBlocks'] == 0 and x['latency'] == 0 for x in a) and [x['transpose'] for x in a] == [-5, -2, -1, 7, -12, 12], [round(x['transposeDelay'] / 48.0, 1) for x in a])
    check('the graph\'s latency is what it was without it, also after the graph is wired afresh (a guitar added) with all six on',
          audio()['graphLatency'] == graph_before == graph_wired, (graph_before, graph_wired, audio()['graphLatency']))
    turn = [0]; where = {i: index_of(i, 'Transpose') for i in [G] + others}
    def switch_all():
        turn[0] += 1
        for n, i in enumerate([G] + others): lr.cmd(a='param', id=i, i=where[i], v=((turn[0] * 5 + n * 7) % 25) / 24.0, wait=0.02)
    six_switched, late_switched = measure('six amps, Transpose switched on all six all the while', work=switch_all)
    say('        (six with Transpose on took %+.0f us a block against six without, switched %+.0f: that is the shared Mac from one ten seconds to the next,\n'
        '         not Transpose, which Tests/amp_engine.py measures at under a microsecond a block of 64 on a tone. It was switched %d times on each)' % (six_down - six, six_switched - six, turn[0]))
    check('switched all the while (%d times on each of six), no more blocks came late than with six amps and no Transpose' % turn[0], turn[0] >= 10 and late_switched <= late and late_down <= late, (late, late_down, late_switched))
    check('and no bad block', all(ready(i)['badBlocks'] == 0 for i in [G] + others))
    for i in [G] + others: transpose(i, 0)
    check('all six back at 0', all(ready(i)['transpose'] == 0 and 'transpose=' not in ready(i)['settings'] for i in [G] + others))
    # The Doubler on all six (docs/nam-plan.md 5e 9.3), and switched and turned all the while
    for n, i in enumerate([G] + others): doubler(i, True, (5, 6, 8, 11.5, 15, 20)[n])
    six_doubled, late_doubled = measure('six amps at Full, with cabs, the Doubler on')
    a = [ready(i) for i in [G] + others]
    check('six amps with the Doubler on (Spread 5, 6, 8, 11.5, 15, 20 ms): each second take between its Spread and 10 ms more behind, no bad block, no latency reported',
          all(x['doubler'] and s - 0.011 <= x['doublerDistanceMs'] <= s + 10.011 and x['badBlocks'] == 0 and x['latency'] == 0 for x, s in zip(a, (5, 6, 8, 11.5, 15, 20))), [round(x['doublerDistanceMs'], 2) for x in a])
    check('the graph\'s latency is what it was without it', audio()['graphLatency'] == graph_before, (graph_before, audio()['graphLatency']))
    turn[0] = 0; where = {i: (index_of(i, 'Doubler'), index_of(i, 'Doubler spread')) for i in [G] + others}
    def switch_doublers():
        turn[0] += 1
        for n, i in enumerate([G] + others):
            lr.cmd(a='param', id=i, i=where[i][1], v=((turn[0] * 7 + n * 5) % 16) / 15.0, wait=0.01)
            lr.cmd(a='param', id=i, i=where[i][0], v=0.0 if (turn[0] + n) % 3 == 0 else 1.0, wait=0.01)
    six_turned, late_turned = measure('six amps, the Doubler switched and turned on all six', work=switch_doublers)
    say('        (six with the Doubler on took %+.0f us a block against six without, switched and turned %+.0f; switched and turned %d times on each)' % (six_doubled - six, six_turned - six, turn[0]))
    check('doubled, and switched and turned all the while (%d times on each of six), no more blocks came late than with six amps and no Doubler' % turn[0], turn[0] >= 10 and late_turned <= late and late_doubled <= late, (late, late_doubled, late_turned))
    check('and no bad block', all(ready(i)['badBlocks'] == 0 for i in [G] + others))
    for i in [G] + others: doubler(i, False, 6)
    check('all six off again, their settings holding none of it', all(not ready(i)['doubler'] and 'doubler' not in ready(i)['settings'] for i in [G] + others))
    # Pedals (docs/nam-plan.md 5d): three on each of the six boards, and the band's limit put exactly where that stands,
    # so the band is at its limit. No more blocks may come late than with the six amps alone.
    # The three pedals are small ones (made-up A2 files, as the two-size pedals 5d 6 counts on). The band's limit is
    # set aside while the boards are filled and then put exactly where the count stands, as Tests/umc_six_amps.py
    # will set it (step P7): what a file counts is what it measured in this copy when it was added, with the copy's
    # own engine running beside the measurement, so whether these eighteen fit under the band's limit is printed, not a
    # rule here (5e section 18: 22 holds six A2 amp sounds with three two-size pedals each, 20.5 as counted there).
    small = [add_pedal(pmade['a2_%d' % k], name='Small %d' % k) for k in (1, 2, 3)]; S1, S2, S3 = [x['id'] for x in small]
    check('three small pedals are made', all(x['ok'] for x in small), [(x['ok'], x['error']) for x in small])
    lr.cmd(a='bandRoom', limit=1000, wait=0.2)
    for i in [G] + others: amp_sound(i, A2); board(i, S1, 'boost', S2, S3)
    a = [ready(i) for i in [G] + others]; room = a[0]['room']
    say('        the band\'s count with six amp sounds and eighteen pedals: %.1f (each amp sound %.2f, each pedal %s, as measured in this copy when it was added; the band\'s limit is %g: %s)'
        % (room['used'], next(x['cost'] for x in amps()['amps'] if x['id'] == A2), ['%.2f' % x['costPercent'] for x in small], LIMIT, 'under it' if room['used'] < LIMIT else 'OVER it, printed and not a rule'))
    # (counted properly this is about 21: six A2 amp sounds at Full 14.5, eighteen two-size pedals at their smaller size 6. As
    #  first built the same band counted 33 to 36, measured too quickly: 5d 15)
    check('six amps, each with three pedals on its board, every pedal playing',
          all(states(x) == ['playing'] * 4 and x['badBlocks'] == 0 and x['latency'] == 0 for x in a), [states(x) for x in a])
    lr.cmd(a='bandRoom', limit=room['used'] + 0.001, wait=0.2); said, _ = board(G, S1, 'boost', S2); said, x = board(G, S1, 'boost', S2, S3)
    check('at the limit a pedal taken off can be put back (its room was given back), and the band is not over', said['ok'] and not x['room']['overFull'] and states(x) == ['playing'] * 4, (said, x['room']))
    extra = add('Guitar'); choose(extra, NAME); ready(extra); said, x = board(extra, 'boost', RED)
    check('and one more pedal anywhere is refused in a sentence, with nothing changed', not said['ok'] and said['error'].startswith('No room for Red Fuzz:') and on_board(x) == ['boost'], said)
    lr.cmd(a='removeMember', owner=extra, wait=0.5)
    six_pedals, late_pedals = measure('six amps at Full, with cabs, three pedals each')
    check('six amps each with three pedals, at the limit: no more blocks came late than with the six amps alone', late_pedals <= late, (late, late_pedals))
    check('no bad block, and the graph\'s latency is what it was', all(ready(i)['badBlocks'] == 0 for i in [G] + others) and audio()['graphLatency'] == graph_before, (graph_before, audio()['graphLatency']))
    say('        (eighteen pedals took %+.0f us a block over the six amps alone; Tests/amp_engine.py measures a board of three alone)' % (six_pedals - six))
    lr.cmd(a='bandRoom', limit=LIMIT, wait=0.2)
    for i in [G] + others: board(i, 'boost')
    check('all six boards back to the Boost alone, and no model left alive but the six amp sounds\'', all(on_board(ready(i)) == ['boost'] for i in [G] + others) and alive_soon(6) == 6, amps()['modelsAlive'])
    lr.cmd(a='ampLite', on=True, wait=0.2)
    for i in [G] + others: amp_sound(i, ''); amp_sound(i, A2)
    check('and now at Lite', all(ready(i)['amp']['id'] == A2 and ready(i)['playsLite'] for i in [G] + others))
    lite, late_lite = measure('six amps at Lite, with cabs')
    lr.cmd(a='ampLite', on=False, wait=0.2)
    for i in [G] + others: amp_sound(i, ''); cab_sound(i, '')
    none, _ = measure('six guitars, no amp sound, no cab')
    say('        so six amps cost, over six guitars without: Full %.0f us a block, Lite %.0f us' % (six - none, lite - none))
    amp_sound(G, A2); cab_sound(G, CAB)
    check('Lite takes less than Full', lite < six, '%.1f against %.1f us' % (lite, six))
    if block_us: check('six amps at Full fit in a block with room to spare (under half of it, on average; loose: the Mac is shared)', six < 0.5 * block_us, '%.1f of %.0f us' % (six, block_us))
    for i in others: lr.cmd(a='removeMember', owner=i, wait=0.3)

    say('\n== 13. The window')
    # (the whole window as the system draws it: the amp's own page is a native view, which a picture the app draws of itself leaves empty)
    if os.path.exists(SHOT): os.remove(SHOT)
    run('do tab stage', 'wait 800', 'do stagetab activate %d' % G, 'wait 2000', 'do stagetab screen plugin windowshot ' + SHOT, 'wait 600')
    if lr.WIN: say('  --    not checked on Windows (step W5): `windowshot` is the native view as macOS draws it (captureNativeView, the plugin screen\'s part, which Windows has no form of until step W10); the pictures of the screens are the plan\'s 6.2 item 5, later')
    else: check('a picture of the guitarist\'s gear with the amp chosen was written (to be looked at)', os.path.exists(SHOT) and os.path.getsize(SHOT) > 10000, SHOT)
    say('        ' + SHOT)
    run('do stagetab screen gear press Change...', 'wait 1200', 'shot ' + SHOT.replace('.png', '-list.png'))
    say('        ' + SHOT.replace('.png', '-list.png'))
    run('do stagetab screen gear back', 'wait 300', 'do stagetab screen press back', 'wait 500', 'do tab studio', 'wait 300')

    say('\n== 14. Credits: the notices the built-in software\'s licences ask for')
    f = DRIVE + '/credits.txt'
    run('do stagetab credits ' + f, 'wait 300'); text = open(f).read() if os.path.exists(f) else ''
    for words in ('The amp', 'NeuralAmpModelerCore 0.6.2 by Steven Atkinson and contributors', 'Copyright (c) 2023 Steven Atkinson', 'Permission is hereby granted, free of charge',
                  'THE SOFTWARE IS PROVIDED "AS IS"', 'JSON for Modern C++ 3.12.0 by Niels Lohmann', 'Copyright (c) 2013-2025 Niels Lohmann', 'Eigen by the Eigen authors',
                  'Mozilla Public License, v. 2.0', 'https://gitlab.com/libeigen/eigen', 'used unchanged'):
        check('the Credits window\'s text has: %s' % words, words in text)
    check('and the room\'s credits are still there before them', 'The room and its gear' in text and text.index('The room and its gear') < text.index('The amp') if 'The amp' in text else False)
    check('the copy is alive at the end', bool(rigs()))

try:
    main()
finally:
    lr.stop(); time.sleep(1)
    left = lr.running_test_copies()
    check('no test copy is left running', not left, left)
say('\n%s' % ('ALL PASS' if not fails else 'FAILED: %d\n  ' % len(fails) + '\n  '.join(fails)))
sys.exit(1 if fails else 0)

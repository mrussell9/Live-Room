# Neural Amp Modeler, built in (Source/Amp.cpp, docs/nam-plan.md phase 1), in a band: one silent test copy with its own
# data folder and an empty band. The amp sounds and cabs are made by Tests/amp_models.py (random numbers; nothing
# downloaded). Sound is a made-up tone in place of the guitar's input and the Main mix kept in memory: nothing is heard.
#
#   1. the plugin list: first for guitars and basses, not offered to voices, keys or drums; chosen like any plugin
#   2. the phones' /params: its knobs and switches in their groups, and one of them set with `param`; Transpose, a
#      choice of 25 (docs/nam-plan.md 5c), picked as a phone picks it
#   3. files added (the test copy's own commands, Amp.h), a file refused
#   4. with no amp sound the guitar is heard; with one it is heard through it; every block a number; Transpose is
#      heard (the tone an octave down) and switched while it plays with no click
#   5. another amp sound while it plays: a short dip, no click
#   6. saved with the band, quit, launched: the same settings byte for byte, the same sound; the band's file names the
#      sounds and holds none; the amp is not in the list of scanned plugins
#   7. scenes: two kept, recalled each way; recalled again, nothing is loaded; recalled during a (pretended) take;
#      each puts its own Transpose back (0 and -2)
#   8. another plugin and back (No plugin; Tone King if it is installed): the amp's settings kept and put back
#   9. presets (the band's own files), "edited", and Put my edited settings back; a preset neither holds nor moves
#      Transpose, and picking one never marks it edited
#  10. a sound that is not on this Mac: silent, said by name, still named in the band's file; found again, it plays
#  11. a band take: the wet track is the amp's sound, the dry track the guitar's own
#  12. six amps in the engine: what a block takes and how many came late, Full and Lite (printed; the Mac is shared);
#      all six with Transpose on, and switched all the while: the graph's latency as it was, no more late blocks
#  13. pictures of the guitarist's gear and of the plugin list with the amp chosen (looked at by hand: their paths are printed)
#  14. the Credits window's text: the notices of NeuralAmpModelerCore, nlohmann/json and Eigen
#
#   python3 Tests/amp_band.py
import glob, json, math, os, shutil, subprocess, sys, time, wave
import xml.etree.ElementTree as ET
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import lr, amp_models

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
        if not subprocess.run('ps -axo command | grep "MacOS/Live Room" | grep -v grep | grep build-drums', shell=True, capture_output=True, text=True).stdout.strip(): break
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
def sound_of(settings):
    """the amp's settings without the three that are the player's and not a preset's: Input level, Output level, Transpose"""
    import re; return re.sub(r' (input|output|transpose)="[^"]*"', '', settings)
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
def hertz(x): return sum(1 for a, b in zip(x, x[1:]) if a < 0 <= b) * 48000.0 / max(1, len(x))   # (a tone's upward crossings of zero)

def main():
    shutil.rmtree(MADE, ignore_errors=True); made = amp_models.write_all(MADE)
    f = lr.WORK + '/empty_session.xml'; open(f, 'w', encoding='utf-8').write(EMPTY)
    lr.fixture_band(f)
    start_when_free(); time.sleep(2)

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
    check('Levels: Input level, Gate, Gate on, Output level, Transpose', [n for n, _ in groups.get('Levels', [])] == ['Input level', 'Gate', 'Gate on', 'Output level', 'Transpose'], groups.get('Levels'))
    check('Pedals: Boost, Drive, Tight', [n for n, _ in groups.get('Pedals', [])] == ['Boost', 'Drive', 'Tight'], groups.get('Pedals'))
    check('Amp: Gain, Bass, Middle, Treble, Presence, Volume', [n for n, _ in groups.get('Amp', [])] == ['Gain', 'Bass', 'Middle', 'Treble', 'Presence', 'Volume'], groups.get('Amp'))
    check('Cab: Cab', [n for n, _ in groups.get('Cab', [])] == ['Cab'], groups.get('Cab'))
    check('knobs are knobs, switches are switches, and Transpose is a choice', all(k == ('switch' if n in ('Gate on', 'Boost', 'Cab') else 'choice' if n == 'Transpose' else 'knob') for g in groups.values() for n, k in g), groups)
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
    check('Transpose is a choice of 25, "-12" to "+12" with "0" in the middle, in semitones, and the last of the amp\'s own list after Output level',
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

    say('\n== 3. Files added')
    got = {k: add_file(made[k]) for k in ('a2', 'a2b', 'cab', 'cab2')}
    check('two amp sounds and two cabs are accepted', all(g['ok'] for g in got.values()), {k: (g['ok'], g['error'], g.get('detail')) for k, g in got.items()})
    bad = add_file(made['junk_nam']); heavy = add_file(made['heavy']); other = add_file(made['a1_44k'])
    check('a file that is not an amp sound is refused in a sentence', not bad['ok'] and 'can read' in bad['error'], bad['error'])
    check('one too heavy to play live is refused in a sentence', not heavy['ok'] and 'too heavy' in heavy['error'], (heavy['error'], heavy['costPercent']))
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
    lr.cmd(a='scene', n=-1, wait=1.0); second = ready(G)['settings']
    check('the first scene, kept at Transpose 0, does not hold it; the second holds -2', 'transpose=' not in first and ' transpose="-2.00"' in second, (first, second))
    check('two scenes kept, with different amp sounds, cabs and knobs', first != second and A2B in first and A2 in second and CAB2 in second)
    check('the first holds Input at +6 dB; the second, at 0 dB, does not hold it', ' input="6.00"' in first and 'input=' not in second, (first, second))
    lr.cmd(a='scene', n=0, wait=1.0); a = ready(G); swaps = a['swaps']; level_first, finite, _ = level_now()
    check('the first scene recalled: its settings byte for byte, its sounds loaded', a['settings'] == first and a['amp']['id'] == A2B and a['cab']['id'] == CAB, a['settings'])
    check('and Input is back at +6 dB, Output at -6 dB (a scene holds the player\'s levels)', abs(a['input'] - 6.0) < 1e-5 and levels(G) == ('6.0 dB', '-6.0 dB'), (a['input'], levels(G)))
    check('and it sounds as it did when kept', finite and abs(level_first - level_is) < 0.02 * level_is, 'rms %.5f, was %.5f' % (level_first, level_is))
    check('and Transpose is back at 0 (settings that do not hold it mean 0)', transposed(G) == ('0', 0), transposed(G))
    lr.cmd(a='scene', n=0, wait=1.0); a = ready(G)
    check('recalled again: nothing is loaded again', a['swaps'] == swaps and a['settings'] == first, (swaps, a['swaps']))
    lr.cmd(a='scene', n=1, wait=1.0); a = ready(G)
    check('the second scene recalled', a['settings'] == second and a['amp']['id'] == A2, a['settings'])
    check('and Input is back at 0 dB (settings that do not hold it mean 0 dB), Output at +3 dB', abs(a['input']) < 1e-6 and levels(G) == ('0.0 dB', '3.0 dB'), (a['input'], levels(G)))
    check('and Transpose is back at -2', transposed(G) == ('-2', -2), transposed(G))
    lr.cmd(a='pretendTake', on=True, wait=0.3); lr.cmd(a='scene', n=0, wait=1.0); a = ready(G)
    check('during a take a scene that changes only the amp\'s settings, amp sound included, is recalled', a['settings'] == first, a['settings'])
    check('Transpose with it: 0 again', transposed(G) == ('0', 0), transposed(G))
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
    lr.cmd(a='ampPreset', id=G, name='Test crunch', wait=0.5); p = params(G)
    check('a preset saved is the band\'s own file', os.path.exists(lr.DATA + '/Amp presets/Test crunch.xml'))
    check('the phones are told of it, and that the amp is on it, unedited', [q['name'] for q in p.get('presets', [])] == ['Test crunch'] and p.get('preset') == 0 and p.get('presetEdited') is False, (p.get('presets'), p.get('preset'), p.get('presetEdited')))
    text = open(lr.DATA + '/Amp presets/Test crunch.xml', encoding='utf-8').read(); was = levels(G)
    check('saved at %s in and %s out, the preset\'s file holds neither level (they are the player\'s), and holds the knobs' % was, was == ('6.0 dB', '-6.0 dB') and 'input=' not in text and 'output=' not in text and ' treble="6.30"' in text, text[-300:])
    check('saved at Transpose -2, the preset\'s file holds no transpose (it is the player\'s too); the player\'s settings hold it', 'transpose' not in text and ' transpose="-2.00"' in ready(G)['settings'] and transposed(G) == ('-2', -2), transposed(G))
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
    set_param(G, 'Input level', 0.5); set_param(G, 'Output level', 2 / 3)   # (the player turns both after the preset: 0 dB and 0 dB)
    transpose(G, 3)                                                         # (and picks another Transpose: +3)
    q = places('editedback %d' % G); a = ready(G)
    check('Put my edited settings back (%s): the edited sound, every knob of it byte for byte, with its amp sound' % q['lastMove'],
          q['lastMove'] == 'back' and sound_of(a['settings']) == sound_of(edited) and abs(value_of(G, 'Middle')[0] - 0.9) < 0.001 and a['amp']['id'] == A2, a['settings'])
    check('and Input and Output stay as the player has them now (0 dB and 0 dB), not as they were kept (-6 dB and +3 dB)', levels(G) == ('0.0 dB', '0.0 dB') and 'input=' not in a['settings'] and ' output="0.00"' in a['settings'], (levels(G), a['settings']))
    check('and so does Transpose: +3 as now, not the -5 kept', transposed(G) == ('+3', 3) and ' transpose="3.00"' in a['settings'], transposed(G))
    transpose(G, 0); p = params(G)
    check('back at 0 the settings do not hold it, and the preset is as edited as it was', 'transpose=' not in ready(G)['settings'] and p.get('presetEdited') is True, (ready(G)['settings'], p.get('presetEdited')))

    say('\n== 10. A sound that is not on this Mac')
    saved(); lr.stop(); time.sleep(1)
    os.rename(lr.DATA + '/Amps/' + A2 + '.nam', lr.WORK + '/amp-band-away.nam')
    start_when_free(); settle(); a = ready(G, 400); tone(G); level, finite, peak = level_now()
    check('the plugin itself runs (nothing is "missing on this Mac")', rigs()[G].get('plugin') == NAME and not rigs()[G].get('error'), rigs()[G].get('error'))
    check('it says which sound, by its name', a['amp']['missing'] and 'Script A2 one' in a['status'] and 'not on this Mac' in a['status'], a['status'])
    check('the guitar is silent (never another sound in its place)', peak == 0.0, peak)
    check('the settings still name it', A2 in a['settings'] and 'Script A2 one' in a['settings'], a['settings'])
    root = saved(); check('and so does the band\'s file after a save', len(root.find('Member').get('state') or '') > 0 and ready(G)['settings'] == a['settings'])
    again = add_file(lr.WORK + '/amp-band-away.nam'); a = amp_sound(G, A2); level, finite, _ = level_now()
    check('the file found again (whatever it is called): the same sound, and it plays', again['ok'] and again['id'] == A2 and not a['amp']['missing'] and a['status'] == '' and level > 0.0005 and finite, (again, a['status'], level))

    say('\n== 11. A band take: wet and dry')
    lr.cmd(a='input', id=G, ch=0, wait=0.2); tone(G)
    lr.cmd(a='countIn', bars=0, wait=0.2); lr.cmd(a='bandRecord', tag=1, wait=1.0)
    band = lr.get('/state')['band']
    check('the take starts', band.get('recordingBand') is True, (band.get('message'), band.get('result')))
    time.sleep(2.5); lr.cmd(a='bandStop', tag=2, wait=1.5); lr.cmd(a='volume', id=G, db=-1.0, wait=1.5)
    files = glob.glob(lr.DATA + '/Projects/*/project.xml')
    check('the song is written', len(files) == 1, files)
    if len(files) == 1:
        project = ET.fromstring(open(files[0], encoding='utf-8').read()); folder = os.path.dirname(files[0])
        tracks = {t.get('source'): t for t in project.findall('TRACK') if t.get('kind') == 'audio'}
        def heard(source):
            t = tracks.get(source); c = t.find('CLIP') if t is not None else None
            if c is None or not c.get('file'): return None
            w = wave.open(folder + '/media/' + c.get('file')); data = w.readframes(w.getnframes()); width = w.getsampwidth(); n = w.getnchannels()
            one = [int.from_bytes(data[i:i + width], 'little', signed=True) / float(1 << (8 * width - 1)) for i in range(0, len(data), width * n)]
            return {'channels': n, 'seconds': w.getnframes() / w.getframerate(), 'rms': rms(one[4800:-4800])}
        wet, dry = heard('wet'), heard('dry')
        say('        wet %s, dry %s' % (wet, dry))
        check('the dry track is the guitar\'s own (the tone, as it went in)', dry is not None and dry['channels'] == 1 and abs(dry['rms'] - 0.1 / math.sqrt(2)) < 0.01, dry)
        check('the wet track is the amp\'s sound: heard, and not the dry one', wet is not None and wet['rms'] > 0.0003 and abs(wet['rms'] - dry['rms']) > 0.005, wet)
        check('both are as long as each other (the amp adds no delay to line up)', wet is not None and dry is not None and abs(wet['seconds'] - dry['seconds']) < 0.01)
    lr.cmd(a='input', id=G, ch=-1, wait=0.2)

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
    run('do tab stage', 'wait 800', 'do stagetab activate %d' % G, 'wait 2000', 'shot ' + SHOT)
    check('a picture of the guitarist\'s gear with the amp chosen was written (to be looked at)', os.path.exists(SHOT) and os.path.getsize(SHOT) > 10000, SHOT)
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

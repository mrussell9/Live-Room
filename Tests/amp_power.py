# The switch on Neural Amp Modeler's head (`ampOn`; the owner, 2026-12-17: "I want the amp head in the NAM plugin to be
# able to be turned on and off with the switch on the head"; docs/realtime-rules.md 3.10). Off, the amp is passed by:
# pedals -> (Gain, the amp sound, the tone controls and Volume left out) -> gate -> cab -> Doubler -> Output level.
#
# Two parts, each in a silent copy of its own, one after the other. Nothing is heard: the amp sounds and the cab are
# made by Tests/amp_models.py (random numbers; nothing downloaded), the first part has no audio device at all and the
# second is muted.
#
#   A. The engine, run by hand (`--test-amp` with LIVEROOM_AMP_POWER: Source/AmpTest.cpp, powerTests):
#      1. the parameter: there, a switch, on at the start, the last of the Amp group, `input` first and `cabOn` last
#      2. settings: not written while on; settings from before the switch open with the amp on and are the same bytes
#         written again; off is written and read back; a preset is "edited" by it, holds it, and brings it
#      3. heard, a tone playing through an amp sound with Gain, Bass and Volume well off their middles: switched off
#         and on with no click, over within the fade; off, the tone comes out as it went in (the head's gain, tone and
#         Volume are not in it) and the amp sound is no longer run; Output level still works; the same with a cab
#      4. on, the amp is bit for bit the amp it was before it had the switch (the print amp_engine.py holds)
#      5. switched every block, in blocks of every length: numbers, no click, nothing on the heap
#      6. another amp sound chosen while the head is off: taken, not heard; switched on, it is the new sound
#      7. off before it ever plays, and off with no amp sound: the tone as it went in
#   B. The page, in the Stage (Source/AmpPage.cpp):
#      a press on the toggle drawn on the head turns the amp off and on; its help; the lamp; the head dimmed, the knobs
#      still turning; the line under the chooser; the phones' list has it as a switch; the Stage's preset says "edited";
#      pictures of the page off and on, to be looked at
#
#   python3 Tests/amp_power.py [--out <folder>]
import json, os, shutil, subprocess, sys, time
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import lr, amp_models

NAME = 'Neural Amp Modeler'
EMPTY = '''<?xml version="1.0" encoding="UTF-8"?>

<LiveRoom masterDb="0.0" directInputs="1" mainOutput="1000" outputCodes="1" bpm="120.0" beatsPerBar="4"
          click="0" velocityForm="3" currentScene="-1" recordStems="1" studioColourBy="0" studioColourScheme="0" anyPlugin="0"/>
'''
def option(name, default): return sys.argv[sys.argv.index(name) + 1] if name in sys.argv else default
OUT = option('--out', lr.REPO + '/build-art/handoff/amp-power')
FOLDER = lr.WORK + '/amp-power'
DRIVE = lr.WORK + '/drive-amppower'
MADE = lr.WORK + '/amp-power-made'
# What a second of the tone through the script's first amp sound came to, from rest, in the build before the amp had its
# Input knob (Tests/amp_engine.py: BEFORE_INPUT, where it is told how it was made and when to make it again).
BEFORE = '2bec5f4c8fd93ac1' if sys.platform == 'win32' else 'd527235dddca940f'

fails = []
def check(what, ok, detail=''):
    print(('  ok    ' if ok else '  FAIL  ') + what + ((' | ' + str(detail)) if detail != '' else '')); sys.stdout.flush()
    if not ok: fails.append(what)
def say(text=''): print(text); sys.stdout.flush()

def heard(r, what, click=1.6, longest_ms=150):
    """one switch made while a steady tone played (AmpTest.cpp: changeHeard)"""
    steady = max(r['stepBefore'], r['stepAfter'])
    detail = 'changed for %.1f ms, began %.1f ms after it was asked; largest step %.5f against %.5f in the steady tones (%.2f times); peak %.4f -> %.4f, %.4f while it crossed; rms %.5f -> %.5f; heap calls %d' % (
        r['changedMs'], r['startedAfterMs'], r['stepDuring'], steady, r['stepDuring'] / max(steady, 1e-12), r['peakBefore'], r['peakAfter'], r['peakDuring'], r['rmsBefore'], r['rmsAfter'], r['heapCalls'])
    check(what + ': every sample a number', r['finite'])
    check(what + ': no click (no step larger than %.1f times the larger of the two steady tones\')' % click, r['stepDuring'] <= click * steady + 1e-6, detail)
    # (an amp sound that starts from rest is a little louder until what it remembers is all its own, as a note's start is:
    #  1.2 times was measured with the made-up sounds. The bump this is here for is another size: with Volume far from 5,
    #  the crossing and Volume's own ramp made together gave 2.5 to 10 times)
    check(what + ': no bump while they cross (never 1.5 times the louder of the two)', r['peakDuring'] <= 1.5 * max(r['peakBefore'], r['peakAfter']) + 1e-6, '%.4f against %.4f (%.2f times)' % (r['peakDuring'], max(r['peakBefore'], r['peakAfter']), r['peakDuring'] / max(r['peakBefore'], r['peakAfter'], 1e-12)))
    # (a switch is Volume's share of the gain going in or out, 30 ms, and the crossing, 15 ms, one after the other; then
    #  the amp sound is itself only once what it remembers is all its own, as after a change of amp sound)
    check(what + ': heard at once, and over within %d ms' % longest_ms, 0 <= r['startedAfterMs'] <= 3 and 0 < r['changedMs'] <= longest_ms, 'began after %.1f ms, changed for %.1f ms' % (r['startedAfterMs'], r['changedMs']))
    if sys.platform != 'win32': check(what + ': nothing on the heap in the audio thread', r['heapCalls'] == 0, r['heapCalls'])

def engine():
    say('== A. The engine, run by hand (no audio device, no window)')
    shutil.rmtree(FOLDER, ignore_errors=True); os.makedirs(FOLDER)
    amp_models.write_all(FOLDER + '/made')
    report = FOLDER + '/report.json'
    os.environ['LIVEROOM_AMP_POWER'] = '1'
    try: out = lr.once(['--test-amp', FOLDER, report], timeout=300)
    finally: os.environ.pop('LIVEROOM_AMP_POWER', None)
    check('the copy ran the amp and reported', 'AMP done' in out and os.path.exists(report), out.strip()[-400:])
    if not os.path.exists(report): return
    r = json.load(open(report, encoding='utf-8'))
    check('the run reached its end, with its two amp sounds and its cab', r.get('done') is True and r.get('added') is True)
    heap = sys.platform != 'win32'   # (heap calls are not counted on Windows yet: amp_engine.py says so at length)

    say('\n1. The parameter')
    p = r['parameter']
    check('`ampOn` is there', p.get('there') is True)
    if not p.get('there'): return
    ids = p['ids'].split(',')
    check('shown as "Amp", a switch a phone or a lane can set, in the Amp group; it reads On and Off', p['id'] == 'ampOn' and p['isSwitch'] and p['automatable'] and p['group'] == 'Amp' and p['texts'] == 'On,Off', (p['id'], p['group'], p['texts']))
    check('on at the start, and on is where it starts from', p['atStart'] is True and p['default'] == 1.0, (p['atStart'], p['default']))
    check('thirty-three settings now: it stands after `volume`; `input` still first, `cabOn` still last, and every one before it where it was',
          p['count'] == 33 and ids[0] == 'input' and ids[-1] == 'cabOn' and ids[-3:] == ['volume', 'ampOn', 'cabOn'] and p['index'] == 31 and ids[25:31] == ['gain', 'bass', 'middle', 'treble', 'presence', 'volume'] and ids[4:10] == ['transpose', 'doubler', 'doublerSpread', 'boostOn', 'drive', 'tight'], p['ids'])
    check('no added delay is reported', p['latency'] == 0, p['latency'])

    say('\n2. Settings and presets')
    s = r['settings']
    check('a fresh amp\'s settings do not hold it (on is not written)', s['freshNotWritten'])
    check('settings from before the switch are read, and the amp is on (even one that was off)', s['oldRead'] and s['oldOpensOn'])
    check('...and written again they are the same bytes', s['oldWrittenAgainTheSame'], s['oldWrittenAgain'])
    check('switched off it is written, after `volume`, as ampOn="0"', s['offWritten'], s['offText'])
    check('...and read back the amp is off, as settings and through the host\'s own block', s['offReadBack'] and s['offThroughTheHost'])
    check('a preset saved with the amp on does not hold it, and the amp is on it, unedited', s['presetSaved'] and s['presetOnHasNone'] and s['onItUnedited'])
    check('switched off: the preset is "edited"; switched on again: it is not', s['editedWhenSwitchedOff'] and s['uneditedWhenBackOn'], (s['editedWhenSwitchedOff'], s['uneditedWhenBackOn']))
    check('a preset saved with the amp off holds it, and the amp is on it, unedited', s['presetOffSaved'] and s['presetOffHoldsIt'] and s['onOffPresetUnedited'])
    check('loading the first turns the amp on, loading the second turns it off', s['onPresetLoaded'] and s['onPresetTurnsItOn'] and s['offPresetLoaded'] and s['offPresetTurnsItOff'])

    say('\n3. Heard: switched off and on while a tone plays (Gain 8, Bass 9, Volume 8)')
    for key, words in (('volumeAtFive', 'Volume at 5'), ('volumeAtTen', 'a quiet amp (Gain 1) at Volume 10'), ('volumeAtOne', 'a loud amp (Gain 8) at Volume 1')):
        a = r[key]
        say('     %s: the amp\'s peak %.4f, past it %.4f' % (words, a['off']['peakBefore'], a['off']['peakAfter']))
        heard(a['off'], '%s, switched off' % words)
        heard(a['on'], '%s, switched on' % words)
        check('%s: off, the tone as it went in' % words, a['offFarthestFromInput'] < 1e-4, a['offFarthestFromInput'])
    v = r['volumeAtFive']
    check('Volume at 5: there is nothing to put in order, and the crossing alone is over in about its 15 ms (switched off)', 10 <= v['off']['changedMs'] <= 20, '%.1f ms' % v['off']['changedMs'])
    for key, words in (('sound', 'an amp sound, no cab'), ('withCab', 'an amp sound and a cab')):
        a = r[key]
        check('%s: the sound arrived, no block replaced by silence' % words, a['arrived'] and a['badBlocks'] == 0, a['badBlocks'])
        heard(a['off'], '%s, switched off' % words)
        heard(a['on'], '%s, switched on' % words)
        check('%s: off is another sound than on, and on again is the sound it was' % words,
              abs(a['off']['rmsAfter'] - a['off']['rmsBefore']) > 0.05 * a['off']['rmsBefore'] and abs(a['on']['rmsAfter'] - a['off']['rmsBefore']) < 1e-3 * a['off']['rmsBefore'] + 1e-6,
              'rms on %.5f, off %.5f, on again %.5f' % (a['off']['rmsBefore'], a['off']['rmsAfter'], a['on']['rmsAfter']))
        if key == 'sound':
            check('off, with no cab: the tone comes out as it went in, sample for sample (the head\'s Gain, tone and Volume are not in it)', a['offFarthestFromInput'] < 1e-4, '%.2e from the input; rms %.5f against the tone\'s %.5f' % (a['offFarthestFromInput'], a['offRms'], 0.2 / 2 ** 0.5))
        else:
            check('off, with the cab: the tone through the cab alone (another level than the tone\'s own, and not silence)', a['offRms'] > 1e-4 and abs(a['offRms'] - 0.2 / 2 ** 0.5) > 1e-4, 'rms %.5f' % a['offRms'])
        check('%s: off, Gain, Volume and Treble moved change nothing' % words, abs(a['offRmsKnobsMoved'] - a['offRms']) < 1e-5 * a['offRms'] + 1e-7, '%.6f against %.6f' % (a['offRmsKnobsMoved'], a['offRms']))
        check('%s: off, Output level still works (6 dB down is half)' % words, abs(a['offRmsOutputDown6'] / a['offRms'] - 10 ** (-6 / 20)) < 1e-3, '%.4f of it' % (a['offRmsOutputDown6'] / a['offRms']))
        n = a['piecesInHalfASecond']
        check('%s: off and at rest, the amp sound is not run at all (every piece of half a second passed by)' % words, a['piecesPassedInHalfASecond'] == n, '%d of %d' % (a['piecesPassedInHalfASecond'], n))
        # (0.7 s after the switch, 525 pieces: Volume's share out, 30 ms, the crossing, 15 ms, then 8192 samples of silence
        #  through the amp sound, 128 pieces; the rest passed by)
        check('%s: before that it was run on silence until at rest (45 ms and 8192 samples: about 163 pieces of the 525)' % words, 355 <= a['piecesPassedWhileFading'] <= 368, a['piecesPassedWhileFading'])
        if heap: check('%s: off, half a second: nothing on the heap in the audio thread' % words, a['offHeapCalls'] == 0, a['offHeapCalls'])

    say('\n4. On, it is the amp it was')
    q = r['prints']
    check('on, the amp is, bit for bit, what it was before it had the switch (a second through an amp sound, from rest)', q['arrived'] and q['printPlain'] == BEFORE, '%s, was %s; rms %.5f' % (q['printPlain'], BEFORE, q['rms']))
    check('...and the same from an amp that was switched off, played, and switched on again', q['printAgain'] == BEFORE, q['printAgain'])

    say('\n5. Switched again and again')
    f = r['rapid']
    steady = max(f['stepOn'], f['stepOff'])
    check('switched every block, then every third, seventh and twentieth, in blocks of 64 and of 1 to 64: every sample a number, no bad block', f['arrived'] and f['finite'] and f['badBlocks'] == 0, f['badBlocks'])
    check('...no click (no step larger than 1.6 times the larger of the two steady tones\')', f['stepDuring'] <= 1.6 * steady + 1e-6, 'largest step %.5f against %.5f on and %.5f off (%.2f times)' % (f['stepDuring'], f['stepOn'], f['stepOff'], f['stepDuring'] / max(steady, 1e-12)))
    if heap: check('...nothing on the heap in the audio thread', f['heapCalls'] == 0, f['heapCalls'])

    say('\n6. Another amp sound while the head is off')
    w = r['swapWhileOff']; h = w['swap']
    check('it is taken by the audio thread', w['arrived'] and h['taken'])
    check('...and nothing of it is heard: the tone goes on as it went in, with no dip', h['farthestFromInput'] < 1e-4 and h['stepDuring'] <= 1.05 * h['stepBefore'], '%.2e from the input; largest step %.5f against %.5f' % (h['farthestFromInput'], h['stepDuring'], h['stepBefore']))
    if heap: check('...nothing on the heap in the audio thread', h['heapCalls'] == 0, h['heapCalls'])
    check('switched on, it is the new sound', abs(w['rmsOnAfter'] - w['rmsOfThatSound']) < 1e-3 * w['rmsOfThatSound'] + 1e-6, 'rms %.5f against %.5f' % (w['rmsOnAfter'], w['rmsOfThatSound']))

    say('\n7. Off from the start, and off with no amp sound')
    z = r['startsOff']
    check('settings with the amp off, read before it plays: past the amp from the start', z['arrived'] and z['farthestFromInput'] < 1e-4, '%.2e from the input after 10 ms, %.2e from the first sample (the gate opening)' % (z['farthestFromInput'], z['farthestFromInputFromTheFirstSample']))
    check('no amp sound chosen, off: the tone as it went in', z['noSoundFarthestFromInput'] < 1e-4, z['noSoundFarthestFromInput'])

# ---- the page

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
def do(line, wait=150): return run('do stagetab ' + line, 'wait %d' % wait)
def page(i, line, wait=150): return do('amppage %d %s' % (i, line), wait)
def dump(i):
    f = DRIVE + '/page.json'
    if os.path.exists(f): os.remove(f)
    page(i, 'dump ' + f, 50)
    return json.load(open(f)) if os.path.exists(f) else {}
def plug():
    f = DRIVE + '/stage.json'
    if os.path.exists(f): os.remove(f)
    run('do stagetab dump ' + f); return json.load(open(f))['screen']['plugin']
def stage_preset():
    # the Stage's own read of the preset (its name and the "edited" mark beside it), from the plugin screen's part of the dump
    f = DRIVE + '/stage.json'
    if os.path.exists(f): os.remove(f)
    run('do stagetab dump ' + f); return json.load(open(f))['screen']
def live(seconds=8.0):
    end = time.time() + seconds
    while True:
        p = plug()
        if p.get('live') or time.time() > end: return p
        time.sleep(0.15)
def shots(i, name):
    a, b = '%s/%s.png' % (OUT, name), '%s/%s-window.png' % (OUT, name)
    for f in (a, b):
        if os.path.exists(f): os.remove(f)
    do('quiet', 50); page(i, 'shot ' + a, 300); do('screen plugin windowshot ' + b, 600)
    say('        picture: %s' % a); say('        picture: %s' % b)
    return os.path.exists(a)
def rigs(): return {r['id']: r for m in lr.get('/state')['members'] for r in m['rig']}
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
    for _ in range(n):
        a = amps(i)
        if a.get('isAmp') and not a['loading']: return a
        time.sleep(0.05)
    return amps(i)
def params(i): return lr.get('/params?id=%d' % i)
def value_of(i, name):
    p = params(i); names = [q['name'] for q in p['params']]
    return p['v'][names.index(name)]
def until(fn, n=100):
    for _ in range(n):
        v = fn()
        if v: return v
        time.sleep(0.1)
    return fn()
def settled_adding(i, n=100):
    for _ in range(n):
        d = dump(i)
        if d.get('adding') and all(r['state'] != 'checking' for r in d['adding']['rows']): return d
        time.sleep(0.1)
    return dump(i)

def the_page():
    say('\n== B. The page, in the Stage')
    os.makedirs(OUT, exist_ok=True)
    shutil.rmtree(MADE, ignore_errors=True); made = amp_models.write_all(MADE)
    f = lr.WORK + '/empty_session.xml'; open(f, 'w', encoding='utf-8').write(EMPTY)
    lr.fixture_band(f)
    start_when_free(); time.sleep(2)
    run('size 1440 900', 'wait 400')
    G = add('Guitar'); r = choose(G, NAME)
    check('the guitar plays through %s' % NAME, r.get('plugin') == NAME and not r.get('error'), r.get('error'))
    do('select %d' % G, 300); do('activate %d' % G, 600); live()
    d = dump(G); sw = d.get('ampSwitch') or {}
    check('the Amp page has the head\'s switch, in view, on', d.get('page') == 'amp' and sw.get('shown') is True and sw.get('on') is True, sw)
    if not sw.get('shown'): return
    check('no amp sound yet: the amp is on, the lamp is dark (it has no sound)', sw['lamp'] is False and sw['lampHelpName'] == 'Off' and sw['headDim'] == 1.0, sw)
    rect = sw['rect']
    volume = next(k for k in d['knobs'] if k['name'] == 'Volume'); presence = next(k for k in d['knobs'] if k['name'] == 'Presence')
    gap = volume['x'] - presence['x']   # (the knobs stand 187.9 plate pixels apart; the switch 361.5 right of Volume)
    check('it is on the head, right of the Volume knob by the art\'s measure, at the knobs\' height, at least 30 points to press',
          rect[2] >= 30 and rect[3] >= 30 and abs((rect[0] + rect[2] / 2) - (volume['x'] + gap * 361.5 / 187.9)) <= 3 and abs((rect[1] + rect[3] / 2) - volume['y']) <= 14, (rect, volume['x'], volume['y'], gap))
    check('its help: "Amp on", and what off does', sw['helpName'] == 'Amp on' and sw['help'] == 'Amp on/off. Off: the guitar goes straight to the cab.', (sw['helpName'], sw['help']))
    ph = params(G); item = next((q for q in ph['params'] if q['name'] == 'Amp'), None)
    check('the phones\' list has it: "Amp", a switch, in the Amp group, on', item is not None and item['kind'] == 'switch' and item['group'] == 'Amp' and value_of(G, 'Amp') == 1.0, item)

    # an amp sound: the lamp lights
    page(G, 'add ' + made['a2']); a = settled_adding(G).get('adding') or {}
    idx = [x['name'] for x in a.get('rows', [])].index('a2')
    page(G, 'adding name %d Crunch' % idx); page(G, 'adding add', 300)
    got = until(lambda: ready(G)['amp']['id'] != '' and ready(G))
    check('an amp sound added: it plays', bool(got) and got['amp']['name'] == 'Crunch')
    time.sleep(4.5); d = dump(G); sw = d['ampSwitch']
    check('with a sound, switched on: the lamp is lit, the head at full', sw['on'] and sw['lamp'] and sw['lampHelpName'] == 'On' and sw['headDim'] == 1.0, sw)
    shots(G, 'amp-on')

    do('screen savepreset Power test', 400)
    check('a preset saved: the Stage is on it, not edited', until(lambda: stage_preset().get('preset') == 'Power test' and stage_preset().get('presetEdited') is False), (stage_preset().get('preset'), stage_preset().get('presetEdited')))

    check('a press on the switch', page(G, 'press amp') is True)
    d = dump(G); sw = d['ampSwitch']
    check('...turns the amp off in the engine', value_of(G, 'Amp') == 0.0 and sw['on'] is False, (value_of(G, 'Amp'), sw['on']))
    check('...the lamp goes dark and the head is drawn a little toward the ground (the cab is not)', sw['lamp'] is False and sw['lampHelpName'] == 'Off' and 0.5 <= sw['headDim'] < 1.0 and d.get('dim') == 1.0, (sw['lamp'], sw['headDim'], d.get('dim')))
    check('...its help says "Amp off"', sw['helpName'] == 'Amp off' and sw['help'] == 'Amp on/off. Off: the guitar goes straight to the cab.', (sw['helpName'], sw['help']))
    check('...the line under the chooser says what is heard', d.get('line') == 'Amp off: the guitar goes straight to the cab. Click the switch on the amp to turn it on.', d.get('line'))
    check('...the Stage\'s preset says "edited"', until(lambda: stage_preset().get('presetEdited') is True), stage_preset().get('presetEdited'))
    check('...and so does the phones\' read of it', until(lambda: params(G).get('presetEdited') is True), params(G).get('presetEdited'))
    knobs = [k for k in d['knobs'] if k['name'] in ('Gain', 'Bass', 'Middle', 'Treble', 'Presence', 'Volume')]
    check('the head\'s six knobs are still in view, dimmed with it', len(knobs) == 6 and all(abs(k['dim'] - sw['headDim']) < 0.01 for k in knobs), [(k['name'], k['dim']) for k in knobs])
    before = value_of(G, 'Treble'); page(G, 'knob Treble drag 30', 300)
    check('...and still turn', abs(value_of(G, 'Treble') - before) > 0.01, (before, value_of(G, 'Treble')))
    page(G, 'knob Treble double', 300)
    shots(G, 'amp-off')
    page(G, 'page cab'); shots(G, 'amp-off-cab-page'); page(G, 'page amp')

    # No ring after a click (the owner, 2026-12-17: "I don't like that we draw a circle around everything I click on the
    # NAM plugin"): the keys' ring is drawn only once Tab has brought the keys to a control, and goes at the next press.
    # (What a test copy can show of it: its window is not the one the keys go to, so the ring itself is not in a picture.)
    d = dump(G)
    check('a knob was clicked and turned just now: no control draws the keys\' ring', d.get('keysInUse') is False and d.get('keysRing') == '', (d.get('keysInUse'), d.get('keysRing')))
    page(G, 'knob Treble tab', 200); d = dump(G)
    check('Tab brings the keys to a knob: the ring is for it', d.get('keysInUse') is True, (d.get('keysInUse'), d.get('keysRing')))
    page(G, 'knob Treble drag 10', 300); page(G, 'knob Treble double', 300); d = dump(G)
    check('...and a press of the mouse takes it away again', d.get('keysInUse') is False and d.get('keysRing') == '', (d.get('keysInUse'), d.get('keysRing')))

    check('a second press', page(G, 'press amp') is True)
    d = dump(G); sw = d['ampSwitch']
    check('...turns it on again: the engine, the lamp, the head at full', value_of(G, 'Amp') == 1.0 and sw['on'] and sw['lamp'] and sw['headDim'] == 1.0, (value_of(G, 'Amp'), sw))
    check('...and the Stage\'s preset is not "edited" any more', until(lambda: stage_preset().get('presetEdited') is False and abs(value_of(G, 'Treble') - 0.5) < 0.001), (stage_preset().get('presetEdited'), value_of(G, 'Treble')))

    # a phone turns it off: the page follows
    i = [q['name'] for q in ph['params']].index('Amp')
    lr.cmd(a='param', id=G, i=ph['params'][i]['i'], v=0, wait=0.4)
    check('switched off from a phone: the page follows (the switch, the lamp)', until(lambda: dump(G)['ampSwitch']['on'] is False and dump(G)['ampSwitch']['lamp'] is False), dump(G)['ampSwitch'])
    lr.cmd(a='param', id=G, i=ph['params'][i]['i'], v=1, wait=0.4)
    check('...and on again', until(lambda: dump(G)['ampSwitch']['on'] is True), dump(G)['ampSwitch'])

    # the other looks, off, to be looked at; and the small window
    lib = amps(G)['amps']; one = lib[0]['id']
    page(G, 'press amp')
    for look in ('bright', 'dark', 'bass'):
        page(G, 'look %s %s' % (one, look)); shots(G, 'amp-off-' + look)
    page(G, 'look %s plain' % one)
    run('size 1240 660', 'wait 500'); d = dump(G); sw = d['ampSwitch']
    check('1240 x 660: the switch is still in view, at least 30 points, and off', sw['shown'] and sw['rect'][2] >= 30 and sw['on'] is False, sw)
    shots(G, 'amp-off-1240')
    page(G, 'press amp'); check('...and a press there turns it on', value_of(G, 'Amp') == 1.0)
    # (the owner, 2026-12-18: the toggle and the lamp re-made; on and off at 1240 x 775, to be looked at)
    run('size 1240 775', 'wait 500'); shots(G, 'amp-on-1240x775')
    page(G, 'press amp'); shots(G, 'amp-off-1240x775'); page(G, 'press amp')
    run('size 1440 900', 'wait 400')
    lr.stop()

try:
    engine()
    if '--engine' not in sys.argv: the_page()
finally:
    try: lr.stop()
    except Exception: pass
    print('\n%s' % ('ALL OK' if not fails else '%d FAILED: %s' % (len(fails), fails)))
    print(subprocess.run('ps -axo pid,command | grep "MacOS/Live Room" | grep -v grep', shell=True, capture_output=True, text=True).stdout)

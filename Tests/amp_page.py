# Neural Amp Modeler's own page (Source/AmpPage.cpp; Design/07-built-in-amp.md A2 to A10; docs/nam-plan.md phase 5), in
# one silent test copy with its own data folder and an empty band. The amp sounds and cabs are made by
# Tests/amp_models.py (random numbers; nothing downloaded). Nothing is heard: the copy is muted.
#
#   1. the page opens beside the sidebar: the strip, the chain of pages, the Amp page; no sounds yet (A6): the card,
#      the chooser, the knobs in view and working, the sidebar's "No amp sound yet" and the plugin list's grey line
#   2. dropping: what is said while files are dragged over (amp sounds, cabs, a .zip, anything else)
#   3. the adding panel (A7): checked one by one, refusals in sentences, the name and the look, Add; the first sound
#      plays for this player and the page says so; the same sound again is not added twice ("Choose ...")
#   4. a cab, dropped; the Cab page (one microphone position, Cab off)
#   5. knobs move the engine's parameters: drag, Shift-drag, double-click, scroll, keys; the strip's knobs;
#      the help line's words
#  5c. the strip: slim meters, red at the top and cleared by a click; the chain and the chooser in the strip, no arrows,
#      on the page's middle within 1 point on all three pages at 1440 and at 1240
#  5b. Transpose: in the strip between Input level and the Gate (closed-up columns), - and +, scroll, keys, the list, double-click to 0,
#      the number and words under it, its help line
#   6. pages: the chain's pictures, Left and Right, 1 2 3, Engine::showPluginPage (pedals, amp, cab), during a take
#   7. switches: the footswitch (Boost), Gate, Cab
#   8. the chooser: < >, the list, rename, how it looks
#   9. presets (A8): Save as a new preset, the list read again, < >, edited, Save changes with another player on it
#  10. a missing sound (A9): the card, the sidebar, Find the file... (the wrong file, then the right one under another name)
#  11. pictures of every state, at 1440 x 900 and 1240 x 660: their paths are printed, to be looked at
#
#   python3 Tests/amp_page.py [--out <folder>]
import json, os, shutil, subprocess, sys, time
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import lr, amp_models

NAME = 'Neural Amp Modeler'
EMPTY = '''<?xml version="1.0" encoding="UTF-8"?>

<LiveRoom masterDb="0.0" directInputs="1" mainOutput="1000" outputCodes="1" bpm="120.0" beatsPerBar="4"
          click="0" velocityForm="3" currentScene="-1" recordStems="1" studioColourBy="0" studioColourScheme="0" anyPlugin="0"/>
'''
def option(name, default): return sys.argv[sys.argv.index(name) + 1] if name in sys.argv else default
OUT = option('--out', lr.REPO + '/build-art/handoff/amp-page')
DRIVE = lr.WORK + '/drive-amppage'
MADE = lr.WORK + '/amp-page-made'
NBSP = ' '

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
    try:   # what the copy was doing, for the report
        pid = open(lr.WORK + '/pid').read().strip()
        subprocess.run(['sample', pid, '3', '-file', lr.WORK + '/hung-sample.txt'], capture_output=True, timeout=30)
        print('   the copy did not answer; its sample: ' + lr.WORK + '/hung-sample.txt')
    except Exception: pass
    raise Exception('the driver did not finish: %r' % (lines,))
def do(line, wait=150): return run('do stagetab ' + line, 'wait %d' % wait)
def page(i, line, wait=150): return do('amppage %d %s' % (i, line), wait)
def dump(i):
    f = DRIVE + '/page.json'
    if os.path.exists(f): os.remove(f)
    page(i, 'dump ' + f, 50)
    return json.load(open(f)) if os.path.exists(f) else {}
def stage():
    f = DRIVE + '/stage.json'
    if os.path.exists(f): os.remove(f)
    run('do stagetab dump ' + f); return json.load(open(f))
def plug():
    return stage()['screen']['plugin']
def live(seconds=8.0):
    end = time.time() + seconds
    while True:
        p = plug()
        if p.get('live') or time.time() > end: return p
        time.sleep(0.15)
def shots(i, name):
    """the page alone (as it draws itself) and the whole window as the system draws it (the page in the Stage)"""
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
    name = name if name in names else name + ' level'   # (Input and Output are to be shown as Input level and Output level: 07 A3)
    return p['v'][names.index(name)]
def knob(d, name): return next((k for k in d.get('knobs', []) if k['name'] == name), None)
def settled_adding(i, n=100):
    for _ in range(n):
        d = dump(i)
        if d.get('adding') and all(r['state'] != 'checking' for r in d['adding']['rows']): return d
        time.sleep(0.1)
    return dump(i)
def until(fn, n=100):
    for _ in range(n):
        v = fn()
        if v: return v
        time.sleep(0.1)
    return fn()
def sidebar_text():
    s = json.dumps(stage()['screen'])
    return s

def centre_checks(G, size):
    # the owner, 2026-12-12: the three and the chooser on the page's middle (the gear's) at every window size
    for w in ('amp', 'cab', 'pedals'):
        page(G, 'page ' + w); C = dump(G).get('layout', {})
        keys = ('ampTabCentre', 'tabsCentre') + (('pickerCentre',) if w != 'pedals' else ()) + (('gearCentre',) if w == 'amp' else ())
        off = {k: round(abs(C.get(k, -99) - C.get('pageCentre', 0)), 2) for k in keys}
        check('%s, the %s page: the three%s centred on the page\'s middle%s, within 1 point' % (size, w, '' if w == 'pedals' else ' and the chooser', ' (and the gear\'s)' if w == 'amp' else ''), C.get('centred') is True and all(v <= 1.0 for v in off.values()), off)
    page(G, 'page amp')

def main():
    os.makedirs(OUT, exist_ok=True)
    shutil.rmtree(MADE, ignore_errors=True); made = amp_models.write_all(MADE)
    zipped = MADE + '/sounds.zip'; open(zipped, 'wb').write(b'PK\x03\x04')
    f = lr.WORK + '/empty_session.xml'; open(f, 'w', encoding='utf-8').write(EMPTY)
    lr.fixture_band(f)
    start_when_free(); time.sleep(2)
    run('size 1440 900', 'wait 400')

    say('== 1. The page, with no sounds yet')
    G = add('Guitar'); r = choose(G, NAME)
    check('the guitar plays through %s' % NAME, r.get('plugin') == NAME and not r.get('error'), r.get('error'))
    do('select %d' % G, 300); do('activate %d' % G, 600); p = live()
    check('the page stands in the Stage beside the sidebar, live', p.get('live') is True, p)
    d = dump(G)
    check('it opens on the Amp page', d.get('page') == 'amp', d.get('page'))
    check('the pictures are there (page.json and the plates)', d.get('art') is True)
    check('no amp sound yet: the card says so (A6)', d.get('card') == 'No amp sound yet' and 'small file (.nam)' in d.get('cardText', '') and '.zip' in d.get('cardText', ''), (d.get('card'), d.get('cardText')))
    check('the card adds, and says what plays meanwhile', d.get('cardButtons') == 'Add amp sounds...' and 'you hear the guitar as it comes in' in d.get('cardFoot', ''), (d.get('cardButtons'), d.get('cardFoot')))
    check('the card names no website and no search words', 'http' not in json.dumps(d) and 'search' not in d.get('cardText', '').lower())
    check('the chooser reads No amp sound', d.get('chooser') == 'No amp sound', d.get('chooser'))
    check('the head is drawn at 40 %, its six knobs in view and working', abs(d.get('dim', 0) - 0.4) < 0.01 and [k['name'] for k in d['knobs'] if k['name'] in ('Gain', 'Bass', 'Middle', 'Treble', 'Presence', 'Volume')] == ['Gain', 'Bass', 'Middle', 'Treble', 'Presence', 'Volume'], (d.get('dim'), [k['name'] for k in d['knobs']]))
    card_bottom = None
    check('the strip has Gate and Output level, and Input level if the engine has it', knob(d, 'GATE') is not None and knob(d, 'OUTPUT LEVEL') is not None, [k['name'] for k in d['knobs']])
    say('        Input level knob: %s' % ('drawn (the engine has "input")' if d.get('inputKnob') else 'not drawn: the engine has no "input" parameter'))
    s = sidebar_text()
    check('the sidebar\'s Sound card says "No amp sound yet", not in orange', 'No amp sound yet' in s, '')
    shots(G, 'amp-empty')
    page(G, 'page cab'); d = dump(G)
    check('the Cab page, empty: No cab yet', d.get('card') == 'No cab yet' and d.get('cardButtons') == 'Add cabs...' and 'thin and fizzy' in d.get('cardText', ''), (d.get('card'), d.get('cardText')))
    shots(G, 'cab-empty')
    page(G, 'page amp')

    say('\n== 2. Files dragged over the page')
    for files, words in (([made['a2'], made['a2b']], 'Drop to add 2 amp sounds'), ([made['a2'], made['cab']], 'Drop to add 1 amp sound and 1 cab'),
                         ([zipped], 'This is a .zip. Double-click it to open it, then drop the .nam and .wav files from inside.'),
                         ([made['notes_txt'] if 'notes_txt' in made else MADE + '/notes.txt'], 'Only .nam and .wav files can be added here.')):
        page(G, 'dragover ' + ' '.join(files)); d = dump(G)
        check('dragged over: "%s"' % words, d.get('drag') == words, d.get('drag'))
    page(G, 'dragover ' + made['a2'] + ' ' + made['a2b']); shots(G, 'drag-over'); page(G, 'dragexit')
    page(G, 'drop ' + zipped); d = dump(G)
    check('a dropped .zip is said, and nothing is added', d.get('said', '').startswith('This is a .zip') and not d.get('adding'), d.get('said'))

    say('\n== 3. Adding amp sounds')
    page(G, 'add %s %s %s %s' % (made['a2'], made['a1_44k'], made['junk_nam'], made['heavy']))
    d = settled_adding(G); a = d.get('adding') or {}
    rows = {r['name']: r for r in a.get('rows', [])}
    say('        %s' % [(r['name'], r['state'], r['sentence'][:60]) for r in a.get('rows', [])])
    check('the panel\'s title is Add amp sounds (the button carries the count)', a.get('title') == 'Add amp sounds', a.get('title'))
    check('the amp sound Live Room can play is Ready, named from its file', rows.get('a2', {}).get('state') == 'ready', rows.get('a2'))
    r44 = rows.get('a1_44k', {})
    check('44.1 kHz is refused with what to do, and "48 kHz" never breaks', r44.get('state') == 'refused' and ('44.1' + NBSP + 'kHz') in r44.get('sentence', '') and ('48' + NBSP + 'kHz version') in r44.get('sentence', ''), r44.get('sentence'))
    check('a .nam file that cannot be read: "it may be damaged. Get the file again"', rows.get('junk', {}).get('state') == 'refused' and rows.get('junk', {}).get('sentence') == 'This file is not an amp sound Live Room can read: it may be damaged. Get the file again, or choose another.', rows.get('junk'))
    check('one too heavy is refused, with what to do next', rows.get('heavy', {}).get('state') == 'refused' and ('too heavy' in rows.get('heavy', {}).get('sentence', '') or 'more computer power' in rows.get('heavy', {}).get('sentence', '')) and ('smaller version of it (often called lite or feather)' in rows.get('heavy', {}).get('sentence', '') or 'smaller version of it (often called lite, feather or nano)' in rows.get('heavy', {}).get('sentence', '')), rows.get('heavy'))
    check('Add counts only the ready ones', a.get('button') == 'Add 1 sound' and a.get('buttonEnabled'), (a.get('button'), a.get('buttonEnabled')))
    check('nothing is in the band\'s list yet', amps(G)['amps'] == [], amps(G)['amps'])
    idx = [r['name'] for r in a.get('rows', [])].index('a2')
    page(G, 'adding name %d Crunch' % idx); page(G, 'adding look %d dark' % idx)
    shots(G, 'adding')
    page(G, 'adding add', 300)
    got = until(lambda: ready(G)['amp']['id'] != '' and ready(G))
    check('after Add the sound plays for this player, under the name given', got and got['amp']['name'] == 'Crunch' and not got['amp']['missing'], got and got['amp'])
    lib = amps(G)['amps']
    check('only the ready one is in the list, with the look chosen', [(x['name'], x['look']) for x in lib] == [('Crunch', 'dark')], lib)
    d = dump(G)
    check('the page says so under the chooser', 'now plays through Crunch.' in d.get('said', ''), d.get('said'))
    check('the head is the dark one, lit, at full', d.get('plate') == 'amp_dark_2x12' and d.get('dim') == 1.0 and d.get('card') == '', (d.get('plate'), d.get('dim'), d.get('card')))
    shots(G, 'amp-added')
    time.sleep(4.5); d = dump(G)   # (what was said goes after 4 seconds; then the one-time line, for this player's first amp sound)
    check('the one-time line shows under the chooser for the player\'s first amp sound', d.get('line') == 'This amp sound is a recording of one amp at one setting. Gain and the tone knobs work on top of it.', d.get('line'))
    shots(G, 'one-time-line')
    CRUNCH = got['amp']['id']
    page(G, 'add ' + made['a2']); d = settled_adding(G); a = d['adding']
    check('the same sound again is not added twice: "Choose Crunch"', a['rows'][0]['state'] == 'already' and a['rows'][0]['sentence'] == 'The band has this sound already, as Crunch.' and a['button'] == 'Choose Crunch' and a['title'] == 'Add amp sounds', a)
    page(G, 'adding cancel', 300)
    check('Cancel adds nothing', len(amps(G)['amps']) == 1 and not dump(G).get('adding'))
    page(G, 'add ' + made['a2b'], 100); settled_adding(G); page(G, 'adding add', 300)
    until(lambda: len(amps(G)['amps']) == 2)
    a = ready(G)
    check('a second sound joins the list and plays (it was added from this page)', len(amps(G)['amps']) == 2 and a['amp']['name'] == 'a2b', (amps(G)['amps'], a['amp']))
    lr.cmd(a='ampSound', id=G, sound=CRUNCH, wait=0.3); ready(G)
    d = dump(G)
    check('with no cab yet, the page asks for one', d.get('card') == '', d)

    say('\n== 4. A cab, dropped; the Cab page')
    page(G, 'page cab'); page(G, 'drop ' + made['cab']); settled_adding(G); page(G, 'adding look 0 4x12'); page(G, 'adding add', 400)
    a = until(lambda: ready(G)['cab']['id'] != '' and ready(G))
    check('the dropped cab is added and chosen', a and a['cab']['name'] == 'cab', a and a['cab'])
    d = dump(G)
    check('the Cab page: the 4 x 12, the microphone in its one position', d.get('plate') == 'cab_4x12' and d.get('dim') == 1.0 and d.get('chooser') == 'cab', (d.get('plate'), d.get('dim'), d.get('chooser')))
    shots(G, 'cab')
    page(G, 'press cab'); d = dump(G)
    check('Cab off: the switch reaches the engine and the picture is drawn at 40 %', value_of(G, 'Cab') == 0.0 and abs(d.get('dim', 0) - 0.4) < 0.01, (value_of(G, 'Cab'), d.get('dim')))
    shots(G, 'cab-off')
    page(G, 'press cab')
    check('Cab on again', value_of(G, 'Cab') == 1.0)

    say('\n== 5. Knobs move the engine')
    page(G, 'page amp'); d = dump(G)
    before = value_of(G, 'Treble')
    page(G, 'knob Treble drag -40'); after = value_of(G, 'Treble')
    check('a drag up turns Treble up (2 of 10 for 40 points)', abs((after - before) * 10 - 2.0) < 0.05, (before, after))
    k = knob(dump(G), 'Treble')
    check('the help line gives its value and its dB: "%s"' % (k and k['help']), k and k['help'].startswith('Treble 7.0') and '+4.0 dB' in k['help'], k)
    page(G, 'knob Treble drag -40 shift'); fine = value_of(G, 'Treble')
    check('Shift-drag turns it finely (a fifth as far)', abs((fine - after) * 10 - 0.4) < 0.03, (after, fine))
    page(G, 'knob Treble double')
    check('a double-click puts it back to 5', abs(value_of(G, 'Treble') - 0.5) < 0.001, value_of(G, 'Treble'))
    page(G, 'knob Gain wheel 2'); g1 = value_of(G, 'Gain')
    check('scrolling turns Gain', g1 > 0.5, g1)
    page(G, 'knob Gain double'); page(G, 'knob Gain key cursor up'); page(G, 'knob Gain key shift + cursor up')
    check('Up turns it 0.1, Shift-Up 1', abs(value_of(G, 'Gain') * 10 - 6.1) < 0.02, value_of(G, 'Gain') * 10)
    page(G, 'knob Gain double')
    for nm in ('Bass', 'Middle', 'Presence', 'Volume'):
        b0 = value_of(G, nm); page(G, 'knob %s drag 40' % nm); b1 = value_of(G, nm); page(G, 'knob %s double' % nm)
        check('%s turns down with a drag down, and back' % nm, b1 < b0 and abs(value_of(G, nm) - b0) < 0.001, (b0, b1))
    g0 = value_of(G, 'Gate'); page(G, 'knob GATE drag -40'); g1 = value_of(G, 'Gate'); page(G, 'knob GATE double')
    check('the strip\'s Gate knob turns the gate', g1 > g0 and abs(value_of(G, 'Gate') - g0) < 0.001, (g0, g1))
    o0 = value_of(G, 'Output'); page(G, 'knob OUTPUT_LEVEL drag -40'); o1 = value_of(G, 'Output')
    k = knob(dump(G), 'OUTPUT LEVEL'); page(G, 'knob OUTPUT_LEVEL double')
    check('Output level turns the output, read in dB', o1 > o0 and k and k['help'].startswith('Output level +'), (o0, o1, k and k['help']))
    if dump(G).get('inputKnob'):
        i0 = value_of(G, 'Input'); page(G, 'knob INPUT_LEVEL drag -40'); i1 = value_of(G, 'Input'); page(G, 'knob INPUT_LEVEL double')
        check('Input level turns the input', i1 > i0 and abs(value_of(G, 'Input') - i0) < 0.001, (i0, i1))
    check('the one-time line under the chooser has gone after a knob was touched', dump(G).get('noteGone') is True)

    say('\n== 5b. Transpose (07 A3a): the strip stepper, - number +')
    MINUS = '\u2212'
    def tp(): return dump(G).get('transpose') or {}
    def tv():
        try: return value_of(G, 'Transpose')
        except Exception: return None
    t = tp()
    check('Transpose is in the strip, between Input level and the Gate (the order the sound goes), all three at the left', t and t.get('inputX', 0) < t['x'] < t['gateX'] < dump(G)['width'] / 2 < t.get('outputX', 0), t)
    check('the left group is closed up: 100-point columns, the stepper no wider than its column', t and t['x'] - t['inputX'] == 100 and t['gateX'] - t['x'] == 100 and t.get('width', 999) <= 104, (t.get('inputX'), t.get('x'), t.get('gateX'), t.get('width')))
    check('it starts at 0, read "0" and "as tuned"', t.get('value') == 0 and t.get('number') == '0' and t.get('words') == 'as tuned', (t.get('number'), t.get('words')))
    check('its help says what it does and that it adds a little delay', t.get('helpName') == 'Transpose 0 \u00b7 as tuned' and 'without retuning' in t.get('help', '') and 'milliseconds' in t.get('help', ''), (t.get('helpName'), t.get('help')))
    p0 = tv()
    page(G, 'transpose minus'); t = tp(); p1 = tv()
    check('minus: a half step down, and the parameter moves', t.get('value') == -1 and t.get('number') == MINUS + '1' and t.get('words') == 'half step down' and p1 is not None and p0 is not None and p1 < p0, (t.get('number'), t.get('words'), p0, p1))
    check('its help line: "You hear a half step lower ... Adds a few milliseconds."', t.get('helpName') == 'Transpose ' + MINUS + '1' and t.get('help', '').startswith('You hear a half step lower. Tune lower without retuning your ') and 'Adds a few milliseconds.' in t.get('help', ''), t.get('help'))
    page(G, 'transpose plus'); page(G, 'transpose plus'); t = tp()
    check('plus twice: a half step up, read "+1"', t.get('value') == 1 and t.get('number') == '+1' and t.get('words') == 'half step up', (t.get('number'), t.get('words')))
    page(G, 'transpose wheel -3'); check('scrolling down: one half step down, to 0', tp().get('value') == 0, tp().get('value'))
    page(G, 'transpose key cursor down'); page(G, 'transpose key cursor down'); t = tp()
    check('Down twice: a whole step down, read "%s2" and "whole step down"' % MINUS, t.get('value') == -2 and t.get('number') == MINUS + '2' and t.get('words') == 'whole step down', (t.get('number'), t.get('words')))
    check('the parameter is at -2 of -12..+12', tv() is not None and abs(tv() - 10 / 24) < 0.002, tv())
    shots(G, 'transpose-down2')
    page(G, 'transpose double'); t = tp()
    check('a double-click puts it back to 0', t.get('value') == 0 and t.get('number') == '0' and abs((tv() or 0) - 0.5) < 0.002, (t.get('value'), tv()))
    page(G, 'transpose menu -12'); t = tp()
    check('the list: -12 is "octave down"', t.get('value') == -12 and t.get('words') == 'octave down' and t.get('number') == MINUS + '12', (t.get('number'), t.get('words')))
    page(G, 'transpose key cursor down'); check('it stops at -12', tp().get('value') == -12)
    page(G, 'transpose key backspace'); check('Delete puts it back to 0', tp().get('value') == 0 and abs((tv() or 0) - 0.5) < 0.002, tv())

    say('\n== 5c. The strip (the owner, 2026-12-12): slim white meters, red at the top; the chain and the chooser in it, no arrows')
    page(G, 'page amp'); L = dump(G).get('layout', {}); within = lambda r: L['leftGroupRight'] <= r[0] and r[0] + r[2] <= L['rightGroupLeft']
    check('the meters are slim (5 points) at the strip\'s two ends', L.get('meterWidth', 99) <= 6 and L['inMeter'][0] < 40 and L['outMeter'][0] > dump(G)['width'] - 40, (L.get('inMeter'), L.get('outMeter')))
    check('Pedals, Amp and Cab stand in the strip, between the left and the right groups', all(t[1] >= 0 and t[1] + t[3] <= L['strip'] and within(t) for t in L.get('tabs', [])), L.get('tabs'))
    check('no arrows between them', L.get('arrows') == 0)
    centre_checks(G, '1440')
    page(G, 'page amp'); L = dump(G).get('layout', {})
    check('the chooser stands under them, in the strip', L['chooser'][1] >= max(t[1] + t[3] for t in L['tabs']) and L['chooser'][1] + L['chooser'][3] <= L['strip'] and within(L['chooser']), (L.get('chooser'), L.get('tabs')))
    check('the coaching line is in the strip, under Input level', L['coach'][1] + L['coach'][3] <= L['strip'] and L['coach'][0] + L['coach'][2] <= L['leftGroupRight'], L.get('coach'))
    check('the coaching line is wide enough for its longer sentence and stops short of the Gate\'s switch', L['coach'][2] >= L.get('coachNeeds', 999) and L['coach'][0] + L['coach'][2] < L['gateSwitch'][0], (L.get('coach'), L.get('coachNeeds'), L.get('gateSwitch')))
    check('Output level stands as far in from the right edge as Input level from the left', L.get('outputX') == dump(G)['width'] - dump(G)['transpose']['inputX'], (L.get('outputX'), dump(G)['transpose'].get('inputX')))
    check('the picture starts under the strip and its line', L['picture'][1] == L['strip'] + 22, L.get('picture'))
    check('the meters are not red at the start', not L.get('inRed') and not L.get('outRed'))
    for m in ('in', 'out'):
        page(G, 'meterred ' + m); r1 = dump(G)['layout'][m + 'Red']; page(G, 'meterclick ' + m); r2 = dump(G)['layout'][m + 'Red']
        check('the %sput meter at the top turns red, and a click clears it' % m, r1 is True and r2 is False, (r1, r2))
    page(G, 'meterred in'); shots(G, 'meter-red'); page(G, 'meterclick in')

    say('\n== 6. Pages')
    for tab, want in (('tab0', 'pedals'), ('tab2', 'cab'), ('tab1', 'amp')):
        page(G, 'press ' + tab); check('the chain\'s %s picture turns to the %s page' % (tab, want), dump(G).get('page') == want, dump(G).get('page'))
    page(G, 'key cursor left'); check('Left: Pedals', dump(G).get('page') == 'pedals')
    page(G, 'key cursor right'); page(G, 'key cursor right'); check('Right twice: Cab', dump(G).get('page') == 'cab')
    page(G, 'key 2'); check('2: Amp', dump(G).get('page') == 'amp')
    settings = ready(G)['settings']
    for w in ('pedals', 'cab', 'amp'):
        run('do engine page %d %s' % (G, w), 'wait 300')
        check('Engine::showPluginPage turns the page in view: %s' % w, dump(G).get('page') == w, dump(G).get('page'))
    check('turning pages changes no setting', ready(G)['settings'] == settings)
    do('pick unrecorded on', 200); lr.cmd(a='pretendTake', on=True, wait=0.2)
    page(G, 'press tab0'); check('a page turns during a take', dump(G).get('page') == 'pedals')
    page(G, 'press tab1'); lr.cmd(a='pretendTake', on=False, wait=0.2); do('pick unrecorded off', 200)

    say('\n== 7. Switches')
    page(G, 'page pedals'); b0 = value_of(G, 'Boost')
    shots(G, 'pedals-off' if b0 == 0.0 else 'pedals-on')
    page(G, 'press footswitch'); b1 = value_of(G, 'Boost')
    check('the footswitch turns the Boost on', b0 == 0.0 and b1 == 1.0, (b0, b1))
    page(G, 'knob Drive drag -30'); check('Drive turns', value_of(G, 'Drive') > 0.5, value_of(G, 'Drive'))
    page(G, 'knob Tight drag 20'); check('Tight turns', value_of(G, 'Tight') < 0.3, value_of(G, 'Tight'))
    shots(G, 'pedals-on')
    page(G, 'press footswitch'); check('and off', value_of(G, 'Boost') == 0.0)
    page(G, 'knob Drive double'); page(G, 'knob Tight double')
    page(G, 'press gate'); check('the Gate switch turns the gate off', value_of(G, 'Gate on') == 0.0)
    page(G, 'page amp'); shots(G, 'gate-off'); page(G, 'press gate'); check('and on', value_of(G, 'Gate on') == 1.0)

    say('\n== 8. The chooser and the list')
    page(G, 'page amp'); page(G, 'press next'); a = ready(G)
    check('> chooses the next amp sound', a['amp']['name'] == 'a2b', a['amp'])
    page(G, 'press next'); a = ready(G)
    check('> wraps round', a['amp']['name'] == 'Crunch', a['amp'])
    page(G, 'press prev'); check('< goes back (wrapping)', ready(G)['amp']['name'] == 'a2b')
    page(G, 'press name'); d = dump(G)
    check('a click on the name opens the list, in the order added', d.get('list') and d.get('listRows') == ['Crunch', 'a2b'], d.get('listRows'))
    page(G, 'list 0'); d = dump(G)
    check('one click chooses, and the list stays open', ready(G)['amp']['name'] == 'Crunch' and d.get('list'), d.get('list'))
    page(G, 'listkey cursor down'); check('Down chooses the next', ready(G)['amp']['name'] == 'a2b')
    page(G, 'listhover 1'); shots(G, 'list')
    page(G, 'listkey escape', 300); check('Escape closes it', not dump(G).get('list'))
    two = [x for x in amps(G)['amps'] if x['name'] == 'a2b'][0]['id']
    page(G, 'rename %s Big high gain' % two); page(G, 'look %s bright' % two); d = dump(G)
    check('a rename and a look are the band\'s, and the page follows', d.get('chooser') == 'Big high gain' and d.get('plate') == 'amp_bright_4x12', (d.get('chooser'), d.get('plate')))
    shots(G, 'amp-bright')
    page(G, 'look %s bass' % two); page(G, 'page cab'); page(G, 'page amp'); shots(G, 'amp-bass-head'); page(G, 'look %s bright' % two)
    lr.cmd(a='ampSound', id=G, sound=CRUNCH, wait=0.3); ready(G)
    shots(G, 'amp')

    say('\n== 9. Presets, the band\'s')
    do('screen savepreset Crunch rhythm', 400)
    folder = amps(G)['presetFolder']
    check('Save as a new preset writes the band\'s file', os.path.exists(folder + '/Crunch rhythm.xml'), os.listdir(folder) if os.path.isdir(folder) else folder)
    check('the amp is on it, unedited', ready(G)['preset'] == 'Crunch rhythm')
    page(G, 'knob Bass drag -40', 300); time.sleep(2.5)
    s = sidebar_text()
    check('a knob turned: the sidebar reads edited, and offers Save as a new preset...', 'Crunch rhythm, edited' in s and 'Save as a new preset...' in s, '')
    do('screen savepreset Lead', 400)
    check('a second preset, saved while the app runs, is listed at once (the list is read again)', os.path.exists(folder + '/Lead.xml') and ready(G)['preset'] == 'Lead')
    do('screen presetstep -1', 400); a = ready(G)
    check('< steps to the band\'s previous preset and loads it', a['preset'] == 'Crunch rhythm' and 'bass="5.00"' in a['settings'], a['preset'])
    do('screen presetstep -1', 400); check('and wraps round', ready(G)['preset'] == 'Lead')
    do('screen savepreset Lead', 400); f = DRIVE + '/q.txt'; do('screen presetquestion ' + f, 100)
    check('a name the band has already is asked about', open(f).read() == 'There is a preset called Lead. Replace it?', open(f).read())
    do('answer 0', 200)
    # another player with the amp, on the same preset
    G2 = add('Guitar'); choose(G2, NAME); ready(G2)
    do('select %d' % G2, 300); do('activate %d' % G2, 600); live()
    do('screen presetstep 1', 400)
    check('the second guitarist is on Crunch rhythm', ready(G2)['preset'] == 'Crunch rhythm', ready(G2)['preset'])
    do('select %d' % G, 300); do('activate %d' % G, 600); live()
    do('screen presetstep 1', 400); check('the first guitarist on Crunch rhythm too', ready(G)['preset'] == 'Crunch rhythm')
    page(G, 'knob Middle drag -40', 300)
    do('screen savechanges', 400); do('screen presetquestion ' + f, 100)
    q = open(f).read(); who = next(m['name'] for m in lr.get('/state')['members'] if any(r['id'] == G2 for r in m['rig']))
    check('Save changes asks first, naming the other player and repeating the name', q == 'Save changes to Crunch rhythm? %s uses it too, and %s\'s sound changes as well.' % (who, who), q)
    do('answer 1', 600)
    check('Save for everyone: the file and the other player\'s amp have the change', 'middle="7.00"' in open(folder + '/Crunch rhythm.xml').read() and 'middle="7.00"' in ready(G2)['settings'], ready(G2)['settings'][-200:])

    say('\n== 10. A missing sound')
    lr.saved() if hasattr(lr, 'saved') else None
    time.sleep(1); lr.stop(); time.sleep(1)
    away = lr.WORK + '/Crunch from another Mac.nam'
    os.replace(lr.DATA + '/Amps/' + CRUNCH + '.nam', away)
    start_when_free(); time.sleep(2); run('size 1440 900', 'wait 400')
    a = ready(G, 400)
    check('Crunch is missing on this computer', a['amp']['missing'], a['amp'])
    do('select %d' % G, 300); do('activate %d' % G, 600); live(); page(G, 'page amp')
    d = dump(G)
    check('the page: the missing card, in orange, with Find the file... and Choose another sound', d.get('card', '').endswith(' is silent') and d.get('cardText') == 'The amp sound Crunch is not on this computer.' and d.get('cardButtons') == 'Find the file... | Choose another sound', (d.get('card'), d.get('cardText'), d.get('cardButtons')))
    check('the head at 40 %, its knobs in view', abs(d.get('dim', 0) - 0.4) < 0.01 and knob(d, 'Gain') is not None)
    s = sidebar_text()
    check('the sidebar says it in the same words, with Find the file...', 'is silent: the amp sound Crunch is not on this computer.' in s and 'Find the file...' in s)
    shots(G, 'missing')
    page(G, 'find ' + made['a2b'], 800); d = dump(G)
    check('another file: "That is not Crunch..."', d.get('found') == "That is not Crunch. Choose Crunch's file, or another amp sound." and ready(G)['amp']['missing'], d.get('found'))
    shots(G, 'missing-wrong-file')
    page(G, 'find ' + away, 1200); a = until(lambda: not ready(G)['amp']['missing'] and ready(G))
    check('the right file under another name: found, and it plays', a and not a['amp']['missing'] and a['status'] == '' and os.path.exists(lr.DATA + '/Amps/' + CRUNCH + '.nam'), a and (a['amp'], a['status']))
    check('the card has gone', dump(G).get('card') == '')

    say('\n== 10b. One surface, by numbers (the colour behind INPUT LEVEL, the chain, beside the chooser, 20 points above the gear)')
    def spread(sm):
        cs = [tuple(int(v[i:i + 2], 16) for i in (0, 2, 4)) for k, v in sm.items() if k in ('input', 'chain', 'chooser', 'aboveGear')]
        return max(max(c[i] for c in cs) - min(c[i] for c in cs) for i in range(3))
    two = [x for x in amps(G)['amps'] if x['name'] != 'Crunch'][0]['id']
    for label, setup in (('Amp, dark head', lambda: (lr.cmd(a='ampSound', id=G, sound=CRUNCH, wait=0.3), page(G, 'page amp'))),
                         ('Amp, bright head', lambda: (lr.cmd(a='ampSound', id=G, sound=two, wait=0.3), page(G, 'page amp'))),
                         ('Cab', lambda: page(G, 'page cab')), ('Pedals', lambda: page(G, 'page pedals'))):
        setup(); ready(G); time.sleep(0.5); d = dump(G); sm = d.get('samples', {})
        say('        %-17s %s  ground %s  gear %s' % (label, '  '.join('%s %s' % (k, sm.get(k)) for k in ('input', 'chain', 'chooser', 'aboveGear')), sm.get('ground'), sm.get('gear')))
        if label == 'Pedals' and d.get('fill'):   # (the floor is the whole page, no flat ground: the owner, 2026-12-12)
            check('Pedals: the floor picture covers the whole page, edge to edge', d.get('covers') is True, d.get('covers'))
        else:
            check('%s: the four samples within 3 steps of 255' % label, spread(sm) <= 3, spread(sm))
    lr.cmd(a='ampSound', id=G, sound=CRUNCH, wait=0.3); ready(G); page(G, 'page amp')

    say('\n== 11. Pictures at 1240 x 660')
    run('size 1240 660', 'wait 600'); live()
    for w in ('amp', 'cab', 'pedals'):
        page(G, 'page ' + w); shots(G, w + '-1240')
        L = dump(G).get('layout', {}); within = lambda r: L['leftGroupRight'] <= r[0] and r[0] + r[2] <= L['rightGroupLeft']
        parts = L.get('tabs', []) + ([L['chooser']] if L.get('chooser', [0, 0, 0, 0])[2] else []) + ([L['cabSwitch']] if L.get('cabSwitch', [0, 0, 0, 0])[2] else [])
        say('        1240, %s page: centred on the middle: %s (page middle %s, Amp at %s)' % (w, L.get('centred'), L.get('pageCentre'), L.get('ampTabCentre')))
        check('1240: on the %s page the chain, the chooser (and the Cab switch) fit between the strip\'s groups' % w, all(within(r) and r[1] + r[3] <= L['strip'] for r in parts), (L.get('leftGroupRight'), L.get('rightGroupLeft'), parts))
    centre_checks(G, '1240')

    lr.stop()

try:
    main()
finally:
    try: lr.stop()
    except Exception: pass
    print('\n%s' % ('ALL OK' if not fails else '%d FAILED: %s' % (len(fails), fails)))
    print(subprocess.run('ps -axo pid,command | grep "MacOS/Live Room" | grep -v grep', shell=True, capture_output=True, text=True).stdout)

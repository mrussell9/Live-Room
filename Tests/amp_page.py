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
#  12. the board (A17): one to four pedals drawn from the art and compared with art/pedal_proof.py (Tests/amp_board_proof.py,
#      in Blender), footswitches, Edit pedals (take off, Undo, arrows, keys, drag), the saved pedals' list, the maker
#      (names, Cream on Cream, already, refused, an amp file), delete, missing and found, no room, a take, the empty board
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
def room_amp(i):
    """the built-in amp as the equipment room stands it for instrument i (the shipped catalogue): "nam_<head>_<cab>" """
    f = DRIVE + '/pieces.json'
    if os.path.exists(f): os.remove(f)
    who = next(m['id'] for m in lr.get('/state')['members'] if any(r['id'] == i for r in m['rig']))
    run('do engine pieces %s %s equipment %d %d' % (os.path.abspath(os.path.join(os.path.dirname(__file__), '..', 'Assets', 'stage', 'equipment')), f, who, i))
    d = json.load(open(f))
    return next((p['item'] for p in d.get('pieces', []) if p['spot'].endswith('.amp')), d.get('error', 'none'))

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
    # The band's limit as this copy was built (amp::Library::bandRoom), read here and put back wherever the check has
    # moved it. No number is written: docs/nam-plan.md 5e section 18 (22 until P7, which may raise it).
    LIMIT = amps()['room']['limit']

    say('== 1. The page, with no sounds yet')
    G = add('Guitar'); r = choose(G, NAME)
    check('the guitar plays through %s' % NAME, r.get('plugin') == NAME and not r.get('error'), r.get('error'))
    do('select %d' % G, 300); do('activate %d' % G, 600); p = live()
    check('the page stands in the Stage beside the sidebar, live', p.get('live') is True, p)
    d = dump(G)
    check('it opens on the Amp page', d.get('page') == 'amp', d.get('page'))
    check('with no sounds, the equipment room stands the plain head on the 2 x 12', room_amp(G) == 'nam_plain_2x12', room_amp(G))
    check('the pictures are there (page.json and the plates)', d.get('art') is True)
    check('no amp sound yet: the card says so (A6)', d.get('card') == 'No amp sound yet' and 'small file (.nam)' in d.get('cardText', '') and '.zip' in d.get('cardText', ''), (d.get('card'), d.get('cardText')))
    check('the card adds, and says what plays meanwhile', d.get('cardButtons') == 'Add amp sounds...' and 'you hear the guitar as it comes in' in d.get('cardFoot', ''), (d.get('cardButtons'), d.get('cardFoot')))
    check('the card names no website and no search words', 'http' not in json.dumps(d) and 'search' not in d.get('cardText', '').lower())
    check('the chooser reads No amp sound', d.get('chooser') == 'No amp sound', d.get('chooser'))
    check('the head is drawn at full (the card is warning enough), its six knobs in view and working', d.get('dim') == 1.0 and [k['name'] for k in d['knobs'] if k['name'] in ('Gain', 'Bass', 'Middle', 'Treble', 'Presence', 'Volume')] == ['Gain', 'Bass', 'Middle', 'Treble', 'Presence', 'Volume'], (d.get('dim'), [k['name'] for k in d['knobs']]))
    card_bottom = None
    check('the strip has Gate and Output level, and Input level if the engine has it', knob(d, 'GATE') is not None and knob(d, 'OUTPUT LEVEL') is not None, [k['name'] for k in d['knobs']])
    say('        Input level knob: %s' % ('drawn (the engine has "input")' if d.get('inputKnob') else 'not drawn: the engine has no "input" parameter'))
    s = sidebar_text()
    check('the sidebar\'s Sound card says "No amp sound yet", not in orange', 'No amp sound yet' in s, '')
    shots(G, 'amp-empty')
    page(G, 'page cab'); d = dump(G)
    check('the Cab page, empty: No impulse response yet', d.get('card') == 'No impulse response yet' and d.get('cardButtons') == 'Add impulse responses...' and 'thin and fizzy' in d.get('cardText', ''), (d.get('card'), d.get('cardText')))
    check('the Cab page, empty: the cab drawn at full (the card is warning enough)', d.get('dim') == 1.0, d.get('dim'))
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
    check('the equipment room stands the built-in amp in the looks chosen: the dark head on the 4 x 12', room_amp(G) == 'nam_dark_4x12', room_amp(G))
    d = dump(G)
    check('the Cab page: the 4 x 12, the microphone in its one position', d.get('plate') == 'cab_4x12' and d.get('dim') == 1.0 and d.get('chooser') == 'cab', (d.get('plate'), d.get('dim'), d.get('chooser')))
    shots(G, 'cab')
    if '--cab-shots' in sys.argv:   # (a picture of the Cab page with each cab's look, and nothing more: a quick run for the pictures alone)
        for look in ('1x12', '2x12', '4x10', '4x12'):
            page(G, 'look %s %s' % (a['cab']['id'], look)); page(G, 'page amp'); page(G, 'page cab', 300)
            check('the Cab page draws the %s' % look, dump(G).get('plate') == 'cab_' + look, dump(G).get('plate'))
            shots(G, 'cab-' + look)
        page(G, 'press cab'); shots(G, 'cab-off'); page(G, 'press cab')   # (the tile reads Cab, dimmed: the owner, 2026-12-14)
        return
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

    say('\n== 5d. The Doubler (07 A3b; docs/nam-plan.md 5e, D7): Spread and its switch before Output level, and the line when it cannot be heard')
    page(G, 'page amp'); d = dump(G); D = d.get('doubler') or {}; L = d.get('layout', {})
    P = next(m['id'] for m in lr.get('/state')['members'] if any(r['id'] == G for r in m['rig']))
    WHO = next(m['name'] for m in lr.get('/state')['members'] if m['id'] == P)
    def dd(): return dump(G).get('doubler') or {}
    def edump():
        f = DRIVE + '/engine.json'
        if os.path.exists(f): os.remove(f)
        run('do engine dump ' + f); return json.load(open(f))
    def mixes(owner):
        f = DRIVE + '/mixes.json'
        if os.path.exists(f): os.remove(f)
        run('do tab mixer', 'wait 200', 'do mixertab mix %d' % owner, 'do mixertab select none', 'wait 400', 'do mixertab dump ' + f); return json.load(open(f))
    def strip_of(m, i): return next((x for x in m.get('strips', []) if x.get('id') == i), {})
    def back():
        run('do tab stage', 'wait 300'); do('select %d' % G, 300); do('activate %d' % G, 600); live(); page(G, 'page amp')
    check('the Doubler is in the strip: DOUBLER 100 points in from Output level, the right group starting at its label', D and D.get('x') == D.get('outputX', 0) - 100 and L.get('rightGroupLeft') == D['x'] - 45 and knob(d, 'DOUBLER') is not None, (D.get('x'), D.get('outputX'), L.get('rightGroupLeft')))
    check('...its switch under the read-out, at the Gate switch\'s height', D and D['switch'][1] == L['gateSwitch'][1] and abs(D['switch'][0] + D['switch'][2] / 2 - D['x']) <= 1, (D.get('switch'), L.get('gateSwitch')))
    check('it starts off at 6 ms: "6 ms · tight", the knob at 45 %', D.get('on') is False and abs(D.get('spread', 0) - 6) < 0.01 and D.get('readOut') == '6 ms · tight' and abs(D.get('dim', 0) - 0.45) < 0.01, D)
    check('the switch\'s help, off: "Doubler off", two guitarists, one on each side', D.get('switchHelpName') == 'Doubler off' and D.get('switchHelp', '').startswith('Makes your guitar sound like two guitarists playing the same part, one on each side') and 'It stays with %s: presets do not change it.' % WHO in D.get('switchHelp', ''), (D.get('switchHelpName'), D.get('switchHelp')))
    check('the knob\'s help: "Doubler spread 6 ms · tight", and first that the Doubler is off', D.get('knobHelpName') == 'Doubler spread 6 ms · tight' and D.get('knobHelp', '').startswith('The Doubler is off: turn it on with the switch under this knob. How far behind the copy plays'), (D.get('knobHelpName'), D.get('knobHelp')))
    check('the engine has it off', value_of(G, 'Doubler') == 0.0)
    page(G, 'knob DOUBLER drag -40', 50); D = dd()
    check('Spread turned while off: the switch\'s outline lights, the value moves, the Doubler stays off', D.get('nudged') is True and abs(D.get('spread', 0) - 9.0) < 0.05 and value_of(G, 'Doubler') == 0.0, (D.get('nudged'), D.get('spread')))
    check('...read with its tenth while it is turned: "9.0 ms · medium"', D.get('readOut') == '9.0 ms · medium', D.get('readOut'))
    time.sleep(1.3); D = dd()
    check('...and in whole milliseconds a moment later: "9 ms · medium"; the outline is out', D.get('readOut') == '9 ms · medium' and D.get('nudged') is False, (D.get('readOut'), D.get('nudged')))
    check('the engine has Spread at 9 ms (5 to 20)', abs(value_of(G, 'Doubler spread') * 15 + 5 - 9.0) < 0.05, value_of(G, 'Doubler spread'))
    page(G, 'knob DOUBLER double'); D = dd()
    check('a double-click puts it back to 6 ms', abs(D.get('spread', 0) - 6) < 0.01 and abs(value_of(G, 'Doubler spread') * 15 + 5 - 6) < 0.01, D.get('spread'))
    shots(G, 'doubler-off')
    page(G, 'press doubler'); D = dd()
    check('the switch turns the Doubler on in the engine; the knob at full strength', value_of(G, 'Doubler') == 1.0 and D.get('on') is True and D.get('dim') == 1.0, (value_of(G, 'Doubler'), D.get('dim')))
    check('the switch\'s help, on: the left on time, the copy a moment behind, pan not used, a little quieter is normal', D.get('switchHelpName') == 'Doubler on' and D.get('switchHelp', '').startswith('What you play is on the left, on time; a copy a moment behind is on the right. Its pan is not used while it is doubled.') and 'That is normal.' in D.get('switchHelp', '') and 'Main mix' not in D.get('switchHelp', ''), D.get('switchHelp'))
    check('the knob\'s help no longer says it is off', D.get('knobHelp', '').startswith('How far behind the copy plays: 5 ms is tight') and 'Double-click: 6 ms.' in D.get('knobHelp', ''), D.get('knobHelp'))
    for dy, want, ms in (('-400', '20 ms · loose', 20.0), ('400', '5 ms · tight', 5.0), ('-93', '12 ms · medium', 12.0)):
        page(G, 'knob DOUBLER drag ' + dy); time.sleep(1.2); D = dd()
        check('Spread dragged to %s: "%s"' % (ms, want), abs(D.get('spread', 0) - ms) < 0.05 and D.get('readOut') == want, (D.get('spread'), D.get('readOut')))
    page(G, 'knob DOUBLER double')
    E = edump(); outs = E.get('outputChoices', [])
    pair = next((c for c in outs if c >= 1000), None); single = next((c for c in outs if 0 <= c < 1000), None)
    if pair is None or single is None:
        say('   NOT TRIED: the line for one output (the copy\'s device offers no pair and single output: %s)' % outs)
    else:
        lr.cmd(a='mixOutput', owner=P, code=pair, wait=0.4); D = dd()
        check('%s\'s mix on a pair of outputs: they hear both sides, no line' % WHO, D.get('hears') == 'two' and D.get('note') == '', (D.get('hears'), D.get('note')))
        shots(G, 'doubler-on')
        lr.cmd(a='mixOutput', owner=P, code=single, wait=0.4); time.sleep(0.4); D = dd(); L = dump(G).get('layout', {})
        line = '%s can\'t hear the Doubler: one output' % WHO
        longer = line + ' \u00b7 see Hears through'
        check('...on one output: "%s" at the strip\'s bottom right' % line, D.get('hears') == 'one' and D.get('note') in (longer, line, 'Doubler not heard: one output') and D.get('noteWhole') == line and D.get('noteLong') == longer, (D.get('hears'), D.get('note')))
        say('        at 1440 the line reads: "%s"' % D.get('note'))
        r = D.get('noteRect', [0, 0, 0, 0]); ch = L.get('chooser', [0, 0, 0, 0])
        check('...ending 6 points short of the output meter, under the switch, inside the strip, at least 12 points clear of the chooser', r[0] >= ch[0] + ch[2] + 12 and r[0] >= L.get('rightGroupLeft', 0) - 90 and r[0] + r[2] <= L['outMeter'][0] + 3 and r[1] >= D['switch'][1] + D['switch'][3] and r[1] + r[3] <= L['strip'], (r, ch, L.get('rightGroupLeft'), L.get('outMeter'), D.get('switch')))
        check('...the short forms only where the long one does not fit: here it is "%s"' % longer, D.get('note') == longer, D.get('note'))
        check('...its help gives the whole reason, what to plug in, and what a click does', D.get('noteHelp', '').startswith('%s can\'t hear the Doubler. %s\'s mix plays from one output, so %s hears the plain guitar, as with the Doubler off.' % (WHO, WHO, WHO)) and D.get('noteHelp', '').endswith('Click: %s\'s mix, with Hears through open.' % WHO), D.get('noteHelp'))
        shots(G, 'doubler-one-output')
        f = DRIVE + '/mixes.json'
        def mdump():
            if os.path.exists(f): os.remove(f)
            run('do mixertab dump ' + f); return json.load(open(f))
        opens = mdump().get('outputMenuOpens', 0)
        page(G, 'press doublernote', 600); M = mdump()
        # (counted, as Tests/one_home.py does for "No headphones chosen": a test copy's menu may close at once)
        check('a click on the line: the Mixes tab on %s\'s mix, Hears through\'s menu opened (as "No headphones chosen" on a marker)' % WHO, M.get('mix') == P and M.get('outputMenuOpens', 0) == opens + 1, (M.get('mix'), P, opens, M.get('outputMenuOpens')))
        run('do mixertab closemenu', 'wait 200'); back()
        page(G, 'press doubler'); D = dd()
        check('the Doubler off: no line (the player hears the plain guitar either way)', D.get('on') is False and D.get('note') == '', (D.get('on'), D.get('note')))
        page(G, 'press doubler')

        say('   -- the Mixes tab')
        M = mixes(P); s0 = strip_of(M, G)
        want = 'One output: pan is off and %s can\'t hear the Doubler · choose a pair in Hears through' % WHO
        check('%s\'s mix on one output with the Doubler on: the band says "%s"' % (WHO, want), M.get('panOffLine') == want and M.get('doublerPlain') is True, M.get('panOffLine'))
        check('...its help says why and what to plug in', '%s can\'t hear the Doubler. %s\'s mix plays from one output, so a doubled guitar is heard plain' % (WHO, WHO) in M.get('bandHelp', ''), M.get('bandHelp'))
        check('...the doubled strip\'s pan reads "off": one output wins', s0.get('panDoubled') is True and s0.get('panShown') == 'off', (s0.get('panDoubled'), s0.get('panShown')))
        run('shot %s/mixes-doubler-one-output.png' % OUT, 'wait 200'); say('        picture: %s/mixes-doubler-one-output.png' % OUT)
        run('do engine mainoutput off', 'wait 300'); M = mixes(P); fp = M.get('freePair', '')
        named = 'One output: pan is off and %s can\'t hear the Doubler \u00b7 choose %s in Hears through' % (WHO, fp)
        check('with a pair free (the Main mix off for the moment), the line names it: "%s"' % named, fp.startswith('Outputs ') and M.get('panOffLine') == named, (fp, M.get('panOffLine')))
        check('...and so does its help: "then choose %s in Hears through."' % fp, M.get('bandHelp', '').endswith('then choose %s in Hears through.' % fp), M.get('bandHelp'))
        run('shot %s/mixes-doubler-one-output-named.png' % OUT, 'wait 200'); say('        picture: %s/mixes-doubler-one-output-named.png' % OUT)
        run('do engine mainoutput %d' % pair, 'wait 300')
        lr.cmd(a='mixOutput', owner=P, code=pair, wait=0.4); M = mixes(P); s0 = strip_of(M, G)
        check('on a pair: no line in the band; the strip\'s pan reads "doubled", with its help', M.get('panOffLine') == '' and M.get('doublerPlain') is False and s0.get('panShown') == 'doubled' and s0.get('panDoubledHelp', '').startswith('Pan (doubled): ') and ' is doubled: it plays on both sides, the played take left and the copy right' in s0.get('panDoubledHelp', '') and ('turn off the Doubler on %s\'s amp page.' % WHO) in s0.get('panDoubledHelp', ''), (M.get('panOffLine'), s0.get('panShown'), s0.get('panDoubledHelp')))
        run('shot %s/mixes-doubler-pair.png' % OUT, 'wait 200'); say('        picture: %s/mixes-doubler-pair.png' % OUT)
        run('do engine mainoutput %d' % single, 'wait 300'); M = mixes(0)
        check('the Main mix on one output: "One output: pan is off and the room can\'t hear the Doubler · choose a pair in Output"', M.get('panOffLine') == 'One output: pan is off and the room can\'t hear the Doubler · choose a pair in Output', M.get('panOffLine'))
        back(); D = dd()
        check('...and the switch\'s help adds that the room hears the plain guitar; %s still hears two sides, no line' % WHO, D.get('switchHelp', '').endswith('The Main mix plays from one output, so the room hears the plain guitar.') and D.get('note') == '', (D.get('switchHelp'), D.get('note')))
        run('do engine mainoutput %d' % pair, 'wait 300')
        page(G, 'press doubler'); M = mixes(P); s0 = strip_of(M, G)
        check('the Doubler off: the Mixes tab\'s pan is a pan again', s0.get('panDoubled') is False and s0.get('panShown') != 'doubled', s0.get('panShown'))
        back()
    if value_of(G, 'Doubler') == 1.0: page(G, 'press doubler')
    check('the Doubler is off again at the end of 5d', value_of(G, 'Doubler') == 0.0)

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
    page(G, 'board knob 0 drive drag -30'); check('Drive turns', value_of(G, 'Drive') > 0.5, value_of(G, 'Drive'))
    page(G, 'board knob 0 tight drag 20'); check('Tight turns', value_of(G, 'Tight') < 0.3, value_of(G, 'Tight'))
    shots(G, 'pedals-on')
    page(G, 'press footswitch'); check('and off', value_of(G, 'Boost') == 0.0)
    page(G, 'board knob 0 drive double'); page(G, 'board knob 0 tight double')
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
    check('the head at full (the card is warning enough), its knobs in view', d.get('dim') == 1.0 and knob(d, 'Gain') is not None)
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
        elif label != 'Pedals':   # (the Amp and Cab plates are rendered in the room: the room runs up behind the strip, darkened there, no flat band of ground: the owner, 2026-12-14)
            strip = [tuple(int(sm[k][i:i + 2], 16) for i in (0, 2, 4)) for k in ('input', 'chain', 'chooser') if sm.get(k)]
            check('%s: the room behind the strip, darkened (no flat brown band)' % label, len(strip) == 3 and max(max(c) for c in strip) <= 0x38, strip)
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

    say('\n== 12. The board (Design/07 A17): the Boost and the band\'s own pedals, Edit pedals, the saved pedals, the maker')
    run('size 1440 900', 'wait 600'); live(); page(G, 'page pedals')
    pmade = amp_models.write_pedals(MADE + '/pedals')
    def add_pedal(path, **look):
        before = amps()['pedalAdds']; lr.cmd(a='pedalAdd', file=path, wait=0.1, **look)
        for _ in range(200):
            a = amps()
            if a['pedalAdds'] > before: return a['lastPedal']
            time.sleep(0.05)
        raise Exception('nothing was said about ' + path)
    def board(*ids):
        lr.cmd(a='board', id=G, ids=','.join(ids), wait=0.3); a = ready(G); time.sleep(0.3); return a
    def B():
        return dump(G).get('board', {})
    def bp(i): return B()['pedals'][i]
    def names(b): return [p['name'] for p in b.get('pedals', [])]
    def maker(n=100):
        for _ in range(n):
            m = B().get('maker') or {}
            if m.get('stage') not in (None, 'checking', 'saving'): return m
            time.sleep(0.1)
        return B().get('maker') or {}
    def row_of(b, name): return next(i for i, r in enumerate(b['list']['rows']) if r['name'] == name)
    def preset_load(name):
        n = [q['name'] for q in params(G).get('presets', [])].index(name); lr.cmd(a='preset', id=G, n=n, wait=1.0); time.sleep(0.5); return ready(G)
    looks = dict(green=dict(name='Green Drive', knobs='drive,tone', paint='racing-green', knobStyle='black', light='green'),
                 fuzz=dict(name='Big Fuzz', knobs='drive,tone,blend', paint='signal-red', knobStyle='metal', light='blue'),
                 clean=dict(name='Clean Boost', knobs='', paint='orange', knobStyle='cream', light='green'),
                 comp=dict(name='Comp', knobs='blend', paint='teal', knobStyle='black', light='blue'))
    made_p = {k: add_pedal(pmade[f], **looks[k]) for k, f in (('green', 'drive_a'), ('fuzz', 'drive_b'), ('clean', 'unity'), ('comp', 'a2_1'))}
    check('four pedal files made into saved pedals by the test copy\'s command', all(x['ok'] for x in made_p.values()), [(k, x['ok'], x['error']) for k, x in made_p.items()])
    GREEN, FUZZ, CLEAN, COMP = (made_p[k]['id'] for k in ('green', 'fuzz', 'clean', 'comp'))

    say('        one to four pedals, in play')
    board('boost'); b = B()
    check('the Boost alone: one pedal, no order marks, the button reads Edit pedals', names(b) == ['Boost'] and b['marks'] is False and b['button'] == 'Edit pedals' and b['buttonEnabled'], (names(b), b.get('marks'), b.get('button')))
    p = b['pedals'][0]; on = p['on']
    check('the Boost: layout 2, slate, its Drive and Tight on the art\'s places', p['layout'] == 2 and p['paint'] == 'slate' and p['kinds'] == ['drive', 'tight'] and len([k for k in p['knobs'] if k['visible']]) == 2, p)
    check('its line: one pedal, the long form', p['line'] == ('Boost on' if on else 'Boost off \u00b7 click the footswitch to turn it on'), p['line'])
    check('the tile says Pedals, on or off, and names them in its help', b['tile'] == 'Pedals' and b['tileHelp'].startswith('Pedals: Boost '), (b['tile'], b['tileHelp']))
    shots(G, 'board-1')
    board('boost', GREEN); b = B(); g = b['pedals'][1]
    check('two: the order marks and one chevron; Green Drive after the Boost, put on and on, three knobs (Level always)', b['marks'] and b['chevrons'] == 1 and names(b) == ['Boost', 'Green Drive'] and g['on'] and g['layout'] == 3 and sorted(g['kinds']) == ['drive', 'level', 'tone'], (b['marks'], b['chevrons'], g))
    lv = next(k for k in g['knobs'] if k['kind'] == 'level')
    check('a pedal knob\'s help line is the engine\'s words (Level 5.0 ...) and its fixed help', lv['helpName'].startswith('Level 5.0') and lv['help'] == 'How loud the pedal is when it is on. At 5 it is as loud as recorded.', (lv['helpName'], lv['help']))
    check('the line under it: "Green Drive on"; the footswitch\'s help', g['line'] == 'Green Drive on' and g['parts']['footswitch']['helpName'] == 'Green Drive on' and g['parts']['footswitch']['help'] == 'Click to turn it off.', (g['line'], g['parts'].get('footswitch')))
    shots(G, 'board-2')
    board('boost', GREEN, FUZZ); shots(G, 'board-3'); b = B()
    check('three: Big Fuzz with four knobs, Metal caps, the blue light', names(b) == ['Boost', 'Green Drive', 'Big Fuzz'] and b['pedals'][2]['layout'] == 4 and b['pedals'][2]['cap'] == 'board_metal' and b['pedals'][2]['light'] == 'blue', b['pedals'][2])
    board('boost', GREEN, FUZZ, CLEAN); page(G, 'board knob 2 drive drag -40'); page(G, 'board knob 1 tone drag 30'); b = B()
    check('four: the board is full (four in one row), Clean Boost with Level alone, Cream caps', names(b) == ['Boost', 'Green Drive', 'Big Fuzz', 'Clean Boost'] and b['pedals'][3]['layout'] == 1 and b['pedals'][3]['cap'] == 'board_cream' and b['chevrons'] == 3, [(p['name'], p['layout'], p['cap']) for p in b['pedals']])
    check('the knobs turn the engine\'s parameters', abs(bp(2)['values'][bp(2)['kinds'].index('drive')] - 5.0) > 0.5 and abs(bp(1)['values'][bp(1)['kinds'].index('tone')] - 5.0) > 0.5, (bp(2)['values'], bp(1)['values']))
    check('the knobs in reading order, Drive first, Level top right (the beginner-advocate): Green Drive drive, level, tone; Big Fuzz drive, level, tone, blend; Clean Boost level; the Boost drive, tight',
          [p['kinds'] for p in b['pedals']] == [['drive', 'tight'], ['drive', 'level', 'tone'], ['drive', 'level', 'tone', 'blend'], ['level']], [p['kinds'] for p in b['pedals']])
    kx = {k['kind']: (k['x'], k['y']) for k in b['pedals'][2]['knobs']}
    check('on the page too: Big Fuzz\'s Drive top left, Level top right, Tone and Blend below', kx['drive'][0] < kx['level'][0] and kx['drive'][1] == kx['level'][1] and kx['tone'][1] > kx['drive'][1] and kx['tone'][0] < kx['blend'][0], kx)
    page(G, 'board pointat 2 drive'); w = bp(2)['line']; page(G, 'board pointat -1 none')
    check('a knob pointed at: its name and value in the line under its pedal, then the line again', w == 'Drive %.1f' % bp(2)['values'][0] and bp(2)['line'] == 'Big Fuzz on', (w, bp(2)['line']))
    xs = [p['body'][0] for p in b['pedals']]
    check('left to right, inside the page, none overlapping', xs == sorted(xs) and xs[0] > 0 and b['pedals'][3]['body'][0] + b['pedals'][3]['body'][2] < 1440 and all(xs[i] + b['pedals'][i]['body'][2] < xs[i + 1] for i in range(3)), [p['body'] for p in b['pedals']])
    shots(G, 'board-4')

    say('        the board against art/pedal_proof.py')
    blender = '/Applications/Blender.app/Contents/MacOS/Blender'; rend = lr.REPO + '/build-art/pedal-proof/r'
    if os.path.exists(blender) and os.path.exists(rend + '/page.json'):
        spec, shot, out = OUT + '/board-proof-pedals.json', OUT + '/board-page-noprint.png', OUT + '/board-proof'
        json.dump(B()['pedals'], open(spec, 'w')); page(G, 'board shot %s noprint' % shot, 1500); page(G, 'board shot %s' % (OUT + '/board-page-full.png'), 1500)
        r = subprocess.run([blender, '-b', '--factory-startup', '-P', lr.REPO + '/Tests/amp_board_proof.py', '--', lr.REPO + '/Assets/amp', rend, spec, shot, out], capture_output=True, text=True, timeout=600)
        line = next((l for l in r.stdout.splitlines() if l.startswith('PROOF {')), None)
        res = json.loads(line[6:]) if line else {}
        say('        %s' % (res or r.stdout[-800:] + r.stderr[-800:]))
        check('the page\'s board is pedal_proof.py\'s, over the pedals\' bodies: at most 3/255 apart, 99.9 %% within 2', res.get('bodyMax', 99) <= 3 and res.get('bodyOver3', 1) == 0, res)
        check('and over the whole picture (the floor\'s JPEG decoded by another library), within a few /255 on average', res.get('allMean', 99) < 1.5, res)
        say('        pictures: %s, %s/proof.png, %s/difference_x16.png' % (shot, out, out))
    else:
        say('        (not compared: no Blender, or no build-art/pedal-proof/r)')

    say('        footswitches, the held cue, the tile')
    page(G, 'board press footswitch 1'); b = B()
    check('Green Drive\'s footswitch turns it off; the line says so (short form, four pedals)', not b['pedals'][1]['on'] and b['pedals'][1]['line'] == 'Green Drive off \u00b7 click the footswitch', b['pedals'][1]['line'])
    for i in range(4):
        if bp(i)['on']: page(G, 'board press footswitch %d' % i)
    check('all off: the tile still reads Pedals (dimmed)', B()['tile'] == 'Pedals', B()['tile'])
    for i in range(4): page(G, 'board press footswitch %d' % i)
    check('all on: Pedals', B()['tile'] == 'Pedals' and all(p['on'] for p in B()['pedals']), [p['on'] for p in B()['pedals']])
    page(G, 'board hold 2 on'); shots(G, 'board-held'); page(G, 'board hold 2 off')

    say('        Edit pedals')
    page(G, 'board edit'); b = B()
    check('Edit pedals: the button reads Done; the board is full: its line with Saved pedals..., no outline', b['editing'] and b['button'] == 'Done' and b['savedLink'] and b['editLine'].startswith('The board is full') and 'outline' not in b, (b['button'], b['editLine'], b.get('outline')))
    check('each pedal has its take-off button; the arrows are missing at the row\'s ends', all('takeoff' in p['parts'] for p in b['pedals']) and 'left' not in b['pedals'][0]['parts'] and 'right' in b['pedals'][0]['parts'] and 'right' not in b['pedals'][3]['parts'], [list(p['parts']) for p in b['pedals']])
    shots(G, 'edit-full')
    page(G, 'board saved', 300); b = B()
    check('Saved pedals... opens the list from a full board, where a row cannot be put on', b.get('list') and b['list']['place'] is False and [r['name'] for r in b['list']['rows']] == ['Boost', 'Green Drive', 'Big Fuzz', 'Clean Boost', 'Comp'], b.get('list'))
    page(G, 'board list %d' % row_of(b, 'Comp')); check('a click on a row says the board is full', dump(G).get('said') == 'The board is full: take a pedal off to add another.', dump(G).get('said'))
    page(G, 'board listkey escape', 300); check('Escape closes the list', 'list' not in B())
    page(G, 'board knob 3 level drag -30'); level_was = bp(3)['values'][0]
    page(G, 'board press takeoff 3', 300); b = B()
    check('x takes Clean Boost off at once: three pedals, the Undo line, one outline after the last', names(b) == ['Boost', 'Green Drive', 'Big Fuzz'] and b['undoLine'] == 'Clean Boost was taken off. Undo' and 'outline' in b and b['outline'][0] > b['pedals'][2]['body'][0], (names(b), b.get('undoLine'), b.get('outline')))
    check('the edit line: up to four, drag, left to right', b['editLine'] == 'Up to 4 pedals. Drag one to move it. The sound goes left to right.', b['editLine'])
    shots(G, 'edit')
    page(G, 'board undo', 300); b = B()
    check('Undo puts it back where it was, with its knob as it was', names(b) == ['Boost', 'Green Drive', 'Big Fuzz', 'Clean Boost'] and abs(b['pedals'][3]['values'][0] - level_was) < 0.01, (names(b), b['pedals'][3]['values'], level_was))
    page(G, 'board press right 0', 300); b = B()
    check('> moves the Boost one place right, nearer the amp', names(b) == ['Green Drive', 'Boost', 'Big Fuzz', 'Clean Boost'] and b['undoLine'] == 'Boost moved. Undo', (names(b), b['undoLine']))
    page(G, 'key command + z', 300); check('Cmd Z undoes the move', names(B()) == ['Boost', 'Green Drive', 'Big Fuzz', 'Clean Boost'], names(B()))
    page(G, 'board key 1 alt + cursor right', 300); check('Option-Right on a focused pedal moves it', names(B()) == ['Boost', 'Big Fuzz', 'Green Drive', 'Clean Boost'], names(B()))
    page(G, 'board drag 0 3', 300); check('a drag to the last place moves it there', names(B()) == ['Big Fuzz', 'Green Drive', 'Clean Boost', 'Boost'], names(B()))
    page(G, 'board drag 0 2 hold', 100); b = B(); shots(G, 'edit-drag')
    check('a drag: the sentence under the board, and a bar in the gap where it lands (after Clean Boost, before the Boost)', b['dragLine'] == 'Drop to put Big Fuzz between Clean Boost and Boost.' and b['dropBar'] and b['pedals'][2]['body'][0] + b['pedals'][2]['body'][2] < b['dropBar'][0] < b['pedals'][3]['body'][0], (b['dragLine'], b['dropBar']))
    check('while dragged: no x and no buttons on the picked-up pedal, its place shown empty, the pedal it is over known (its line hidden)', b['pedals'][0]['parts'] == {} and b['dragHole'] and b['dragOver'] == 2 and 'takeoff' not in b['pedals'][2]['parts'] and 'takeoff' in b['pedals'][1]['parts'] and not any(k['visible'] for k in b['pedals'][0]['knobs']), (b['pedals'][0]['parts'], b['dragHole'], b['dragOver'], list(b['pedals'][2]['parts'])))
    page(G, 'board drag 0 0', 300); b = B()
    check('let go where it was: its knobs and buttons back', 'takeoff' in b['pedals'][0]['parts'] and 'takeoff' in b['pedals'][2]['parts'] and all(k['visible'] for k in b['pedals'][0]['knobs']) and not b['dragHole'], (list(b['pedals'][0]['parts']), b['dragHole']))
    page(G, 'board key 3 backspace', 300); b = B()
    check('Delete takes the focused pedal off (the Boost)', names(b) == ['Big Fuzz', 'Green Drive', 'Clean Boost'], names(b))
    page(G, 'board menu 0 5', 400); b = B()
    rows = {r['name']: r for r in b['list']['rows']}
    check('Saved pedals... (right-click) opens the saved pedals: the Boost first and free, the ones on the board grey with why; with three of the band\'s own on, only the Boost fits', b['list']['place'] and b['list']['rows'][0]['name'] == 'Boost' and rows['Boost']['enabled'] and rows['Green Drive']['reason'] == 'On the board' and not rows['Green Drive']['enabled'] and rows['Comp']['reason'] == 'Three added already' and rows['Comp']['help'] == "Comp can't go on: a board holds the Boost and three more pedals, and three are on it. Take one off first, or put the Boost back.", b['list'])
    check('and the outline reads Put the Boost back, "Only the Boost fits in this place."', b['outlineTitle'] == 'Put the Boost back' and b['outlineHelp'] == 'Only the Boost fits in this place.', (b.get('outlineTitle'), b.get('outlineHelp')))
    shots(G, 'list-pedals')
    page(G, 'board listkey escape', 300); page(G, 'board press outline 0', 400); b = B()
    check('a click on Put the Boost back puts it back, last, on: "Boost is on the board and on."', names(b) == ['Big Fuzz', 'Green Drive', 'Clean Boost', 'Boost'] and b['pedals'][3]['on'] and value_of(G, 'Boost') == 1.0 and b['pedals'][3]['line'] == 'Boost is on the board and on.' and 'list' not in b, (names(b), b['pedals'][3]['on'], b['pedals'][3]['line']))
    board('boost', GREEN, FUZZ); page(G, 'board press outline 0', 400)
    used = ready(G)['room']['used']; lr.cmd(a='bandRoom', limit=used + 0.0001, wait=0.2); page(G, 'board listkey escape', 300); page(G, 'board press outline 0', 400); b = B()
    rows = {r['name']: r for r in b['list']['rows']}
    check('the computer at its limit: a pedal that would not fit is grey, "Computer at its limit", and says what to do', rows['Comp']['reason'] == 'Computer at its limit' and 'cannot go on the board: this computer is at its limit' in rows['Comp']['help'], rows['Comp'])
    page(G, 'board list %d' % row_of(b, 'Comp')); check('a click on it says the sentence and changes nothing', 'Comp cannot go on the board' in dump(G).get('said', '') and names(B()) == ['Boost', 'Green Drive', 'Big Fuzz'], dump(G).get('said'))
    lr.cmd(a='bandRoom', limit=LIMIT, wait=0.2)
    gone = add_pedal(pmade['a1_1'], name='Gone', knobs='drive', paint='olive', knobStyle='black', light='green')
    os.remove(lr.DATA + '/Pedals/' + gone['id'] + '.nam'); page(G, 'board listkey escape', 300); page(G, 'board press outline 0', 400)
    r = {x['name']: x for x in B()['list']['rows']}.get('Gone', {})
    check('a saved pedal whose copy has gone: grey, "File gone", and what to do', gone['ok'] and r.get('reason') == 'File gone' and not r.get('enabled') and r.get('help') == "Gone's file is gone from this computer. Find the file to use it again.", r)
    page(G, 'board listkey escape', 300); page(G, 'board findsaved %s %s' % (gone['id'], pmade['drive_b']), 800)
    check('Find the file... for it with another file: "That is not Gone..." and still gone', dump(G).get('said') == "That is not Gone. Choose Gone's file." and not os.path.exists(lr.DATA + '/Pedals/' + gone['id'] + '.nam'), dump(G).get('said'))
    page(G, 'board findsaved %s %s' % (gone['id'], pmade['a1_1']), 1000); page(G, 'board press outline 0', 400)
    r = {x['name']: x for x in B()['list']['rows']}.get('Gone', {})
    check('with its own file: "Gone is back.", the copy written again, the row no longer File gone, its look kept', dump(G).get('said') == 'Gone is back.' and os.path.getsize(lr.DATA + '/Pedals/' + gone['id'] + '.nam') == os.path.getsize(pmade['a1_1']) and r.get('reason') != 'File gone' and any(x['id'] == gone['id'] and x['name'] == 'Gone' for x in amps()['pedals']), (dump(G).get('said'), r))
    page(G, 'board rename %d Green Drive' % row_of(B(), 'Comp')); check('rename: a name the band has is refused', dump(G).get('said') == 'The band has a pedal called Green Drive. Choose another name.', dump(G).get('said'))
    page(G, 'board rename %d %s' % (row_of(B(), 'Comp'), 'A name much too long to print on any pedal at all, ever, anywhere')); check('rename: too long to print', dump(G).get('said') == 'Too long to print on the pedal: shorten it.', dump(G).get('said'))
    page(G, 'board rename %d Squeeze' % row_of(B(), 'Comp'), 300)
    check('rename: the band\'s name for it changes', any(x['name'] == 'Squeeze' for x in amps()['pedals']), [x['name'] for x in amps()['pedals']])
    page(G, 'board listkey escape', 300)

    say('        the maker')
    page(G, 'board pedalfile ' + pmade['a2_2'], 300); m = maker()
    check('a pedal file: the maker, titled New pedal, named from the file, Drive and Tone ticked, Level always', m.get('stage') == 'make' and m['title'] == 'New pedal' and m['name'] == 'Script A2 pedal 2' and m['knobs'] == 'drive,tone,level' and m['levelFixed'], m)
    check('12 paints, Black, Cream and Metal knobs, Green and Blue lights (no red, no orange, no white: the art has none)', len(m['paints']) == 12 and [c.split(' ')[0] for c in m['caps']] == ['black', 'cream', 'metal'] and m['lights'] == ['green', 'blue'], (m['paints'], m['caps'], m['lights']))
    check('a paint at random, not the Boost\'s slate; Save and put on the board', m['paint'] in m['paints'] and m['paint'] != 'slate' and m['main'] == 'Save and put on the board' and m['mainEnabled'], (m['paint'], m['main']))
    for nm, want in (('Green Drive', 'The band has a pedal called Green Drive. Choose another name.'), ('boost', 'The band has a pedal called Boost. Choose another name.'),
                     ('A name much too long to print on any pedal at all, ever, anywhere', 'Too long to print on the pedal: shorten it.')):
        page(G, 'board maker name ' + nm); m = B()['maker']
        check('the maker\'s name check: %s' % want, m['problem'] == want and not m['mainEnabled'], (m['problem'], m['mainEnabled']))
    page(G, 'board maker name Wah Wah'); page(G, 'board maker tick blend on'); page(G, 'board maker paint cream'); m = B()['maker']
    check('Cream knobs are not offered on Cream paint (the stage-artist\'s note)', 'cream (not offered)' in m['caps'] and m['cap'] != 'cream' and m['note'], (m['caps'], m['note']))
    check('Blend ticked: the preview has four knobs', m['previewLayout'] == 4 and m['knobs'] == 'drive,tone,blend,level', m)
    check('Level cannot be unticked (the page refuses: "cannot tick level"), and is drawn ticked at full strength', page(G, 'board maker tick level off') is False and B()['maker']['knobs'].endswith('level') and B()['maker']['levelFixed'])
    check('the maker\'s knob lines, one line each', B()['maker']['knobLines'] == 'How hard your guitar hits it. 5 is as recorded. | Brighter or darker. At 5 it sounds as recorded. | 0 is your clean guitar only, 10 the pedal only. | Always there. How loud it is when it is on.', B()['maker']['knobLines'])
    page(G, 'board maker paint sky-blue'); page(G, 'board maker cap cream'); page(G, 'board maker light blue'); shots(G, 'maker')
    page(G, 'board maker main', 300)
    for _ in range(100):
        b = B()
        if 'maker' not in b and 'Wah Wah' in names(b): break
        time.sleep(0.1)
    check('Save: the pedal is on the board, last, on, and says so under it', names(b)[-1] == 'Wah Wah' and b['pedals'][-1]['on'] and b['pedals'][-1]['line'] == 'Wah Wah is on the board and on.' and b['pedals'][-1]['cap'] == 'board_cream' and b['pedals'][-1]['paint'] == 'sky-blue', (names(b), b['pedals'][-1]))
    board('boost', GREEN)
    page(G, 'board pedalfile ' + pmade['drive_a'], 300); m = maker()
    check('a file the band has: "already, as Green Drive", Put Green Drive on the board', m.get('stage') == 'already' and m['sentence'] == 'The band has this pedal already, as Green Drive.' and m['main'] == 'Put Green Drive on the board', m)
    page(G, 'board maker cancel', 300)
    page(G, 'board pedalfile ' + made['a1_44k'], 300); m = maker()
    check('a file refused: its sentence in orange, Choose another file...', m.get('stage') == 'refused' and '44.1' in m['sentence'] and m['main'] == 'Choose another file...', m)
    page(G, 'board maker cancel', 300)
    page(G, 'board pedalfile ' + made['speaker'], 300); m = maker()
    check('a file that says it is an amp: asked, Add it as an amp sound, Use it as a pedal anyway', m.get('stage') == 'looksAmp' and m['sentence'] == 'This file looks like an amp sound, not a pedal. Amp sounds go on the Amp page.' and m['main'] == 'Add it as an amp sound' and m['other'] == 'Use it as a pedal anyway', m)
    page(G, 'board maker other'); check('Use it as a pedal anyway: the maker', B()['maker']['stage'] == 'make')
    page(G, 'board maker cancel', 300)
    used = ready(G)['room']['used']; lr.cmd(a='bandRoom', limit=used + 0.0001, wait=0.2)
    page(G, 'board pedalfile ' + pmade['a2_3'], 300); m = maker()
    check('the computer at its limit: the maker opens, says so, and saves without placing', m.get('stage') == 'make' and m['atLimit'] and m['main'] == 'Save to saved pedals', m)
    shots(G, 'maker-limit'); page(G, 'board maker cancel', 300); lr.cmd(a='bandRoom', limit=LIMIT, wait=0.2)
    page(G, 'board saved', 300) if B().get('savedLink') else page(G, 'board press outline 0', 400)
    page(G, 'board look %d' % row_of(B(), 'Green Drive'), 300); page(G, 'board maker tick drive off'); m = B()['maker']
    check('Change how it looks: taking a knob from a pedal in use warns, and Save reads Save for everyone', m['mode'] == 'change' and m['title'] == 'Change Green Drive' and "board" in m['warning'] and 'Drive goes back to 5' in m['warning'] and m['main'] == 'Save for everyone', (m['warning'], m['main']))
    page(G, 'board maker cancel', 300)

    say('        a pedal deleted, then missing; a pedal with no room')
    board('boost', GREEN, FUZZ); lr.cmd(a='ampPreset', id=G, name='Board test', wait=0.6)
    page(G, 'board press outline 0', 400); page(G, 'board delete %d' % row_of(B(), 'Green Drive'), 300); s = B().get('sheet', {})
    check('Delete...: the sheet names its board and its preset, Cancel and Delete Green Drive (red text)', s.get('title') == 'Delete Green Drive from the saved pedals?' and "'s board" in s['lines'][0] and 'Board test' in s['lines'][0] and s['buttons'] == 'Cancel | Delete Green Drive' and s['deleteStyle'] == 'danger', s)
    check('one preset: "The preset is not changed: it will play without Green Drive and show it as missing."', any('The preset is not changed: it will play without Green Drive and show it as missing.' in l for l in s.get('lines', [])), s.get('lines'))
    check('it says it cannot be undone and that your own file is not touched', any('cannot be undone' in l and 'Your own file is not touched' in l for l in s.get('lines', [])), s.get('lines'))
    shots(G, 'delete-sheet')
    page(G, 'board sheet delete', 500); b = B()
    check('deleted: off the board and out of the saved pedals, and said', names(b) == ['Boost', 'Big Fuzz'] and not any(x['id'] == GREEN for x in amps()['pedals']) and dump(G).get('said') == 'Green Drive was deleted from the saved pedals.', (names(b), dump(G).get('said')))
    preset_load('Board test'); b = B(); gp = b['pedals'][1]
    check('a preset loaded: "Green Drive was deleted..." has gone', dump(G).get('said') != 'Green Drive was deleted from the saved pedals.', dump(G).get('said'))
    check('the preset that holds it brings it back missing: an outline with its name, Find the file... and Take it off, nothing orange', gp['state'] == 'missing' and not gp['drawn'] and 'find' in gp['parts'] and 'take' in gp['parts'] and gp['line'] == '' and 'not on this computer' in gp['help'], gp)
    shots(G, 'missing-pedal')
    page(G, 'board find 1 ' + pmade['drive_b'], 800); check('another file: "That is not Green Drive..."', bp(1)['line'] == "That is not Green Drive. Choose Green Drive's file.", bp(1)['line'])
    page(G, 'board find 1 ' + pmade['drive_a'], 800); m = maker()
    check('its own file: the maker "Green Drive is back", Cream, Black, Green, only Save', m.get('mode') == 'back' and m['title'] == 'Green Drive is back' and m['paint'] == 'cream' and m['cap'] == 'black' and m['light'] == 'green' and m['main'] == 'Save' and not m['cancel'] and 'cream (not offered)' in m['caps'] and m['note'] == 'Cream knobs are not offered on Cream paint: they hardly show.' and m['backNote'] == 'Live Room found the sound, but not how the pedal looked. Choose its look again, or press Save to keep this one.', m)
    shots(G, 'maker-back'); page(G, 'board maker main', 800)
    for _ in range(100):
        if ready(G)['board'][1]['state'] == 'playing': break
        time.sleep(0.1)
    check('saved: it plays again in its place', bp(1)['state'] in ('playing', 'loading') and bp(1)['name'] == 'Green Drive' and bp(1)['drawn'], bp(1))
    say('        a damaged copy, found again')
    copy = lr.DATA + '/Pedals/' + bp(1)['id'] + '.nam' if 'id' in bp(1) else None
    copy = copy or next(lr.DATA + '/Pedals/' + x['id'] + '.nam' for x in amps()['pedals'] if x['name'] == 'Green Drive')
    board('boost')
    with open(copy, 'w') as f: f.write('{ this is not a pedal ' + 'x' * 4000)
    gid = os.path.basename(copy)[:-4]; board('boost', gid)
    for _ in range(100):
        if ready(G)['board'][1]['state'] not in ('loading', 'playing'): break
        time.sleep(0.1)
    gp = bp(1)
    check('junk over its copy: "Could not be read", Find the file... and Take it off, the help as written, no stale "is back"', gp['state'] == 'unreadable' and 'find' in gp['parts'] and 'take' in gp['parts'] and gp['line'] == '' and gp['help'] == "Green Drive's file could not be read. Playing without it. Find the file, or take it off the board.", gp)
    check('Take it off stands under Find the file...', 'find' in gp['parts'] and 'take' in gp['parts'] and gp['parts']['take']['rect'][1] >= gp['parts']['find']['rect'][1] + gp['parts']['find']['rect'][3], gp['parts'])
    shots(G, 'unreadable-pedal')
    page(G, 'board find 1 ' + pmade['drive_b'], 800); check('another file: "That is not Green Drive..."', bp(1)['line'] == "That is not Green Drive. Choose Green Drive's file.", bp(1)['line'])
    page(G, 'board find 1 ' + pmade['drive_a'], 1000)
    for _ in range(100):
        if ready(G)['board'][1]['state'] == 'playing': break
        time.sleep(0.1)
    check('its own file: no maker, the copy written again, it plays in its place, "Green Drive is back."', not B().get('maker') and os.path.getsize(copy) == os.path.getsize(pmade['drive_a']) and ready(G)['board'][1]['state'] == 'playing' and bp(1)['drawn'] and bp(1)['line'] == 'Green Drive is back.', (B().get('maker'), bp(1)))
    board('boost'); used = ready(G)['room']['used']; lr.cmd(a='bandRoom', limit=used + 0.0001, wait=0.2); preset_load('Board test'); b = B()
    nr = [p for p in b['pedals'] if p['state'] == 'noRoom']
    page(G, 'board edit') if not B()['editing'] else None; b = B(); nr = [p for p in b['pedals'] if p['state'] == 'noRoom']
    check('in edit mode, a pedal\'s arrows stand clear of its Try again', all(p['parts']['left']['rect'][1] >= p['parts']['again']['rect'][1] + p['parts']['again']['rect'][3] for p in nr if 'left' in p['parts']), [(p['parts'].get('again'), p['parts'].get('left')) for p in nr])
    check('settings that bring pedals with no room: drawn at 40 %, light dark, "Not playing: computer at its limit", Try again', nr and all(abs(p['dim'] - 0.4) < 1e-6 and not p['lit'] and p['line'] == 'Not playing: computer at its limit' and 'again' in p['parts'] for p in nr), [(p['name'], p['state'], p['dim'], p['line']) for p in b['pedals']])
    shots(G, 'no-room')
    lr.cmd(a='bandRoom', limit=LIMIT, wait=0.2); i = b['pedals'].index(nr[0]) if nr else 1; page(G, 'board press again %d' % i, 600)
    check('Try again with room: it plays', bp(i)['state'] in ('playing', 'loading'), bp(i)['state'])

    say('        during a take; the empty board')
    page(G, 'board edit') if not B()['editing'] else None
    lr.cmd(a='pretendTake', on=True, wait=0.3); time.sleep(0.4); b = B()
    check('a take: edit mode ends, Edit pedals is grey and says why', not b['editing'] and not b['buttonEnabled'] and b['buttonHelp'] == 'Not while recording: press Stop first.', (b['editing'], b['buttonEnabled'], b['buttonHelp']))
    check('the footswitches still work', page(G, 'board press footswitch 0') is True and page(G, 'board press footswitch 0') is True)
    lr.cmd(a='pretendTake', on=False, wait=0.3)
    board(); b = B()
    check('an empty board: the line in the middle, the tile No pedals', b['pedals'] == [] and b['emptyLine'] == 'No pedals on the board. Press Edit pedals, above, to add one.' and b['tile'] == 'No pedals', (b['emptyLine'], b['tile']))
    shots(G, 'board-empty')
    board('boost'); page(G, 'page amp')

    lr.stop()

try:
    main()
finally:
    try: lr.stop()
    except Exception: pass
    print('\n%s' % ('ALL OK' if not fails else '%d FAILED: %s' % (len(fails), fails)))
    print(subprocess.run('ps -axo pid,command | grep "MacOS/Live Room" | grep -v grep', shell=True, capture_output=True, text=True).stdout)

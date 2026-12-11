# The still room's rigs (Source/StageArt.h, stage::layout; docs/stage-photoreal-plan.md 10.4): at a place the pedalboard
# and the leads are all or nothing and never without the amp they belong to, so no lead runs to something that is not
# drawn and no board lies there without its leads; and a place shows a keyboard or a guitar's rig, never both.
#
# No picture is needed: the test writes a small catalogue of its own (a stage.json only, with the app's eight places read
# from Source/StagePlaces.cpp) and asks the test copy what stage::layout puts on its spots for the band as it is
# (`do engine pieces <catalogue folder> <file.json>`). Three gaps are built into that catalogue on purpose:
#   r3 has no picture of the Nolly leads, r4 has no picture of the Nolly board, r2's leads are not named for Tone King.
# The band is made with the phone's commands. The amp plugins must be on this Mac (Tone King, Nolly, Darkglass); a part
# whose plugin is not there says so and is not counted as passed.
#   python3 Tests/stage_leads.py
# Silent test copy with its own data folder (Tests/lr.py); never the real app. One copy at a time: it waits for another.
import functools, json, os, re, shutil, sys, time
print = functools.partial(print, flush=True)
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import lr

DRIVE = lr.WORK + '/drive'
ART = lr.WORK + '/leads-art'
OUT = DRIVE + '/pieces.json'
FLOOR_KINDS = ('amp', 'lead', 'keys', 'stand', 'board', 'mic')   # far to near at a place (the test's own order)
NOLLY = ['clean', 'crunch', 'rhythm', 'lead']
STANDS = ['strat', 'lespaul', 'es335', 'acoustic', 'pbass', 'pjbass']
TONEKING = ['toneking_' + c for c in ('turquoise', 'red', 'brown', 'cream')]
NOLLYS = ['nolly_%s_%s' % (h, c) for h in NOLLY for c in NOLLY]
DARKGLASS = ['darkglass_2x10', 'darkglass_8x10']
BOARDS = ['board_toneking', 'board_nolly', 'board_darkglass_b7k', 'board_darkglass_vdu']
FAMILY = {'toneking': 'board_toneking', 'nolly': 'board_nolly', 'darkglass': 'board_darkglass'}

failures, count, not_run = [], [0], []
def check(what, ok, detail=None):
    count[0] += 1
    print(('ok    ' if ok else 'FAIL  ') + what + ('' if ok or detail is None else '   %r' % (detail,)))
    if not ok: failures.append(what)

def app_table():
    """the app's places and orders of preference, from Source/StagePlaces.cpp"""
    text = open(lr.REPO + '/Source/StagePlaces.cpp', encoding='utf-8').read()
    text = text[text.index('p.stations = {'):]
    stations = re.findall(r'\{ "(\w+)", "([^"]+)",\s+[^,]*?(?:\{[^}]*\})?[^,]*, "(\w+)" \}', text[:text.index('};')])
    prefer = {k: re.findall(r'"(\w+)"', re.search(r'p\.%s\s*= \{([^}]*)\}' % k, text).group(1)) for k in ('drums', 'guitar', 'bass', 'keys', 'vocals')}
    return stations, prefer

def write_catalogue():
    stations, prefer = app_table()
    shutil.rmtree(ART, ignore_errors=True); os.makedirs(ART)
    spots, layers, leads = [], {}, {}
    box = [10, 10, 20, 20]
    def layer(spot, items):
        layers[spot] = {i: {'box': box, 'shadowBox': box, 'hitScale': 4} for i in items}
    for n, (sid, name, art) in enumerate(stations):
        if sid == 'd1':
            spots += [{'id': 'd1.kit', 'station': sid, 'kind': 'kit', 'order': n * 10}, {'id': 'd1.mic', 'station': sid, 'kind': 'mic', 'order': n * 10 + 1}]
            layer('d1.kit', ['drums_blue', 'drums_black']); layer('d1.mic', ['mic'])
            continue
        for k, kind in enumerate(FLOOR_KINDS):
            spots.append({'id': '%s.%s' % (art, kind), 'station': sid, 'kind': kind, 'order': n * 10 + k})
        layer(art + '.stand', STANDS)
        layer(art + '.amp', TONEKING + NOLLYS + DARKGLASS + ['plain_combo', 'plain_basscab'])
        layer(art + '.board', [b for b in BOARDS if not (sid == 'r4' and b == 'board_nolly')])                 # gap: no Nolly board at r4
        layer(art + '.lead', [l for l in ('lead_toneking', 'lead_nolly', 'lead_darkglass', 'lead_darkglass_vdu')
                              if not (sid == 'r3' and l == 'lead_nolly')])                                     # gap: no Nolly leads at r3
        layer(art + '.mic', ['mic']); layer(art + '.keys', ['keys'])
    for a in TONEKING: leads[a] = 'lead_toneking'
    for a in NOLLYS: leads[a] = 'lead_nolly'
    for a in DARKGLASS: leads[a] = 'lead_darkglass'
    leads['darkglass_8x10+board_darkglass_vdu'] = 'lead_darkglass_vdu'   # (an amp with one board, looked for before the amp alone)
    doc = {'master': [600, 360], 'safe': [108, 89, 384, 182], 'plate': {'png': 'plate.png'},
           'stations': [{'id': sid, 'name': name, 'art': art, 'tagAnchor': [300, 300], 'tagWidth': 120, 'floor': None} for sid, name, art in stations],
           'prefer': prefer, 'spots': spots, 'layers': layers, 'leads': leads,
           'standIn': {'strat': ['lespaul'], 'pbass': ['pjbass']}, 'plain': {'amp': 'plain_combo', 'bassAmp': 'plain_basscab'}}
    json.dump(doc, open(ART + '/stage.json', 'w'), indent=1)
    return {sid: art for sid, _, art in stations}

def run(*lines, timeout=60):
    done = DRIVE + '/done.txt'
    if os.path.exists(done): os.remove(done)
    open(DRIVE + '/run.tmp', 'w').write('\n'.join(lines) + '\n'); os.replace(DRIVE + '/run.tmp', DRIVE + '/run.txt')
    for _ in range(int(timeout * 10)):
        time.sleep(0.1)
        if not os.path.exists(DRIVE + '/run.txt') and os.path.exists(done):
            text = open(done).read()
            if text.strip() != 'ok': print('driver:', text.strip())
            return text.strip() == 'ok'
    raise Exception('the driver did not finish: %r' % (lines,))

def pieces():
    """place -> {kind: piece} for the band as it is"""
    if os.path.exists(OUT): os.remove(OUT)
    run('do engine pieces %s %s' % (ART, OUT))
    d = json.load(open(OUT))
    if d.get('error'): raise Exception('the catalogue was refused: ' + d['error'])
    by = {}
    for p in d['pieces']: by.setdefault(p['place'], {})[p['kind']] = p
    return by

def members(): return lr.get('/state')['members']
def player(pid): return next(m for m in members() if m['id'] == pid)

def arrived(look, seconds=10):
    """what `look` finds, asked again while the app is busy (a plugin being loaded holds it for a moment)"""
    for _ in range(seconds * 4):
        found = look()
        if found is not None: return found
        time.sleep(0.25)
    raise Exception('the app did not do what it was asked within %d s' % seconds)

def add(kind, plugin=None, acoustic=False):
    """a new player; returns (player id, instrument id), with the plugin loaded if one is asked for (None: not on this Mac)"""
    before = {m['id'] for m in members()}
    lr.cmd(a='addMember', type=kind, acoustic=acoustic, wait=0.6)
    new = arrived(lambda: next((m for m in members() if m['id'] not in before), None))
    inst = new['rig'][0]['id']
    if plugin and not choose(inst, kind, plugin): return new['id'], None
    return new['id'], inst

def attach(owner, kind, plugin=None, acoustic=False):
    before = {r['id'] for r in player(owner)['rig']}
    lr.cmd(a='attach', owner=owner, type=kind, acoustic=acoustic, wait=0.6)
    inst = arrived(lambda: next((r['id'] for r in player(owner)['rig'] if r['id'] not in before), None))
    if plugin and not choose(inst, kind, plugin): return None
    return inst

def choose(inst, kind, part):
    names = [n.rstrip('\t') for n in lr.get('/state')['plugins'].get(kind, [])]
    name = next((n for n in names if part.lower() in n.lower()), None)
    if name is None:
        not_run.append('%s is not among this Mac\'s %s plugins' % (part, kind)); return False
    lr.cmd(a='plugin', id=inst, name=name, wait=0.5)
    for _ in range(240):
        r = next(r for m in members() for r in m['rig'] if r['id'] == inst)
        if not r['loading']: break
        time.sleep(0.5)
    if r.get('error'):
        not_run.append('%s did not load: %s' % (name, r['error'])); return False
    time.sleep(1.0)   # (the room follows a plugin's amp and pedal a few times a second)
    return True

def stand_at(pid, place):
    run('do engine station %d %s' % (pid, place), 'wait 200')
    return player(pid)['station'] == place

def rule(by, when):
    """the rule itself, at every place: board and leads together or not at all, and only with their own amp and an instrument"""
    wrong = []
    for place, k in by.items():
        board, lead, amp, stand = k.get('board'), k.get('lead'), k.get('amp'), k.get('stand')
        if (board is None) != (lead is None): wrong.append('%s: %s without %s' % (place, 'a board' if board else 'leads', 'leads' if board else 'a board'))
        if board:
            if amp is None or amp['house']: wrong.append('%s: a board with no amp of the player\'s' % place)
            elif not board['item'].startswith(FAMILY.get(amp['item'].split('_')[0], '?')): wrong.append('%s: %s beside %s' % (place, board['item'], amp['item']))
            if stand is None: wrong.append('%s: leads and no instrument' % place)
        if 'keys' in k and any(x in k for x in ('stand', 'amp', 'board', 'lead')): wrong.append('%s: a keyboard and a guitar\'s gear' % place)
    check('%s: at every place a board has its leads, its amp and an instrument, and a keyboard stands alone' % when, not wrong, wrong)

def items(by, place): return {kind: p['item'] for kind, p in by.get(place, {}).items()}

if __name__ == '__main__':
    arts = write_catalogue()
    for _ in range(240):   # (another check's copy is waited for, never stopped; and its data folder is not touched meanwhile)
        if not lr.running_test_copies(): break
        time.sleep(5)
    shutil.rmtree(lr.DATA, ignore_errors=True); os.makedirs(lr.DATA)
    if os.path.exists(lr.REAL + '/plugins.xml'): shutil.copy(lr.REAL + '/plugins.xml', lr.DATA + '/plugins.xml')
    shutil.rmtree(DRIVE, ignore_errors=True); os.makedirs(DRIVE)
    os.environ['LIVEROOM_STUDIO_TEST'] = DRIVE
    lr.start(wait_for_kit=False)
    try:
        time.sleep(2)
        by = pieces()
        check('the test\'s own catalogue is read, and with nobody in the band nothing stands in the room', by == {}, by)

        # --- one rig of each kind
        tk, tk_g = add('Guitar', 'Tone King')
        if tk_g:
            place = player(tk)['station']
            got = items(pieces(), place)
            check('Tone King at %s: instrument, amp, board and leads' % place,
                  got.get('amp') in TONEKING and got.get('board') == 'board_toneking' and got.get('lead') == 'lead_toneking' and got.get('stand') in STANDS, got)

            lr.cmd(a='amp', id=tk_g, choice=1, wait=1.0)
            got = items(pieces(), place)
            check('...another colour of amp keeps them', got.get('amp') == 'toneking_red' and got.get('board') == 'board_toneking' and got.get('lead') == 'lead_toneking', got)

            lr.cmd(a='amp', id=tk_g, choice=-1, wait=1.0)
            got = items(pieces(), place)
            check('the amp hidden: no amp, no board, no leads, the guitar stays', set(got) == {'stand'}, got)
            lr.cmd(a='amp', id=tk_g, choice=0, wait=1.0)
            got = items(pieces(), place)
            check('...and shown again: all of it back', {'stand', 'amp', 'board', 'lead'} <= set(got), got)

            # a second guitar with no plugin, live: it is on the stand, and the rig is still the Tone King's
            ac = attach(tk, 'Guitar', acoustic=True)
            lr.cmd(a='live', owner=tk, id=ac, wait=1.0)
            by = pieces(); got = items(by, place)
            check('a second guitar, live and with no plugin: it stands there, the rig stays whole',
                  by[place]['stand']['member'] == ac and got.get('board') == 'board_toneking' and got.get('lead') == 'lead_toneking' and by[place]['amp']['member'] == tk_g, got)
            lr.cmd(a='live', owner=tk, id=tk_g, wait=1.0)
            check('...the Tone King guitar live again: it stands there', pieces()[place]['stand']['member'] == tk_g)
            rule(pieces(), 'one Tone King player')

            # the leads not named for this amp (r2 has every picture, the table is what the test takes away below)
            check('moved to Front right', stand_at(tk, 'r2'))
            got = items(pieces(), 'r2')
            check('...the rig moves whole', {'stand', 'amp', 'board', 'lead'} <= set(got), got)

        dg, dg_b = add('Bass', 'Darkglass')
        if dg_b:
            place = player(dg)['station']
            got = items(pieces(), place)
            check('Darkglass at %s: the cab alone as the amp, its pedal on the board, leads' % place,
                  got.get('amp') in DARKGLASS and got.get('board') in ('board_darkglass_b7k', 'board_darkglass_vdu') and got.get('lead', '').startswith('lead_darkglass'), got)
            if got.get('amp') == 'darkglass_8x10' and got.get('board') == 'board_darkglass_vdu':
                check('...the leads named for that amp with that board are the ones taken', got.get('lead') == 'lead_darkglass_vdu', got)
            else:
                check('...the leads named for the amp alone', got.get('lead') == 'lead_darkglass', got)

        nl, nl_g = add('Guitar', 'Nolly')
        if nl_g:
            place = player(nl)['station']
            got = items(pieces(), place)
            check('Nolly at %s: instrument, amp, board and leads' % place,
                  got.get('amp') in NOLLYS and got.get('board') == 'board_nolly' and got.get('lead') == 'lead_nolly', got)

            check('Nolly moved to Front middle right, where the catalogue has no picture of its leads', stand_at(nl, 'r3'))
            got = items(pieces(), 'r3')
            check('...the amp and the guitar, and no board lying there without leads', set(got) == {'stand', 'amp'}, got)

            check('Nolly moved to Middle right, where the catalogue has no picture of its board', stand_at(nl, 'r4'))
            got = items(pieces(), 'r4')
            check('...the amp and the guitar, and no leads running to a board that is not drawn', set(got) == {'stand', 'amp'}, got)

            check('Nolly moved to Back right, where nothing is missing', stand_at(nl, 'r1'))
            got = items(pieces(), 'r1')
            check('...all of it back', {'stand', 'amp', 'board', 'lead'} <= set(got), got)
        rule(pieces(), 'three rigs')

        # --- a guitar with no plugin, a singer, a drummer: no rig, nothing loose
        plain, plain_g = add('Guitar')
        got = items(pieces(), player(plain)['station'])
        check('a guitar with no plugin: the guitar and nothing else', set(got) == {'stand'}, got)
        singer, _ = add('Vocals')
        got = items(pieces(), player(singer)['station'])
        check('a singer: a microphone and nothing else', set(got) == {'mic'}, got)

        # --- a keyboard player who also has a guitar: one or the other
        kp, kp_k = add('Keys')
        place = player(kp)['station']
        got = items(pieces(), place)
        check('a keyboard player at %s: the keyboard' % place, set(got) == {'keys'}, got)
        kp_g = attach(kp, 'Guitar', 'Tone King')
        if kp_g:
            lr.cmd(a='live', owner=kp, id=kp_g, wait=1.0)
            got = items(pieces(), place)
            check('...their guitar live: the guitar\'s rig, whole, and no keyboard', {'stand', 'amp', 'board', 'lead'} <= set(got) and 'keys' not in got, got)
            lr.cmd(a='live', owner=kp, id=kp_k, wait=1.0)
            got = items(pieces(), place)
            check('...the keyboard live: the keyboard alone', set(got) == {'keys'}, got)
            lr.cmd(a='live', owner=kp, id=-1, wait=1.0)
            got = items(pieces(), place)
            check('...nothing live: their first instrument, the keyboard', set(got) == {'keys'}, got)
        rule(pieces(), 'the whole band')

        # --- the table of leads without this amp: the board goes with the leads
        if tk_g:
            doc = json.load(open(ART + '/stage.json'))
            for a in TONEKING: doc['leads'].pop(a)
            json.dump(doc, open(ART + '/stage.json', 'w'), indent=1)
            by = pieces(); got = items(by, 'r2')
            check('a catalogue that names no leads for Tone King: the amp and the guitar, no board', set(got) == {'stand', 'amp'}, got)
            rule(by, 'with that catalogue')
    finally:
        lr.stop()
    for n in sorted(set(not_run)): print('NOT RUN: ' + n)
    print('%d checks, %d failed%s' % (count[0], len(failures), '' if not not_run else '; %d parts not run' % len(set(not_run))))
    sys.exit(1 if failures else 0)

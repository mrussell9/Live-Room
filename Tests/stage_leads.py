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
#
# The pedals on the floor (docs/room-pedals-plan.md sections 3 to 8 and 12; Design/03-stage.md revision V, V22): a guitar
# on the built-in amp with the Boost and three made-up pedals (Tests/amp_models.py) of other knobs and paints, and the same
# catalogue given six "pedal" spots a place with the four bodies at each. Without the `pedals` block it is laid out exactly
# as without the spots (the board is the whole picture); with it, the pedals lie on <place>.pedal1 to .pedal4 with their
# bodies and paints in the board's order, the board is their chain (no instrument's) and all carry the board's spot as
# their group; pedals, chain and leads are all or nothing: a body missing at one spot, or the chain missing, draws none of
# them and leaves the amp and the guitar. A reorder swaps bodies and paints and moves no lead. In an equipment room of the
# same kind the pedals fade with their instrument on standby. The built-in amp needs no plugin of this Mac's.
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
FAMILY = {'toneking': 'board_toneking', 'nolly': 'board_nolly', 'darkglass': 'board_darkglass', 'nam': 'nam_board_'}
NAM = 'Neural Amp Modeler'
BODIES = ['nam_pedal_%d' % k for k in range(1, 5)]
CHAINS = ['nam_board_%d' % n for n in range(1, 7)]
PAINTS = {p['id']: p['hex'].upper() for p in json.load(open(lr.REPO + '/Assets/amp/page.json'))['board']['paints']}
TINT = {'headroom': 2.0, 'lift': 2.0, 'curve': {'max': 8.0, 'values': [min(1.0, (i / 1024) ** 0.5) for i in range(1025)]},
        'grade': {'gain': [0.62, 1.03, 1.82], 'fade': [0.3, 0.7], 'high': 0.45}}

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

def write_catalogue(nam=False, pedals=False, block=False, without=()):
    """nam: every floor place also has the built-in amp's plain stack, its leads and the boards nam_board_1 to 6; pedals:
    and six "pedal" spots with the four bodies at each; block: and the catalogue says so (its `pedals` block).
    without: (spot, item) left out"""
    nam = nam or pedals
    stations, prefer = app_table()
    shutil.rmtree(ART, ignore_errors=True); os.makedirs(ART)
    spots, layers, leads = [], {}, {}
    box = [10, 10, 20, 20]
    def layer(spot, items):
        layers[spot] = {i: {'box': box, 'shadowBox': box, 'hitScale': 4} for i in items}
    for n, (sid, name, art) in enumerate(stations):
        if sid == 'd1':
            spots += [{'id': 'd1.kit', 'station': sid, 'kind': 'kit', 'order': n * 100}, {'id': 'd1.mic', 'station': sid, 'kind': 'mic', 'order': n * 100 + 10}]
            layer('d1.kit', ['drums_blue', 'drums_black']); layer('d1.mic', ['mic'])
            continue
        for k, kind in enumerate(FLOOR_KINDS):
            spots.append({'id': '%s.%s' % (art, kind), 'station': sid, 'kind': kind, 'order': n * 100 + k * 10})
        layer(art + '.stand', STANDS)
        layer(art + '.amp', TONEKING + NOLLYS + DARKGLASS + ['plain_combo', 'plain_basscab'] + (['nam_plain_2x12'] if nam else []))
        layer(art + '.board', [b for b in BOARDS if not (sid == 'r4' and b == 'board_nolly')] + (CHAINS if nam else []))   # gap: no Nolly board at r4
        layer(art + '.lead', [l for l in ('lead_toneking', 'lead_nolly', 'lead_darkglass', 'lead_darkglass_vdu')
                              if not (sid == 'r3' and l == 'lead_nolly')] + (['lead_nam_2x12'] if nam else []))   # gap: no Nolly leads at r3
        if pedals:   # six spots, nearer than the stand and farther than the board (the chain is drawn over them)
            for k in range(1, 7):
                spots.append({'id': '%s.pedal%d' % (art, k), 'station': sid, 'kind': 'pedal', 'order': n * 100 + 31 + k})
                layers['%s.pedal%d' % (art, k)] = {b: {'box': box, 'shadowBox': box, 'paint': True, 'shadow': 'body.shadow.png', 'hit': 'body.hit.png', 'hitScale': 2,
                                                        'lightColour': [1.38, 0.93, 0.6], 'sheenColour': [1.49, 0.9, 0.56]} for b in BODIES}
        layer(art + '.mic', ['mic']); layer(art + '.keys', ['keys'])
    for a in TONEKING: leads[a] = 'lead_toneking'
    for a in NOLLYS: leads[a] = 'lead_nolly'
    for a in DARKGLASS: leads[a] = 'lead_darkglass'
    leads['darkglass_8x10+board_darkglass_vdu'] = 'lead_darkglass_vdu'   # (an amp with one board, looked for before the amp alone)
    if nam: leads['nam_plain_2x12'] = 'lead_nam_2x12'
    for spot, item in without: layers[spot].pop(item, None)
    doc = {'master': [600, 360], 'safe': [108, 89, 384, 182], 'plate': {'png': 'plate.png'},
           'stations': [{'id': sid, 'name': name, 'art': art, 'tagAnchor': [300, 300], 'tagWidth': 120, 'floor': None} for sid, name, art in stations],
           'prefer': prefer, 'spots': spots, 'layers': layers, 'leads': leads,
           'standIn': {'strat': ['lespaul'], 'pbass': ['pjbass']}, 'plain': {'amp': 'plain_combo', 'bassAmp': 'plain_basscab'}}
    if block: doc['pedals'] = {'spots': 6, 'bodies': BODIES, 'tint': TINT}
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
    for p in d['pieces']: by.setdefault(p['place'], {})[p['spot'].split('.')[1] if p['kind'] == 'pedal' else p['kind']] = p   # (pedal1 ... pedal6)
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
        loose = sorted(x for x in k if x.startswith('pedal'))
        if loose and board is None: wrong.append('%s: pedals with no chain and no leads' % place)
        if loose and loose != ['pedal%d' % i for i in range(1, len(loose) + 1)]: wrong.append('%s: pedals with a gap: %s' % (place, loose))
        if loose and board and board['item'] != 'nam_board_%d' % len(loose): wrong.append('%s: %d pedals and %s' % (place, len(loose), board['item']))
    check('%s: at every place a board has its leads, its amp and an instrument, and a keyboard stands alone' % when, not wrong, wrong)

def items(by, place): return {kind: p['item'] for kind, p in by.get(place, {}).items()}

# ---------------------------------------------------------------------------------------------------------------------------
# the pedals on the floor (docs/room-pedals-plan.md section 12, this test's row)
def add_pedal(path, **look):
    """a saved pedal made of a made-up file (as Tests/amp_looks.py does); its id"""
    before = lr.get('/amps?id=0')['pedalAdds']; lr.cmd(a='pedalAdd', file=path, wait=0.1, **look)
    for _ in range(400):
        a = lr.get('/amps?id=0')
        if a['pedalAdds'] > before: return a['lastPedal'].get('id')
        time.sleep(0.05)
    raise Exception('nothing was said about ' + path)

def on_board(inst, *ids):
    lr.cmd(a='board', id=inst, ids=','.join(ids), wait=0.6)
    return lr.get('/amps?id=%d' % inst)['lastBoard']

def floor(by, place):
    """what lies at the place's pedal spots, spot 1 first: (body, paint) each"""
    k = by.get(place, {})
    return [(k['pedal%d' % i]['item'], k['pedal%d' % i].get('paint', '').upper()) for i in range(1, 7) if 'pedal%d' % i in k]

def equipment_pieces(owner, shown):
    """an equipment room of one place with the same pictures (eq.stand, eq.amp, eq.board, eq.lead, eq.pedal1 to 6):
    what stands there for that player, by spot"""
    folder = lr.WORK + '/leads-equipment'
    shutil.rmtree(folder, ignore_errors=True); os.makedirs(folder)
    box = [10, 10, 20, 20]
    spots = [{'id': 'eq.' + k, 'station': 'eq', 'kind': k, 'order': n * 10} for n, k in enumerate(('amp', 'lead', 'stand', 'board'))]
    spots += [{'id': 'eq.pedal%d' % k, 'station': 'eq', 'kind': 'pedal', 'order': 20 + k} for k in range(1, 7)]   # (after the stand, before the chain)
    layers = {'eq.amp': ['nam_plain_2x12'], 'eq.lead': ['lead_nam_2x12'], 'eq.stand': STANDS, 'eq.board': CHAINS}
    layers = {s: {i: {'box': box, 'shadowBox': box} for i in items_} for s, items_ in layers.items()}
    for k in range(1, 7): layers['eq.pedal%d' % k] = {b: {'box': box, 'shadowBox': box, 'paint': True} for b in BODIES}
    doc = {'master': [600, 360], 'safe': [108, 89, 384, 182], 'plate': {'png': 'plate.png'}, 'stations': [{'id': 'eq', 'name': 'Equipment room'}],
           'spots': spots, 'layers': layers, 'leads': {'nam_plain_2x12': 'lead_nam_2x12'}, 'standIn': {}, 'plain': {},
           'pedals': {'spots': 6, 'bodies': BODIES, 'tint': TINT}}
    json.dump(doc, open(folder + '/stage.json', 'w'), indent=1)
    out = DRIVE + '/eq.json'
    if os.path.exists(out): os.remove(out)
    run('do engine pieces %s %s equipment %d %d' % (folder, out, owner, shown))
    d = json.load(open(out))
    if d.get('error'): raise Exception('the equipment catalogue was refused: ' + d['error'])
    return {p['spot']: p for p in d['pieces']}

def floor_pedals():
    print('== the pedals on the floor: the built-in amp, the Boost and three made-up pedals')
    import amp_models
    g, gi = add('Guitar')
    lr.cmd(a='plugin', id=gi, name=NAM, wait=0.5)
    for _ in range(120):
        r = next(r for m in members() for r in m['rig'] if r['id'] == gi)
        if r.get('plugin') == NAM and not r['loading']: break
        time.sleep(0.25)
    if r.get('plugin') != NAM or r.get('error'):
        not_run.append('the built-in amp did not load: %r' % (r.get('error'),)); return
    made = amp_models.write_pedals(lr.WORK + '/leads-pedals-made')
    three = add_pedal(made['drive_a'], name='Made up three', knobs='drive,tone', paint='olive', knobStyle='black', light='green')
    one = add_pedal(made['drive_b'], name='Made up one', paint='pink', knobStyle='cream', light='blue')
    four = add_pedal(made['late'], name='Made up four', knobs='drive,tone,blend', paint='teal', knobStyle='metal', light='green')
    said = on_board(gi, 'boost', three, one, four)
    check('the built-in amp\'s board: the Boost and three pedals', bool(said.get('ok')) and all((three, one, four)), said)
    place = player(g)['station']
    art = write_catalogue(nam=True)[place]
    plain = pieces()

    write_catalogue(pedals=True)
    by = pieces(); got = items(by, place)
    check('a catalogue with pedal spots and no pedals block: the whole band laid out exactly as without the spots', by == plain, (plain.get(place), by.get(place)))
    check('...the board is the whole picture of four, nothing on a pedal spot', got.get('board') == 'nam_board_4' and got.get('lead') == 'lead_nam_2x12' and not floor(by, place), got)
    rule(by, 'pedal spots without the block')

    write_catalogue(pedals=True, block=True)
    by = pieces(); k = by.get(place, {}); got = items(by, place)
    want = [('nam_pedal_2', PAINTS['slate']), ('nam_pedal_3', PAINTS['olive']), ('nam_pedal_1', PAINTS['pink']), ('nam_pedal_4', PAINTS['teal'])]
    check('with the block: the four lie on %s.pedal1 to 4 in the board\'s order, each its knobs\' body in its paint (the Boost two knobs in Slate)' % art, floor(by, place) == want, floor(by, place))
    check('...the board is their chain for four, and the leads as before', got.get('board') == 'nam_board_4' and got.get('lead') == 'lead_nam_2x12' and got.get('amp') == 'nam_plain_2x12', got)
    group = '%s.board' % art
    check('...the pedals and the chain carry the board\'s spot as their group; the leads none',
          all(k['pedal%d' % i]['group'] == group for i in range(1, 5)) and k['board']['group'] == group and k['lead']['group'] == '', [(x, p['group']) for x, p in k.items()])
    check('...each pedal is the guitar\'s (to point at and click); the chain and the leads are no instrument\'s',
          all(k['pedal%d' % i]['member'] == gi for i in range(1, 5)) and k['board']['member'] == 0 and k['lead']['member'] == 0, [(x, p['member']) for x, p in k.items()])
    orders = {x: p['order'] for x, p in k.items()}
    check('...far to near: the pedals before their chain', max(orders['pedal%d' % i] for i in range(1, 5)) < orders['board'], orders)
    rule(by, 'with the pedals block')
    lead_before = (got.get('lead'), got.get('board'))

    said = on_board(gi, four, 'boost', one, three)
    by = pieces(); got = items(by, place)
    check('reordered on the Pedals page: the bodies and paints swap, the chain and the leads stay',
          floor(by, place) == [want[3], want[0], want[2], want[1]] and (got.get('lead'), got.get('board')) == lead_before, (floor(by, place), got))
    on_board(gi, 'boost', three, one, four)

    write_catalogue(pedals=True, block=True, without=[('%s.pedal3' % art, 'nam_pedal_1')])
    got = items(pieces(), place)
    check('a body\'s picture missing at one spot (pedal3, one knob): no pedals, no chain, no leads; the amp and the guitar stay', set(got) == {'stand', 'amp'}, got)
    write_catalogue(pedals=True, block=True, without=[('%s.board' % art, 'nam_board_4')])
    got = items(pieces(), place)
    check('the chain for four missing: the same', set(got) == {'stand', 'amp'}, got)
    write_catalogue(pedals=True, block=True, without=[('%s.pedal4' % art, 'nam_pedal_1')])
    by = pieces()
    check('...a body missing that this board does not use (one knob at pedal4): all of it there', [b for b, _ in floor(by, place)] == [b for b, _ in want], floor(by, place))
    write_catalogue(pedals=True, block=True)

    said = on_board(gi)
    got = items(pieces(), place)
    check('the board emptied: no pedals, no chain, no leads', set(got) == {'stand', 'amp'}, got)
    on_board(gi, 'boost', three, one, four)

    eq = equipment_pieces(g, gi)
    check('the equipment room with the block: the four in order on eq.pedal1 to 4, the chain, the leads',
          [(eq['eq.pedal%d' % i]['item'], eq['eq.pedal%d' % i].get('paint', '').upper()) for i in range(1, 5) if 'eq.pedal%d' % i in eq] == want
          and eq.get('eq.board', {}).get('item') == 'nam_board_4' and eq['eq.board']['member'] == 0 and 'eq.lead' in eq, sorted(eq))
    check('...nothing faded while it is live', not any(p['faded'] for p in eq.values()), [(s_, p['faded']) for s_, p in eq.items()])
    other = attach(g, 'Guitar', acoustic=True)
    lr.cmd(a='live', owner=g, id=other, wait=1.0)
    eq = equipment_pieces(g, gi)
    rig = [s_ for s_ in eq if s_.startswith('eq.pedal') or s_ in ('eq.board', 'eq.lead', 'eq.amp', 'eq.stand')]
    check('on standby: its pedals, chain and leads fade with it', len(rig) == 8 and all(eq[s_]['faded'] for s_ in rig), [(s_, eq[s_]['faded']) for s_ in rig])
    lr.cmd(a='live', owner=g, id=gi, wait=1.0)

if __name__ == '__main__':
    arts = write_catalogue()
    for _ in range(240):   # (another check's copy is waited for, never stopped; and its data folder is not touched meanwhile)
        if not lr.running_test_copies(): break
        time.sleep(5)
    shutil.rmtree(lr.DATA, ignore_errors=True); os.makedirs(lr.DATA)
    lr.plugins_into(lr.DATA, real=True)   # (the tests' own scan of this Mac's plugins; skipped without it)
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

            # a second guitar with no plugin, live: it is on the stand, and since the owner's word of 2026-12-11 (only what
            # is live is drawn in the live room, Design/03-stage.md revision U) the standby guitar's rig goes with it, whole
            ac = attach(tk, 'Guitar', acoustic=True)
            lr.cmd(a='live', owner=tk, id=ac, wait=1.0)
            by = pieces(); got = items(by, place)
            check('a second guitar, live and with no plugin: it stands there, and the standby guitar\'s rig goes, whole',
                  by[place]['stand']['member'] == ac and set(got) == {'stand'}, got)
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
            check('...nothing live: nothing of theirs is drawn (only what is live, the owner\'s word of 2026-12-11)', got == {}, got)
        rule(pieces(), 'the whole band')

        # --- the table of leads without this amp: the board goes with the leads
        if tk_g:
            doc = json.load(open(ART + '/stage.json'))
            for a in TONEKING: doc['leads'].pop(a)
            json.dump(doc, open(ART + '/stage.json', 'w'), indent=1)
            by = pieces(); got = items(by, 'r2')
            check('a catalogue that names no leads for Tone King: the amp and the guitar, no board', set(got) == {'stand', 'amp'}, got)
            rule(by, 'with that catalogue')

        floor_pedals()
    finally:
        lr.stop()
    for n in sorted(set(not_run)): print('NOT RUN: ' + n)
    print('%d checks, %d failed%s' % (count[0], len(failures), '' if not not_run else '; %d parts not run' % len(set(not_run))))
    sys.exit(1 if failures else 0)
